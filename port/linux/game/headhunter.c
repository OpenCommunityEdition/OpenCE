/*
HEADHUNTER.C

Headhunter, a mode of King of the Hill (game_modes.c), free for all or on
teams. A player killed by an enemy drops a skull and every skull they
carried (by themselves, a teammate or the map, only those carried); anyone
walking over one picks it up, carried without being held, and delivers all
they carry by stepping into a hill, each skull scoring one. Its built-in
gametypes play two hills at once, which move each minute (King's moving
hill, Multi-Hill's others with it), each showing its nav point while in
view, with no arrow at the screen's edge to those out of it (game_engine.c's
_radar_nav_point_in_view). Ten skulls delivered at once earn a
Skullamanjaro. A skull no one picks up goes after HEADHUNTER_SKULL_TICKS.

Only the host decides, and sends its clients nothing of Headhunter's own, so
a build that does not know it plays it as King: the skulls are the host's
objects (the map's Oddball ball), which no one picks up as a weapon
(headhunter_allow_pick_up, and the host decides pickups); a delivery is
King's score, a second of it a skull (king_globals, which the host sends
its clients), which such a build shows as time; and the chat tells each
player their own skulls carried, them alone (network_chat_host_say_to_player),
and everyone each delivery, each Skullamanjaro and the hills' moving
(network_chat_host_say). King's announcer says nothing of a hill controlled
or contested in Headhunter (game_engine_king.c). A player killed on a hill
drops nothing. The skulls each player carries go to the clients in King's
state, in the bytes of its on_the_hill, which no client reads, so builds
without Headhunter play on; their names over heads show them, "Guven (4)".
Everyone starts with an assault rifle and a pistol (game_modes.c).
*/

#include "cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_king.h"
#include "game/game_engine_place.h"
#include "game/players.h"
#include "interface/hud.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "objects/objects.h"
#include "text/unicode.h"
#include "units/units.h"
#include "game_modes.h"
#include "headhunter.h"
#include "network_chat.h"

#include <stdio.h>

void platform_log(char const *format, ...);

enum
{
	/* skulls on the ground at once: past it, the oldest go */
	HEADHUNTER_MAXIMUM_SKULLS = 64,
	/* the skull objects one death drops (more skulls are shared among them) */
	HEADHUNTER_MAXIMUM_DROP_OBJECTS = 10,
	HEADHUNTER_SKULL_TICKS = 30 * TICKS_PER_SECOND,
	HEADHUNTER_SKULLAMANJARO_SKULLS = 10,
	/* King's score of a skull */
	HEADHUNTER_SKULL_SCORE = TICKS_PER_SECOND,
	/* (a player's own score, King's time on the hill, is a short) */
	HEADHUNTER_MAXIMUM_CARRIED = 999,
	/* a player's skulls carried are told once they have picked up none for
	this long (one line for the skulls of a death) */
	HEADHUNTER_CARRIED_TELL_TICKS = TICKS_PER_SECOND / 2
};

/* how near a living player's unit's centre is to a skull's to pick it up
(world units) */
#define HEADHUNTER_PICKUP_DISTANCE 0.6f
/* a dropped skull's speed across, at most, and up (world units a tick):
a death's skulls land within a step or two of each other */
#define HEADHUNTER_DROP_SPEED 0.03f
#define HEADHUNTER_DROP_LIFT 0.05f

struct headhunter_skull
{
	/* NONE: the slot is free */
	long object_index;
	long value;
	long expiry_tick;
};

static struct
{
	struct game_engine engine;
	struct game_engine king;
	/* the host's: the skulls on the ground */
	struct headhunter_skull skulls[HEADHUNTER_MAXIMUM_SKULLS];
	/* the host's, by absolute player index: the player whose skulls they
	are, the skulls carried, and when to tell them (NONE: told) */
	long carrier[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	long carried[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	long carried_tell_tick[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	/* a client's, by absolute player index: the skulls each player carries,
	as the host sent them (headhunter_read_carried) */
	byte carried_shown[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
} headhunter;

boolean headhunter_enabled(
	void)
{
	return game_modes_mode() == _game_mode_headhunter;
}

char const *headhunter_hill_nav_point(
	void)
{
	if (headhunter_enabled() && hud_nav_point_index("ball_blue") != NONE)
		return "ball_blue";
	return "crown_blue";
}

static boolean headhunter_object_is_skull(
	long object_index)
{
	struct object_datum *object = object_try_and_get_and_verify_type(object_index, _object_mask_weapon);

	return object && object->definition_index == get_ball_definition_index();
}

boolean headhunter_can_delete_skull(
	long object_index)
{
	return headhunter_enabled() && headhunter_object_is_skull(object_index);
}

/* ---- the rules */

boolean headhunter_own_skull(
	long killing_player_index,
	long dead_player_index,
	boolean friendly_fire)
{
	return killing_player_index != NONE && killing_player_index != dead_player_index && !friendly_fire;
}

long headhunter_skulls_dropped(
	long carried,
	boolean own_skull)
{
	return MAX(carried, 0) + (own_skull ? 1 : 0);
}

short headhunter_drop_objects(
	long skulls)
{
	return (short)PIN(skulls, 0, HEADHUNTER_MAXIMUM_DROP_OBJECTS);
}

long headhunter_drop_object_value(
	long skulls,
	short object_count,
	short object)
{
	if (object_count <= 0 || !VALID_INDEX(object, object_count))
		return 0;
	return skulls / object_count + (object < skulls % object_count ? 1 : 0);
}

boolean headhunter_skullamanjaro(
	long delivered)
{
	return delivered >= HEADHUNTER_SKULLAMANJARO_SKULLS;
}

void headhunter_carried_text(
	long carried,
	char *text,
	long size)
{
	snprintf(text, (size_t)size, carried == 1 ? "You have 1 skull" : "You have %ld skulls", carried);
}

void headhunter_delivery_text(
	char const *name,
	long delivered,
	long team_index,
	long score,
	long score_to_win,
	char *text,
	long size)
{
	char team[16];
	char total[24];

	team[0] = 0;
	if (team_index != NONE)
		snprintf(team, sizeof(team), " for %s", team_index ? "Blue" : "Red");
	if (score_to_win > 0)
		snprintf(total, sizeof(total), "%ld/%ld", score, score_to_win);
	else
		snprintf(total, sizeof(total), "%ld", score);
	snprintf(text, (size_t)size, "%s scored %ld skull%s%s (%s)", name, delivered, delivered == 1 ? "" : "s", team,
		total);
}

void headhunter_skullamanjaro_text(
	char const *name,
	long delivered,
	char *text,
	long size)
{
	snprintf(text, (size_t)size, "%s earned a Skullamanjaro! (%ld at once)", name, delivered);
}

/* ---- the host's skulls */

/* a player's name as the chat writes it in ASCII (player_name_character_ascii) */
static void headhunter_player_name(
	long player_index,
	char *text,
	long size)
{
	struct player_datum *player = player_get(player_index);
	long count = 0;
	short index;

	for (index = 0; index < NUMBEROF(player->name) && player->name[index] && count + 1 < size; index++)
		text[count++] = player_name_character_ascii(player->name[index]);
	text[count] = 0;
}

/* a player's skulls carried: none for a player new to the slot */
static long *headhunter_carried(
	long player_index)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	if (!VALID_INDEX(slot, HALO_PORT_MAXIMUM_NETWORK_PLAYERS))
		return NULL;
	if (headhunter.carrier[slot] != player_index)
	{
		headhunter.carrier[slot] = player_index;
		headhunter.carried[slot] = 0;
		headhunter.carried_tell_tick[slot] = NONE;
	}
	return &headhunter.carried[slot];
}

static void headhunter_forget_skull(
	struct headhunter_skull *skull)
{
	skull->object_index = NONE;
	skull->value = 0;
	skull->expiry_tick = NONE;
}

static void headhunter_delete_skull(
	struct headhunter_skull *skull)
{
	if (headhunter_object_is_skull(skull->object_index))
		object_delete(skull->object_index);
	headhunter_forget_skull(skull);
}

/* a slot for a skull: a free one, else the one that would go first (gone
now) */
static struct headhunter_skull *headhunter_skull_slot(
	void)
{
	struct headhunter_skull *oldest = &headhunter.skulls[0];
	short index;

	for (index = 0; index < HEADHUNTER_MAXIMUM_SKULLS; index++)
	{
		struct headhunter_skull *skull = &headhunter.skulls[index];

		if (skull->object_index == NONE || !headhunter_object_is_skull(skull->object_index))
		{
			headhunter_forget_skull(skull);
			return skull;
		}
		if (skull->expiry_tick < oldest->expiry_tick)
			oldest = skull;
	}
	headhunter_delete_skull(oldest);
	return oldest;
}

/* (the host) a dead player's skulls on the ground where they fell, thrown
apart a little */
static void headhunter_drop_skulls(
	long player_index,
	boolean own_skull)
{
	struct player_datum *player = player_get(player_index);
	long *carried = headhunter_carried(player_index);
	long skulls = headhunter_skulls_dropped(carried ? *carried : 0, own_skull);
	long definition_index = get_ball_definition_index();
	struct unit_datum *unit;
	real_point3d center;
	short object_count;
	short object;

	if (carried)
	{
		*carried = 0;
		headhunter.carried_tell_tick[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = NONE;
	}
	/* (the unit being killed: the player's still, or their dead one once
	player_died has it) */
	unit = unit_try_and_get(player->unit_index != NONE ? player->unit_index : player->dead_unit_index);
	if (definition_index == NONE || !unit)
		return;
	center = unit->object.bounding_sphere_center;
	object_count = headhunter_drop_objects(skulls);
	for (object = 0; object < object_count; object++)
	{
		struct headhunter_skull *skull = headhunter_skull_slot();
		struct object_placement_data placement;
		long object_index;

		object_placement_data_new(&placement, definition_index, NONE);
		/* (a ball of a team, as Oddball's are: a client refuses one of none,
		network_objects.c's distributed_client_change_valid) */
		placement.owner_team_index = 0;
		placement.position = center;
		placement.translational_velocity.i = real_local_random_range(-HEADHUNTER_DROP_SPEED, HEADHUNTER_DROP_SPEED);
		placement.translational_velocity.j = real_local_random_range(-HEADHUNTER_DROP_SPEED, HEADHUNTER_DROP_SPEED);
		placement.translational_velocity.k = HEADHUNTER_DROP_LIFT;
		object_index = object_new(&placement);
		if (object_index == NONE)
			break;
		skull->object_index = object_index;
		skull->value = headhunter_drop_object_value(skulls, object_count, object);
		skull->expiry_tick = game_time_get() + HEADHUNTER_SKULL_TICKS;
	}
}

/* (the host) the skulls a living player's unit is at, picked up */
static void headhunter_pick_up_skulls(
	long player_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = player->unit_index != NONE ? unit_try_and_get(player->unit_index) : NULL;
	long *carried = headhunter_carried(player_index);
	short index;

	if (!unit || !carried || player->quit_out_of_game || TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
		return;
	for (index = 0; index < HEADHUNTER_MAXIMUM_SKULLS; index++)
	{
		struct headhunter_skull *skull = &headhunter.skulls[index];
		struct object_datum *object;

		if (skull->object_index == NONE)
			continue;
		object = object_try_and_get(skull->object_index);
		if (!object || distance_squared3d(&unit->object.bounding_sphere_center, &object->object.bounding_sphere_center) >
			HEADHUNTER_PICKUP_DISTANCE * HEADHUNTER_PICKUP_DISTANCE)
		{
			continue;
		}
		*carried = MIN(*carried + skull->value, HEADHUNTER_MAXIMUM_CARRIED);
		headhunter.carried_tell_tick[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] =
			game_time_get() + HEADHUNTER_CARRIED_TELL_TICKS;
		headhunter_delete_skull(skull);
	}
}

/* (the host) a living player on a hill delivers the skulls they carry */
static void headhunter_deliver_skulls(
	long player_index)
{
	struct player_datum *player = player_get(player_index);
	long *carried = headhunter_carried(player_index);
	long score_to_win = game_engine_get_variant()->universal_variant.score_to_win;
	char name[NUMBEROF(player->name) + 1];
	char text[64];
	long delivered;
	long score;

	if (!carried || !*carried || player->quit_out_of_game || !game_engine_king_player_on_hill(player_index))
		return;
	delivered = *carried;
	*carried = 0;
	headhunter.carried_tell_tick[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = NONE;
	score = game_engine_king_add_score(player_index, delivered * HEADHUNTER_SKULL_SCORE) / HEADHUNTER_SKULL_SCORE;
	headhunter_player_name(player_index, name, sizeof(name));
	platform_log("headhunter: %s delivered %ld skulls, %ld in all", name, delivered, score);
	headhunter_delivery_text(name, delivered, game_engine_has_teams() ? player->team_index : NONE, score,
		score_to_win, text, sizeof(text));
	network_chat_host_say(text);
	if (headhunter_skullamanjaro(delivered))
	{
		headhunter_skullamanjaro_text(name, delivered, text, sizeof(text));
		network_chat_host_say(text);
	}
	if (score_to_win > 0 && score >= score_to_win)
		game_engine_end_game();
}

/* (the host) the skulls each player carries, by absolute player index, at
most 255, for King's state (game_engine_king_write_network_state) */
void headhunter_write_carried(
	byte *counts,
	long count)
{
	struct data_iterator iterator;

	csmemset(counts, 0, count);
	data_iterator_new(&iterator, player_data);
	while (data_iterator_next(&iterator))
	{
		long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.datum_index);

		if (VALID_INDEX(slot, count) && VALID_INDEX(slot, HALO_PORT_MAXIMUM_NETWORK_PLAYERS) &&
			headhunter.carrier[slot] == iterator.datum_index)
		{
			counts[slot] = (byte)PIN(headhunter.carried[slot], 0, 255);
		}
	}
}

/* (a client) the skulls each player carries, from the host's King state */
void headhunter_read_carried(
	byte const *counts,
	long count)
{
	long slot;

	for (slot = 0; slot < HALO_PORT_MAXIMUM_NETWORK_PLAYERS; slot++)
		headhunter.carried_shown[slot] = slot < count ? counts[slot] : 0;
}

/* the skulls a player carries, as this machine knows them */
long headhunter_player_skulls(
	long player_index)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	if (!headhunter_enabled() || player_index == NONE || !VALID_INDEX(slot, HALO_PORT_MAXIMUM_NETWORK_PLAYERS))
		return 0;
	if (network_game_distributed_client())
		return headhunter.carried_shown[slot];
	return headhunter.carrier[slot] == player_index ? headhunter.carried[slot] : 0;
}

void headhunter_name_with_skulls(
	long skulls,
	wchar_t *name,
	long size)
{
	char text[16];
	long length = 0;
	short index;

	if (skulls <= 0 || !name || size <= 0)
		return;
	while (length < size - 1 && name[length])
		length++;
	snprintf(text, sizeof(text), " (%ld)", skulls);
	for (index = 0; text[index] && length < size - 1; index++)
		name[length++] = (wchar_t)text[index];
	name[length] = 0;
}

void headhunter_hills_moved(
	void)
{
	if (headhunter_enabled() && !network_game_distributed_client())
		network_chat_host_say("Destination moved!");
}

/* (the host) a player's skulls carried, once they stop picking up: to them
alone, the chat of a game of many players kept clear of everyone's counts */
static void headhunter_tell_carried(
	long player_index)
{
	long slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	long *carried = headhunter_carried(player_index);
	char text[64];

	if (!carried || headhunter.carried_tell_tick[slot] == NONE || game_time_get() < headhunter.carried_tell_tick[slot])
		return;
	headhunter.carried_tell_tick[slot] = NONE;
	if (!*carried)
		return;
	headhunter_carried_text(*carried, text, sizeof(text));
	network_chat_host_say_to_player(player_index, text);
}

/* ---- the game engine */

static boolean headhunter_initialize_for_new_map(
	void)
{
	short index;

	for (index = 0; index < HEADHUNTER_MAXIMUM_SKULLS; index++)
		headhunter_forget_skull(&headhunter.skulls[index]);
	csmemset(headhunter.carrier, 0xFF, sizeof(headhunter.carrier));
	csmemset(headhunter.carried, 0, sizeof(headhunter.carried));
	csmemset(headhunter.carried_tell_tick, 0xFF, sizeof(headhunter.carried_tell_tick));
	csmemset(headhunter.carried_shown, 0, sizeof(headhunter.carried_shown));
	return headhunter.king.initialize_for_new_map ? headhunter.king.initialize_for_new_map() : TRUE;
}

static void headhunter_game_starting(
	void)
{
	if (headhunter.king.game_starting)
		headhunter.king.game_starting();
	if (!network_game_distributed_client())
		network_chat_host_say("Headhunter: bring the skulls of the dead to a hill");
}

static void headhunter_update(
	void)
{
	struct data_iterator iterator;
	short index;

	if (headhunter.king.update)
		headhunter.king.update();
	if (network_game_distributed_client())
		return;
	for (index = 0; index < HEADHUNTER_MAXIMUM_SKULLS; index++)
	{
		struct headhunter_skull *skull = &headhunter.skulls[index];

		if (skull->object_index == NONE)
			continue;
		if (!headhunter_object_is_skull(skull->object_index))
			headhunter_forget_skull(skull);
		else if (game_time_get() >= skull->expiry_tick)
			headhunter_delete_skull(skull);
	}
	/* a delivery can end the game before the next player's turn */
	data_iterator_new(&iterator, player_data);
	while (game_engine_can_score() && data_iterator_next(&iterator))
	{
		headhunter_pick_up_skulls(iterator.datum_index);
		headhunter_deliver_skulls(iterator.datum_index);
		headhunter_tell_carried(iterator.datum_index);
	}
}

/* no skull is picked up as a weapon */
static boolean headhunter_allow_pick_up(
	long unit_index,
	long weapon_index)
{
	if (headhunter_object_is_skull(weapon_index))
		return FALSE;
	return headhunter.king.allow_pick_up ? headhunter.king.allow_pick_up(unit_index, weapon_index) : TRUE;
}

static void headhunter_player_killed_player(
	long killing_player_index,
	long killing_object_index,
	long dead_player_index,
	boolean friendly_fire)
{
	/* (King's handler takes them off the hill: whether they were, first) */
	boolean on_hill = !network_game_distributed_client() && game_engine_king_player_on_hill(dead_player_index);

	/* a player killed on a hill drops no skulls, their own included: those
	they picked up there are delivered */
	if (on_hill && game_engine_can_score())
		headhunter_deliver_skulls(dead_player_index);
	if (headhunter.king.player_killed_player)
	{
		headhunter.king.player_killed_player(killing_player_index, killing_object_index, dead_player_index,
			friendly_fire);
	}
	if (!network_game_distributed_client() && !on_hill)
	{
		headhunter_drop_skulls(dead_player_index,
			headhunter_own_skull(killing_player_index, dead_player_index, friendly_fire));
	}
}

/* the scores in skulls (King's in seconds, a second a skull) */
static wchar_t *headhunter_format_player_score(
	long player_index,
	wchar_t *string)
{
	usnprintf(string, 256, L"%d",
		headhunter.king.get_player_score(player_index, _get_score_individual) / HEADHUNTER_SKULL_SCORE);
	return string;
}

static wchar_t *headhunter_format_team_name(
	long team_index,
	wchar_t *string)
{
	usnprintf(string, 256, L"%d", king_get_team_score(team_index) / HEADHUNTER_SKULL_SCORE);
	return string;
}

static wchar_t *headhunter_format_score_name(
	wchar_t *string)
{
	ustrncpy_terminated(string, L"Skulls", 256);
	return string;
}

/* on a hill: the player's place and their skulls (King's tells of whoever
is on the hill and their seconds) */
static boolean headhunter_format_message(
	long player_index,
	long message,
	long message_data,
	wchar_t *buffer,
	long buffer_size)
{
	switch (message)
	{
	case king_message_you_are_on_the_hill:
		usnprintf(buffer, buffer_size, L"%s: %d skulls",
			get_place_name(game_engine_get_place(player_index, _get_score_team)),
			headhunter.king.get_player_score(player_index, _get_score_team) / HEADHUNTER_SKULL_SCORE);
		return TRUE;
	case king_message_ally_on_the_hill:
	case king_message_enemy_on_the_hill:
		return FALSE;
	}
	return headhunter.king.format_message ?
		headhunter.king.format_message(player_index, message, message_data, buffer, buffer_size) : FALSE;
}

struct game_engine *headhunter_engine_get(
	struct game_engine const *king)
{
	headhunter.king = *king;
	headhunter.engine = *king;
	headhunter.engine.initialize_for_new_map = headhunter_initialize_for_new_map;
	headhunter.engine.game_starting = headhunter_game_starting;
	headhunter.engine.update = headhunter_update;
	headhunter.engine.allow_pick_up = headhunter_allow_pick_up;
	headhunter.engine.player_killed_player = headhunter_player_killed_player;
	headhunter.engine.format_player_score = headhunter_format_player_score;
	headhunter.engine.format_team_name = headhunter_format_team_name;
	headhunter.engine.format_score_name = headhunter_format_score_name;
	headhunter.engine.format_message = headhunter_format_message;
	return &headhunter.engine;
}
