/*
RECOMP_ACHIEVEMENTS.C

A local campaign attempt belongs to the launcher's session, outside the
game state that a checkpoint restores.
*/

#ifndef HALO_WEB

#include "cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "cache/cache_files.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "hs/hs.h"
#include "interface/player_ui.h"
#include "main/main.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "custom_edition_cache.h"
#include "halo_decal_projection.h"
#include "mcc_cache.h"
#include "mods.h"
#include "recomp_achievements.h"
#include "vehicle_riding.h"
#include "../src/port_config.h"
#include "../src/recomp_events.h"
#include "../src/recomplauncher.h"
#include "../src/sha256.h"

#include <stdlib.h>
#include <string.h>

/* ---------- campaign maps */

/* US 01.10.12.2276, in campaign order. The expanded file lengths and
SHA-256 match Halo3DS 45cd9c80, port/n3ds/setup/Resources/catalog.json.
The tag digests come from the same verified copies before conversion. */
static const struct campaign_map
{
	long length;
	char const *file;
	char const *tags;
} campaign_maps[] =
{
	{ 274734080, "1ce33954aa12a2e0c21a07e20d0dc652b1b403e4ef1b98c067439a15545d9971",
		"06ebec97a8f84e6b56437500a81e1d3e59d93f28447a09ae30094e5e24ac455c" },
	{ 213065216, "287959f34a7379a1dbec5fec15b4d94d17fe97ccd861f5c0c8fc80148b7ed293",
		"fcfaf01bd87f63d40e022b5bd16f2d179c9b80e4c99f74071f3ef0a831f0cbbf" },
	{ 250138624, "d7a3e80a86f2b0f23d855ce353aed3c0eb252145697797d87f25623dc470f38d",
		"b6966949726deeb5076235b8a7c189ff6d8def2a19872abbc7212f2e91a48d4a" },
	{ 224887296, "74020202d3930ee52c1ee96a7d8e3ee4020ce31a434b3f870d71df72b9c3e4dd",
		"f7cacec79c29733ecd86f495ec277f1d755344eada0aaee9af84d2a8275ff81c" },
	{ 279763456, "8c5e4aecbd0bc7e063feb7d0c6a3f6d8cff65bf1abec75286070ef9c85fd927b",
		"8501f4ad215a630d14220140e27f8a9c30a5ed18fe459ac07c686e827a0ab7bc" },
	{ 252559360, "423d50a4d7fb7b3c280d7e0806d67e136b2b6a51468ed0be6ee9415e5f129e7d",
		"c0e5930fa34c7de1e2a2c46509e507c93f3bd088c240219e7dfdbd6aff043b4d" },
	{ 142009856, "1c1c9a8ca882636a3e78cb1d14e25a09c4a11388f6381c5f74212d468b70e654",
		"87b1c049b609cbc26883dce509e821f8cea957cdb18e1a1ff5dfb652143966f9" },
	{ 255975936, "d7465f07a675a86785a329b9ab3d8a5a20b25b7ca7d05bafeb7ca87b02b20be9",
		"4e6fad2f4ad49d19253a838ad39eb6485a4344e01d50f588c7cd353844365d9b" },
	{ 205501952, "30d8fc02bcd209a7ce03174d8cf6cf771dd3621837d9a2d02111718dcc5e792c",
		"25a49060520a418ac302f83a59310d3a16e27452c59b6d0271805e114cceaa70" },
	{ 274594816, "438452ef1896dd5bc2d3210b279f76e71b775f7eb2b7a8f8e29f4e5471d59a76",
		"02e88d8decdee24772ec9bb218bf94f0b3d64b0116a22f2b3c7b56c06d9bfe97" },
};

static boolean reporting, casual;
static unsigned long settings;
#ifdef HALO_ANDROID
static boolean opted_in;
#endif
static struct
{
	boolean identified, verified;
	short level;
} campaign;

static struct
{
	boolean active, resumed, reverted, skipping, died;
	boolean won, finished;
	short difficulty, count;
	short controller[2];
	long player[2], profile[2];
	long in_hand[2];
	short slot[2], thrown[2];
	unsigned long long ticks;
} attempt;

static boolean digest_matches(struct sha256 *hash, char const *reference)
{
	static const char hex[] = "0123456789abcdef";
	unsigned char bytes[32];
	int i;

	sha256_end(hash, bytes);
	for (i = 0; i < 32; i++)
		if (reference[i * 2] != hex[bytes[i] >> 4] || reference[i * 2 + 1] != hex[bytes[i] & 15])
			return FALSE;
	return TRUE;
}

/* The Xbox reader filled the last sectors in the tag cache. Read the
rest from the same open cache, even when it came from an earlier run. */
static boolean verified_map(struct campaign_map const *map, void const *tags, long offset, long size, long length)
{
	enum { BUFFER_SIZE = 256 * 1024 };
	struct sha256 hash;
	void *buffer;
	long position;

	if (length != map->length || offset < 0 || offset % 512 || length - offset != ((size + 511) & ~511))
		return FALSE;
	buffer = malloc(BUFFER_SIZE);
	if (!buffer)
		return FALSE;
	sha256_begin(&hash);
	for (position = 0; position < offset;)
	{
		boolean done;
		long count = MIN(offset - position, BUFFER_SIZE);

		cache_file_read(NONE, position, count, buffer, &done, TRUE);
		while (!done)
			SwitchToThread();
		if (done != TRUE)
		{
			free(buffer);
			return FALSE;
		}
		sha256_add(&hash, buffer, count);
		position += count;
	}
	free(buffer);
	sha256_add(&hash, tags, length - offset);
	return digest_matches(&hash, map->file);
}

void recomp_abandon(void)
{
	if (attempt.active)
		memset(&attempt, 0, sizeof(attempt));
}

void recomp_map_unloaded(void)
{
	recomp_abandon();
	memset(&campaign, 0, sizeof(campaign));
}

static void session_changed(int state)
{
	/* (Restart Mission reuses the loaded cache even after a new Play) */
	if (state == _recomp_new_session)
		recomp_abandon();
	else
		recomp_map_unloaded();
	casual = FALSE;
	reporting = state > 0;
	if (state == _recomp_failed)
		error(_error_silent, "RecompLauncher achievement reporting stopped for this session");
}

void recomp_map_loaded(void const *tags, long offset, long size, long length)
{
	struct sha256 hash;
	short level;

	recomp_map_unloaded();
#ifdef HALO_ANDROID
	/* (Play can reach a running game with a new session after the previous one closed) */
	if (!reporting && opted_in && config_boolean("game.recomp_achievements"))
		session_changed(recomp_events_start());
#endif
	if (!reporting || game_connection() != _game_connection_local)
		return;
	level = main_get_current_solo_level();
	if (!VALID_INDEX(level, NUMBEROF(campaign_maps)) || size <= 0)
		return;
	sha256_begin(&hash);
	sha256_add(&hash, tags, size);
	if (!digest_matches(&hash, campaign_maps[level].tags))
		return;
	campaign.level = level;
	campaign.identified = TRUE;
	campaign.verified = verified_map(&campaign_maps[level], tags, offset, size, length);
}

void recomp_map_modified(void)
{
	campaign.verified = FALSE;
}

/* ---------- launch */

void recomp_start(void)
{
#ifndef HALO_PROFILE
	if (halo_server_mode() || !config_boolean("game.recomp_achievements"))
		return;
#ifndef HALO_ANDROID
	if (!recomplauncher_managed() || config_boolean("debug.hidden_window") ||
		config_integer("debug.virtual_gamepads") || config_string("debug.virtual_gamepad_script")[0])
		return;
#endif
	if (config_string("debug.gpu_skip_vertex_shaders")[0] || config_string("debug.gpu_debug_expression")[0] ||
		config_boolean("debug.gpu_debug_texture0") || config_boolean("debug.gpu_debug_flat") ||
		halo_advanced_decal_debug_mode())
		return;
	if (config_string("debug.network_test")[0] || config_string("debug.test_input")[0] ||
		config_string("debug.menu_open")[0] || config_boolean("debug.fixed_step") ||
		config_boolean("debug.telnet_console") || config_boolean("debug.null_renderer") ||
		config_boolean("debug.voice_test") || config_real("debug.exit_after") > 0)
		return;
#ifdef HALO_ANDROID
	if (config_real("debug.sample_seconds") > 0)
		return;
	opted_in = TRUE;
#endif
	settings = config_changes();
	session_changed(recomp_events_start());
#endif
}

void recomp_stop(void)
{
#ifdef HALO_ANDROID
	opted_in = FALSE;
#endif
	if (reporting)
	{
		recomp_events_stop();
		session_changed(_recomp_off);
	}
}

void recomp_frame(void)
{
	int state;

	if (!reporting)
		return;
	if (settings != config_changes())
	{
		settings = config_changes();
		if (!config_boolean("game.recomp_achievements"))
		{
			recomp_stop();
			return;
		}
	}
	state = recomp_events_frame(system_milliseconds());
	if (state != _recomp_active)
		session_changed(state);
}

void recomp_intervention(void)
{
	if (reporting && !casual)
	{
		casual = TRUE;
		recomp_events_send(_recomp_casual, 0);
	}
}

/* ---------- the attempt */

static boolean local_campaign(void)
{
	return campaign.identified && game_connection() == _game_connection_local &&
		!game_engine_running() && global_scenario && global_scenario->type == _scenario_type_solo &&
		!mcc_cache_tags_loaded() && !custom_edition_cache_tags_loaded();
}

/* local rules can outlive a map or an Android launch. Check before the
campaign scripts can grant temporary invulnerability during a cinematic. */
static boolean rules_changed(void)
{
	/* (bipeds.c and player_control.c) */
	extern boolean rider_ejection;
	extern boolean player_autoaim_flag;
	extern boolean player_magnetism_flag;

	return !rider_ejection || !player_autoaim_flag || !player_magnetism_flag ||
		cheat.deathless_player || cheat.jetpack || cheat.infinite_ammo ||
		cheat.bump_possession || cheat.super_jump || cheat.reflexive_damage_effects ||
		cheat.medusa || cheat.omnipotent || cheat.bottomless_clip;
}

void recomp_begin(void)
{
	short i, controller = NONE;

	recomp_abandon();
	if (!reporting || !local_campaign() || campaign.level != main_get_current_solo_level() ||
		!game_in_progress() || game_time_get() != 0 ||
		(player_spawn_count != 1 && player_spawn_count != 2))
		return;
	attempt.count = player_spawn_count;
	attempt.difficulty = game_difficulty_level_get();
	if (!VALID_INDEX(attempt.difficulty, NUMBER_OF_GAME_DIFFICULTY_LEVELS))
		return;
	/* (local_player_count is first computed during the first tick) */
	for (i = 0; i < attempt.count; i++)
	{
		controller = local_player_get_next(controller);
		if (controller == NONE)
			return;
		attempt.controller[i] = controller;
		attempt.player[i] = local_player_get_player_index(controller);
		attempt.profile[i] = player_ui_get_active_player_profile_index(i);
		attempt.in_hand[i] = NONE;
		if (attempt.player[i] == NONE || attempt.profile[i] == NONE)
			return;
	}
	if (local_player_get_next(controller) != NONE)
		return;
	attempt.active = TRUE;
	if (!campaign.verified || port_mods_played() || config_boolean("game.unlock_all_levels") ||
		vehicle_riding_enabled() || rules_changed())
		recomp_intervention();
}

static boolean same_players(void)
{
	short i;

	if (!local_campaign() || player_spawn_count != attempt.count || local_player_count() != attempt.count)
		return FALSE;
	for (i = 0; i < attempt.count; i++)
		if (local_player_get_player_index(attempt.controller[i]) != attempt.player[i] ||
			player_ui_get_active_player_profile_index(i) != attempt.profile[i])
			return FALSE;
	return TRUE;
}

void recomp_tick(void)
{
	if (!attempt.active || attempt.finished)
		return;
	if (!same_players())
	{
		recomp_abandon();
		return;
	}
	if (!casual && (game_difficulty_level_get() != attempt.difficulty ||
		game_time_get_speed() != 1.0f || port_mods_played() || vehicle_riding_enabled()))
		recomp_intervention();
	if (attempt.ticks < ~0ULL)
		attempt.ticks++;
	attempt.finished = attempt.won;
}

void recomp_skip(boolean skipping)
{
	if (attempt.active)
		attempt.skipping = skipping;
}

void recomp_loaded(boolean profile)
{
	if (!attempt.active || attempt.skipping)
		return;
	if (profile)
		attempt.resumed = TRUE;
	else
		attempt.reverted = TRUE;
	recomp_events_send(_recomp_save_loaded, 0);
}

void recomp_player_died(long player)
{
	if (attempt.active && !attempt.finished && player == attempt.player[0])
		attempt.died = TRUE;
}

void recomp_in_hand(long player, long grenade, short slot)
{
	short i;

	if (attempt.active)
		for (i = 0; i < attempt.count; i++)
			if (player == attempt.player[i])
			{
				attempt.in_hand[i] = grenade;
				attempt.slot[i] = slot;
			}
}

void recomp_grenade(long player, long grenade)
{
	short i;

	if (!attempt.active || attempt.finished || attempt.resumed || attempt.reverted)
		return;
	for (i = 0; i < attempt.count; i++)
		if (player == attempt.player[i])
		{
			if (attempt.in_hand[i] != grenade || !VALID_INDEX(attempt.slot[i], 2))
				recomp_intervention();
			else
				attempt.thrown[i] |= FLAG(attempt.slot[i]);
			attempt.in_hand[i] = NONE;
		}
}

/* ---------- victory */

void recomp_game_won(void)
{
	if (!attempt.active)
		return;
	if (hs_runtime_port_executing_script_type() == NONE)
		recomp_abandon();
	else
		attempt.won = TRUE;
}

static void solo_win(short level)
{
	boolean heroic = attempt.difficulty >= _game_difficulty_level_hard;
	boolean legendary = attempt.difficulty == _game_difficulty_level_impossible;

	if (heroic)
		recomp_events_send(_recomp_solo_heroic, 0);
	if (legendary)
		recomp_events_send(_recomp_first_legendary + level, 0);
	if (attempt.resumed || attempt.difficulty < _game_difficulty_level_normal)
		return;
	if (attempt.reverted)
	{
		recomp_events_send(_recomp_solo_recover, 0);
		return;
	}
	if (attempt.thrown[0] == 3)
		recomp_events_send(_recomp_solo_both, 0);
	if (heroic && !attempt.thrown[0])
		recomp_events_send(_recomp_solo_hold, 0);
	if (legendary && !attempt.died)
	{
		recomp_events_send(_recomp_solo_clean, 0);
		if (attempt.ticks && attempt.ticks <= 2147483647ULL * TICKS_PER_SECOND / 1000)
			recomp_events_send(level + 1, (int)(attempt.ticks * 1000 / TICKS_PER_SECOND));
	}
}

static void pair_win(void)
{
	if (attempt.resumed)
		return;
	recomp_events_send(_recomp_pair_finish, 0);
	if (attempt.difficulty >= _game_difficulty_level_hard)
		recomp_events_send(_recomp_pair_heroic, 0);
	if (attempt.difficulty >= _game_difficulty_level_normal && !attempt.reverted &&
		attempt.thrown[0] && attempt.thrown[1] && (attempt.thrown[0] | attempt.thrown[1]) == 3)
		recomp_events_send(_recomp_pair_mix, 0);
}

void recomp_finish(short level)
{
	if (!attempt.active)
		return;
	if (attempt.finished && level == campaign.level && same_players())
	{
		recomp_events_send(_recomp_first_mission + level, 0);
		if (!casual)
		{
			if (attempt.count == 1)
				solo_win(level);
			else
				pair_win();
		}
	}
	recomp_abandon();
}

#endif
