/*
GAME.C

symbols in this file:
00095260 0110:
	_game_initialize (0000)
00095370 00c0:
	_game_dispose (0000)
00095430 01f0:
	_game_precache_new_map (0000)
00095620 0020:
	_game_map_loading_in_progress (0000)
00095640 0080:
	_game_unload (0000)
000956C0 00c0:
	_game_dispose_from_old_map (0000)
00095780 00a0:
	_game_frame (0000)
00095820 00b0:
	_remove_quitting_players_from_game (0000)
000958D0 0110:
	_game_tick (0000)
000959E0 0030:
	_game_options_new (0000)
00095A10 0020:
	_game_options_verify (0000)
00095A30 0050:
	_game_initial_pulse (0000)
00095A80 0020:
	_game_set_players_are_double_speed (0000)
00095AA0 0010:
	_game_players_are_double_speed (0000)
00095AB0 0020:
	_game_difficulty_level_set (0000)
00095AD0 0010:
	_game_difficulty_level_get (0000)
00095AE0 0020:
	_game_difficulty_level_get_ignore_easy (0000)
00095B00 0030:
	_game_set_game_variant (0000)
00095B30 0030:
	_game_set_game_engine_index (0000)
00095B60 0040:
	_game_all_quiet (0000)
00095BA0 0140:
	_game_safe_to_save (0000)
00095CE0 0020:
	_game_safe_to_speak (0000)
00095D00 0010:
	_game_is_cooperative (0000)
00095D10 0010:
	_set_random_seed (0000)
00095D20 00d0:
	_game_load (0000)
00095DF0 0160:
	_game_initialize_for_new_map (0000)
00095F50 0060:
	_game_set_game_variant_from_name (0000)
0025AD18 000c:
	??_C@_0M@OGHJLDGG@game_update?$AA@ (0000)
0025AD24 000b:
	??_C@_0L@GOOMCKGH@impossible?$AA@ (0000)
0025AD30 0005:
	??_C@_04EFOBLGJF@hard?$AA@ (0000)
0025AD38 0007:
	??_C@_06IKLLLDHL@normal?$AA@ (0000)
0025AD40 0005:
	??_C@_04EDNPHEAP@easy?$AA@ (0000)
0025AD48 000d:
	??_C@_0N@FEKOENDC@game?5globals?$AA@ (0000)
0025AD58 002a:
	??_C@_0CK@PBEAEMDE@cache_files_precache_map_loaded?$CI@ (0000)
0025AD88 0054:
	??_C@_0FE@OLEMLKAO@cache_files_precache_in_progress@ (0000)
0025ADDC 0039:
	??_C@_0DJ@FJDPKGNI@read?5the?5last?5error?5message?5for?5@ (0000)
0025AE18 001b:
	??_C@_0BL@KNHJNBLO@c?3?2halo?2SOURCE?2game?2game?4c?$AA@ (0000)
0025AE34 002c:
	??_C@_0CM@DHJPIMML@shouldn?8t?5be?5here?4?4?4?5map?5?8?$CFs?8?5do@ (0000)
0025AE60 0015:
	??_C@_0BF@OMFFMPBC@game_globals?9?$DOactive?$AA@ (0000)
0025AE78 002a:
	??_C@_0CK@HKBOLAEF@player?5?$CFx?5failed?5to?5quit?0?5wanted@ (0000)
0025AEA8 0047:
	??_C@_0EH@OCEAOGL@?$CB?$CCthis?5is?5broken?5and?5should?5get?5@ (0000)
0025AEF0 0031:
	??_C@_0DB@DCHNCJKB@not?5safe?5to?5save?3?5vehicle_moving@ (0000)
0025AF24 0025:
	??_C@_0CF@PDKCNCHK@not?5safe?5to?5save?3?5any_player_is_@ (0000)
0025AF4C 002b:
	??_C@_0CL@CDOGDNMO@not?5safe?5to?5save?3?5any_player_is_@ (0000)
0025AF78 0028:
	??_C@_0CI@POCCMPOA@not?5safe?5to?5save?3?5any_unit_is_da@ (0000)
0025AFA0 0030:
	??_C@_0DA@BKJKAMHL@not?5safe?5to?5save?3?5dangerous_effe@ (0000)
0025AFD0 002e:
	??_C@_0CO@LFBOBOC@not?5safe?5to?5save?3?5dangerous_item@ (0000)
0025B000 0034:
	??_C@_0DE@DKEBJNA@not?5safe?5to?5save?3?5dangerous_proj@ (0000)
0025B034 002c:
	??_C@_0CM@IBBKLIBO@not?5safe?5to?5save?3?5ai_enemies_can@ (0000)
0025B060 001d:
	??_C@_0BN@FDEBMHJB@game_options_verify?$CIoptions?$CJ?$AA@ (0000)
0025B080 001a:
	??_C@_0BK@NHHNPJL@?$CBgame_globals?9?$DOmap_loaded?$AA@ (0000)
0025B09C 0016:
	??_C@_0BG@JKMPENHK@?$CBgame_globals?9?$DOactive?$AA@ (0000)
0025B0B4 0019:
	??_C@_0BJ@CDJMHJAA@game_globals?9?$DOmap_loaded?$AA@ (0000)
002DDDB0 0608:
	_global_game_difficulty_level_names (0000)
0043E48C 0004:
	_game_globals (0000)
*/

struct game_options;

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game_modes.h" /* port: port/linux/game/game_modes.c */
#include "ai/ai.h"
#include "bink/bink_playback.h"
#include "bungie_net/network/transport.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "effects/player_effects.h"
#include "effects/weather_particle_systems.h"
#include "game/cheats.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/player_queues_new.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input_abstraction.h"
#include "interface/event_manager.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/interface.h"
#include "interface/player_ui.h"
#include "interface/progress_bar.h"
#include "interface/ui_widget.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/main.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_messages.h"
#include "networking/telnet_console.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "objects/widgets/antenna.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/point_physics.h"
#include "rasterizer/common/rasterizer_common.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "saved games/game_state.h"
#include "saved games/saved_game_files.h"
#include "scenario/scenario.h"
#include "modern_shadows.h" /* port: latch desktop shadow mode at actual map boundaries */
#include "shaders/shaders.h"
#include "sound/game_sound.h"
#include "sound/sound_classes.h"
#include "sound/sound_manager.h"
#include "structures/structures.h"
#include "units/units.h"
#include "units/vehicles.h"
#include "units/bipeds.h" /* port: bipeds_riding_latch */
#include "recomp_achievements.h" /* port: port/linux/game/recomp_achievements.c */
#include "network_coop.h" /* port: port/linux/game/network_coop.c */
#include "custom_edition_cache.h" /* port: port/linux/game/custom_edition_cache.c */
#include "mcc_loading.h" /* port: port/linux/game/mcc_loading.c */
#include "map_loading.h" /* port: port/linux/game/map_loading.c */
#ifdef HALO_PROFILE
#include "profile_console.h" /* port: port/linux/game/profile_console.c */
#endif
#include "profile_sections.h" /* port: port/linux/include/profile_sections.h */

/* network_game_globals.c's */
boolean network_game_distributed_client(void);
/* port: a client drives the host's actors' units as the host sent them (port/linux/game/network_actors.c) */
void network_actors_drive(void);

/* ---------- constants */

/* ---------- macros */

/* ---------- structures */

struct game_options
{
	unsigned long flags;
	short code_version;
	short difficulty;
	unsigned long random_seed;
	char map_name[256];
};

struct game_runtime_globals_prefix
{
	boolean map_loaded;
	boolean active;
	boolean players_are_double_speed;
	boolean map_load_in_progress;
	real loading_progress;
	struct game_options options;
};

typedef char verify_game_options_size[
	sizeof(struct game_options) == 0x10C ? 1 : -1];
typedef char verify_game_options_code_version_offset[
	offsetof(struct game_options, code_version) == 0x4 ? 1 : -1];
typedef char verify_game_options_difficulty_offset[
	offsetof(struct game_options, difficulty) == 0x6 ? 1 : -1];
typedef char verify_game_options_random_seed_offset[
	offsetof(struct game_options, random_seed) == 0x8 ? 1 : -1];
typedef char verify_game_options_map_name_offset[
	offsetof(struct game_options, map_name) == 0xC ? 1 : -1];
typedef char verify_game_runtime_globals_players_are_double_speed_offset[
	offsetof(struct game_runtime_globals_prefix, players_are_double_speed) == 0x2 ? 1 : -1];
typedef char verify_game_runtime_globals_difficulty_offset[
	offsetof(struct game_runtime_globals_prefix, options) +
		offsetof(struct game_options, difficulty) == 0xE ? 1 : -1];

/* ---------- prototypes */

/* ---------- globals */

static struct game_runtime_globals_prefix *game_globals = NULL;
extern struct game_variant game_variant_global;
extern struct data_array *player_data;
/* port: the PC options the game plays by (game_set_game_variant_options) */
static struct game_variant_options game_variant_options_global;

char const *global_game_difficulty_level_names[NUMBER_OF_GAME_DIFFICULTY_LEVELS] =
{
	"easy",
	"normal",
	"hard",
	"impossible"
};

static struct profile_section game_update_section = {"game_update", NONE, TRUE};
/* port: game_tick's steps, timed in the profiling build */
PROFILE_SECTION(game_tick_cheats_enforce_section, "game_tick.cheats_enforce")
PROFILE_SECTION(game_tick_remove_quitting_players_section, "game_tick.remove_quitting_players")
PROFILE_SECTION(game_tick_allegiance_section, "game_tick.allegiance")
PROFILE_SECTION(game_tick_units_section, "game_tick.units")
PROFILE_SECTION(game_tick_ai_section, "game_tick.ai")
PROFILE_SECTION(game_tick_actors_drive_section, "game_tick.actors_drive")
PROFILE_SECTION(game_tick_players_before_section, "game_tick.players_before")
PROFILE_SECTION(game_tick_effects_section, "game_tick.effects")
PROFILE_SECTION(game_tick_antennas_section, "game_tick.antennas")
PROFILE_SECTION(game_tick_first_person_section, "game_tick.first_person")
PROFILE_SECTION(game_tick_game_engine_section, "game_tick.game_engine")
PROFILE_SECTION(game_tick_editor_section, "game_tick.editor")
PROFILE_SECTION(game_tick_hs_section, "game_tick.hs")
PROFILE_SECTION(game_tick_recorded_animations_section, "game_tick.recorded_animations")
PROFILE_SECTION(game_tick_objects_section, "game_tick.objects")
PROFILE_SECTION(game_tick_players_after_section, "game_tick.players_after")
PROFILE_SECTION(game_tick_hud_section, "game_tick.hud")
PROFILE_SECTION(game_tick_player_effect_section, "game_tick.player_effect")

/* ---------- public code */

void game_initialize(
	void)
{
	game_globals = game_state_malloc(
		"game globals",
		NULL,
		sizeof(*game_globals));
	csmemset(game_globals, 0, sizeof(*game_globals));
	csmemset(&game_variant_global, 0, sizeof(game_variant_global));
	real_math_reset_precision();
	game_time_initialize();
	game_engine_initialize(&game_variant_global);
	game_allegiance_initialize();
	interface_initialize();
	scenario_initialize();
	director_initialize();
	observer_initialize();
	render_initialize();
	objects_initialize();
	structures_initialize();
	breakable_surfaces_initialize();
	decals_initialize();
	collision_log_initialize();
	players_initialize();
	contrails_initialize();
	particles_initialize();
	effects_initialize();
	weather_particle_systems_initialize();
	particle_systems_initialize();
	sound_classes_initialize();
	game_sound_initialize();
	rumble_initialize();
	player_effect_initialize();
	ai_initialize();
	editor_initialize();
	ui_widgets_initialize();
	hs_initialize();
	recorded_animations_initialize();
	cheats_initialize();
	transport_initialize();
	telnet_console_initialize();
	initialize_network_game_packets();
	cinematic_initialize();
	saved_game_files_initialize();
	event_manager_initialize();
	input_abstraction_initialize();
	player_ui_initialize();
	bink_playback_initialize();
	progress_bar_initialize();

	return;
}

void game_tick(
	void)
{
	real seconds_per_tick;

	profile_tick_start();
	collision_log_begin_period(0);
	real_math_reset_precision();
	profile_enter(game_update_section);

	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x28D,
		game_globals->active);

	/* port: a data array gone out of order reported, and the lights made
	again if it was theirs (game_state.c, object_lights.c), before anything
	of the tick: a loaded game state's first tick, its scripts placing
	actors, made the first light from it (Sentry NATIVE-7) */
	game_state_check_data_arrays();
	lights_port_recover();

	/* port: a client of another's game, the host's rules (its own cheats and
	game speed, set before it joined too, put back) */
	profile_scope(game_tick_cheats_enforce_section, cheats_network_client_enforce();)
	profile_scope(game_tick_remove_quitting_players_section, remove_quitting_players_from_game();)
	profile_scope(game_tick_allegiance_section, game_allegiance_update();)
	profile_scope(game_tick_units_section, units_update();)
	/* (the host's actors drive the host's units, which a client of the
	distributed netcode has from the host: its own would fight the host's
	positions, and could place objects of their own) */
	if (!network_game_distributed_client())
		profile_scope(game_tick_ai_section, ai_update();)
	else
		profile_scope(game_tick_actors_drive_section, network_actors_drive();)
	profile_scope(game_tick_players_before_section, players_update_before_game();)

	seconds_per_tick = game_globals->players_are_double_speed
		? 1.0f / (2 * TICKS_PER_SECOND)
		: 1.0f / TICKS_PER_SECOND;
	profile_scope(game_tick_effects_section, effects_update(seconds_per_tick);)
	/* An antenna's chain is a simulation of the Xbox's own step, an update a
	tick: stepped a frame at a time, its springs, its carry and its points'
	physics act against the frames' own movement of it, and a vehicle at
	speed swings it far wider than a tick's step does. The frames between the
	ticks are drawn from what each tick leaves (antenna.c). */
	profile_scope(game_tick_antennas_section, antennas_update(seconds_per_tick);)
	profile_scope(game_tick_first_person_section,
		lock_global_random_seed();
		rumble_update();
		first_person_weapons_update();
		unlock_global_random_seed();)
	profile_scope(game_tick_game_engine_section, game_engine_update();)
	profile_scope(game_tick_editor_section, editor_update();)
	/* port: in network co-op only the host runs the scripts. A client running
	them would place the map's actors and objects a second time and make
	decisions that belong to the host. */
	if (!(network_game_distributed_client() && network_coop_active()))
	{
		profile_scope(game_tick_hs_section, hs_update();)
		/* port: what they set of the game's rules a client keeps (cheats.c) */
		cheats_network_client_scripts_ran();
	}
	profile_scope(game_tick_recorded_animations_section, recorded_animations_update();)
	profile_scope(game_tick_objects_section, objects_update();)
	profile_scope(game_tick_players_after_section, players_update_after_game();)
	profile_scope(game_tick_hud_section, hud_update();)
	profile_scope(game_tick_player_effect_section, player_effect_update();)
	/* port: and at its end, before the frame draws the lights */
	game_state_check_data_arrays();
	lights_port_recover();

	profile_exit(game_update_section);
	collision_log_end_period();
	recomp_tick(); /* port: include the tick whose script won the map */
	profile_tick_end();

	return;
}

void game_options_new(
	struct game_options *options)
{
	csmemset(options, 0, sizeof(*options));
	options->code_version = 0;
	options->difficulty = _game_difficulty_level_normal;
	options->random_seed = 0xDEADBEEF;
	return;
}

boolean game_options_verify(
	struct game_options *options)
{
	if (!VALID_INDEX(options->difficulty, NUMBER_OF_GAME_DIFFICULTY_LEVELS))
		return FALSE;

	return TRUE;
}

void game_initial_pulse(
	void)
{
	struct data_iterator iterator;

	/* port: the map's declared value before scripts run; a load must not read
	it again (vehicle_riding.c) */
	vehicle_riding_map_start();
	bipeds_riding_latch();

	data_iterator_new(&iterator, player_data);
	while (data_iterator_next(&iterator))
		game_engine_player_added(iterator.datum_index);
	game_engine_game_starting();
	recomp_begin(); /* port: local players are ready, before the first tick and any resume */

	return;
}

void game_set_players_are_double_speed(
	boolean players_are_double_speed)
{
	game_globals->players_are_double_speed = players_are_double_speed;

	return;
}

boolean game_players_are_double_speed(
	void)
{
	return game_globals->players_are_double_speed;
}

void game_difficulty_level_set(
	short difficulty)
{
	game_globals->options.difficulty = difficulty;

	return;
}

short game_difficulty_level_get(
	void)
{
	return game_globals->options.difficulty;
}

short game_difficulty_level_get_ignore_easy(
	void)
{
	short difficulty = game_globals->options.difficulty;

	return difficulty > _game_difficulty_level_normal ? difficulty : _game_difficulty_level_normal;
}

void game_set_game_variant(
	struct game_variant *variant)
{
	if (!variant)
	{
		csmemset(&game_variant_global, 0, sizeof(game_variant_global));
	}
	else
	{
		game_variant_global = *variant;
	}
	/* port: its PC options, until the network game's are given */
	game_variant_options_default(&game_variant_global, &game_variant_options_global);

	return;
}

void game_set_game_variant_options(
	struct game_variant_options const *options)
{
	if (options)
	{
		game_variant_options_global = *options;
		/* port: OpenCE's options in range (another machine's: game_modes.c) */
		game_modes_options_sanitize(&game_variant_options_global);
	}
	else
		game_variant_options_default(&game_variant_global, &game_variant_options_global);

	return;
}

struct game_variant_options const *game_variant_options_get(
	void)
{
	return &game_variant_options_global;
}

void game_set_game_engine_index(
	short index)
{
	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x311,
		!"this is broken and should get updated for the variants, ask michael");

	return;
}

boolean game_all_quiet(
	void)
{
	if (dangerous_projectiles_near_player() ||
		dangerous_items_near_player() ||
		dangerous_effects_near_player() ||
		any_unit_is_dangerous() ||
		ai_enemies_can_see_player())
	{
		return FALSE;
	}

	return TRUE;
}

boolean game_safe_to_save(
	void)
{
	boolean safe = TRUE;

	if (ai_enemies_can_see_player())
	{
		if (debug_game_save)
			console_warning("not safe to save: ai_enemies_can_see_player");
		safe = FALSE;
	}
	if (safe && dangerous_projectiles_near_player())
	{
		if (debug_game_save)
			console_warning("not safe to save: dangerous_projectiles_near_player");
		safe = FALSE;
	}
	if (safe && dangerous_items_near_player())
	{
		if (debug_game_save)
			console_warning("not safe to save: dangerous_items_near_player");
		safe = FALSE;
	}
	if (safe && dangerous_effects_near_player())
	{
		if (debug_game_save)
			console_warning("not safe to save: dangerous_effects_near_player");
		safe = FALSE;
	}
	if (safe && any_unit_is_dangerous())
	{
		if (debug_game_save)
			console_warning("not safe to save: any_unit_is_dangerous");
		safe = FALSE;
	}
	if (safe && any_player_is_in_the_air())
	{
		if (debug_game_save)
			console_warning("not safe to save: any_player_is_in_the_air");
		safe = FALSE;
	}
	if (safe && any_player_is_dead())
	{
		if (debug_game_save)
			console_warning("not safe to save: any_player_is_dead");
		safe = FALSE;
	}
	if (safe && vehicle_moving_near_any_player())
	{
		if (debug_game_save)
			console_warning("not safe to save: vehicle_moving_near_any_player");
		safe = FALSE;
	}

	return safe;
}

boolean game_safe_to_speak(
	void)
{
	if (dangerous_projectiles_near_player() ||
		any_player_is_dead())
	{
		return FALSE;
	}

	return TRUE;
}

boolean game_is_cooperative(
	void)
{
	return player_spawn_count > 1;
}

boolean game_load(
	struct game_options *options)
{
#ifdef HALO_PROFILE
	/* port: the profiling build's recording learns of the map (every map
	load passes here: main_new_map's and a network game's,
	network_game_manager.c) */
	profile_console_map_loaded(options->map_name);
#endif
	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x192,
		!game_globals->active);
	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x193,
		!game_globals->map_loaded);
	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x194,
		game_options_verify(options));

	random_seed_debug_log(TRUE);
	render_prepare_end(); /* port: clear recipes even when the next load fails */
	mcc_loading_begin(options->map_name); /* port: no-op for Xbox/CE loads */
	csmemcpy(&game_globals->options, options, sizeof(*options));
	if (scenario_load(options->map_name))
	{
		game_globals->map_loaded = TRUE;
		modern_shadows_map_loaded(!game_time_menu_scene()); /* port: next-map shadow preference */
		render_prepare_map(options->map_name); /* port: optional map-scoped shader preparation */
		texture_prepare_map(); /* port: optional bounded Xbox/CE texture preparation */
	}

	mcc_loading_end(); /* port: MCC network pulses end with conversion */
	/* port: an initial shadow pass keeps the same loading screen through object placement */
	if (!game_globals->map_loaded || !modern_shadows_enabled())
		map_loading_end(game_globals->map_loaded);
	return game_globals->map_loaded;
}

void network_distributed_new_game(void);
void network_objects_placed(void);

void game_initialize_for_new_map(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x1D1,
		game_globals->map_loaded);
	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		0x1D2,
		!game_globals->active);

	set_random_seed(game_globals->options.random_seed);
	game_engine_dispose();
	game_engine_initialize(&game_variant_global);
	real_math_reset_precision();
	rasterizer_initialize_for_new_map();
	game_state_initialize_for_new_map();
	game_time_initialize_for_new_map();
	interface_initialize_for_new_map();
	game_allegiance_initialize_for_new_map();
	players_initialize_for_new_map();
	scenario_initialize_for_new_map();
	objects_initialize_for_new_map();
	/* nothing of the distributed netcode's carried into the new game
	(port/linux/game/network_distributed.c), before anything of the map
	makes an object: a client makes the map's objects, and the game type's
	(the flags of capture the flag, game_engine_initialize_for_new_map), at
	the host's indices, not its own objects' of the last game's */
	network_distributed_new_game();
	render_interpolation_reset();
	render_initialize_for_new_map();
	structures_initialize_for_new_map();
	breakable_surfaces_initialize_for_new_map();
	decals_initialize_for_new_map();
	director_initialize_for_new_map();
	observer_initialize_for_new_map();
	contrails_initialize_for_new_map();
	particles_initialize_for_new_map();
	effects_initialize_for_new_map();
	particle_systems_initialize_for_new_map();
	sound_initialize_for_new_map();
	sound_classes_initialize_for_new_map();
	game_sound_initialize_for_new_map();
	weather_particle_systems_initialize_for_new_map();
	point_physics_initialize_for_new_map();
	/* port: install local Forge placements before the gametype takes its flag and spawn locations */
	forge_sidecar_prepare_map(game_globals->options.map_name);
	game_engine_initialize_for_new_map();
	game_statistics_start();
	update_server_new();
	player_control_initialize_for_new_map();
	rumble_initialize_for_new_map();
	player_effect_initialize_for_new_map();
	ai_initialize_for_new_map();
	console_initialize_for_new_map();
	editor_initialize_for_new_map();
	cinematic_initialize_for_new_map();
	hs_initialize_for_new_map();
	recorded_animations_initialize_for_new_map();
	cheats_initialize_for_new_map();

	game_globals->active = TRUE;
	objects_place();
	if (!game_in_editor())
		ai_place();
	/* (the map's objects, placed as on the host: a distributed client's own
	from now on go elsewhere, port/linux/game/network_objects.c) */
	network_objects_placed();
	ui_widgets_safe_to_load(TRUE);
	material_prepare_map(); /* port: select optional material shaders before gameplay */
	map_loading_end(TRUE); /* port: release initial loading feedback before players enter */

	return;
}

/* port: whether a map is loaded, the main menu's too: game_in_progress()
is not, once game_time_end() stops its clock */
boolean game_map_loaded(
	void)
{
	return game_globals->map_loaded;
}

boolean game_map_loading_in_progress(
	real *progress)
{
	struct game_runtime_globals_prefix *globals = game_globals;

	if (progress)
		*progress = map_loading_conversion_fraction(globals->loading_progress); /* port: the copy's share of the bar */

	return globals->map_load_in_progress;
}

void game_unload(
	void)
{
	render_prepare_end(); /* port: save observed recipes and release unused prepared programs */
	if (cache_files_precache_in_progress())
	{
		long map_status;

		game_globals->map_load_in_progress = TRUE;
		ui_widget_load_progress_widget();
		do
		{
			map_status = cache_files_precache_map_status(&game_globals->loading_progress);
			main_pregame_render();
			main_rasterizer_throttle();
			main_present_frame();
		}
		while (!map_status);

		ui_widgets_close_all();
		if (map_status == 2)
			display_error_damaged_media();
		cache_files_precache_map_end();
	}

	if (game_globals->map_loaded)
	{
		modern_shadows_map_loaded(FALSE); /* port: discard the map-scoped shadow preference */
		scenario_unload();
		random_seed_debug_log(FALSE);
		game_globals->map_loaded = FALSE;
	}

	return;
}

void game_dispose(
	void)
{
	render_prepare_end(); /* port: release optional preparation before renderer shutdown */
	recorded_animations_dispose();
	cinematic_dispose();
	hs_dispose();
	cheats_dispose();
	ui_widgets_dispose();
	editor_dispose();
	ai_dispose();
	player_effect_dispose();
	rumble_dispose();
	game_sound_dispose();
	sound_classes_dispose();
	game_engine_dispose();
	particle_systems_dispose();
	weather_particle_systems_dispose();
	effects_dispose();
	particles_dispose();
	contrails_dispose();
	players_dispose();
	decals_dispose();
	breakable_surfaces_dispose();
	structures_dispose();
	render_dispose();
	objects_dispose();
	director_dispose();
	interface_dispose();
	game_allegiance_dispose();
	game_time_dispose();
	saved_game_files_dispose();
	event_manager_dispose();
	input_abstraction_dispose();
	player_ui_dispose();
	game_state_dispose();
	telnet_console_dispose();
	transport_dispose();
	bink_playback_dispose();
	progress_bar_dispose();

	return;
}

void game_precache_new_map(
	char *map_name,
	boolean blocking)
{
	long map_status;

	/* port: no disc copy for Custom Edition. Its loader checks the
	   file even if it disappeared after selection. */
	boolean custom_edition = custom_edition_level_name(map_name);

	if (!custom_edition && !cache_files_precache_map_loaded(map_name))
	{
		if (cache_files_precache_in_progress() &&
			!cache_files_precache_is_copying_map(map_name))
		{
			if (blocking)
			{
				cache_files_precache_map_end();
			}
			else
			{
				cache_files_precache_map_queue_end();
				main_queue_map_name(map_name);
			}
		}

		if (!cache_files_precache_in_progress() &&
			!cache_files_precache_map_begin(map_name, blocking))
		{
			error(
				_error_silent,
				"shouldn't be here... map '%s' doesn't exist",
				map_name);
			if (blocking)
			{
				match_vassert(
					"c:\\halo\\SOURCE\\game\\game.c",
					0xF9,
					FALSE,
					"read the last error message for which map failed to load");
			}
		}

		cache_files_precache_set_priority(blocking);
		if (blocking)
		{
			struct game_runtime_globals_prefix *globals = game_globals;
			boolean shadow_loading; /* port: carry this copy's screen into the initial shadow pass */

			globals->map_load_in_progress = TRUE;
			globals->loading_progress = 0.0f;
			match_assert(
				"c:\\halo\\SOURCE\\game\\game.c",
				0x105,
				cache_files_precache_in_progress() &&
					cache_files_precache_is_copying_map(map_name));
			ui_widget_load_progress_widget();
			shadow_loading = modern_shadows_requested_mode() &&
				map_loading_begin(global_scenario_index != NONE, TRUE);
			if (!shadow_loading)
				progress_bar_begin(global_scenario_index != NONE);
			do
			{
				map_status = cache_files_precache_map_status(
					&game_globals->loading_progress);
				main_pregame_render();
				main_rasterizer_throttle();
				main_present_frame();
			}
			while (!map_status);

			if (!shadow_loading)
				progress_bar_end();
			else if (map_status == _cached_map_file_failed)
				map_loading_end(FALSE);
			ui_widgets_close_all();
			if (map_status == _cached_map_file_failed)
				display_error_damaged_media();
			cache_files_precache_map_end();
			match_assert(
				"c:\\halo\\SOURCE\\game\\game.c",
				0x11A,
				cache_files_precache_map_loaded(map_name));
			globals = game_globals;
			globals->map_load_in_progress = FALSE;
			globals->loading_progress = 1.0f;
		}
	}

	if (blocking)
	{
		match_assert(
			"c:\\halo\\SOURCE\\game\\game.c",
			0x123,
			custom_edition || cache_files_precache_map_loaded(map_name)); /* port: read in place */
		main_save_current_solo_map(map_name);
		main_queue_map_name(NULL);
		if (cache_files_precache_in_progress())
			cache_files_precache_map_end();
		if (player_spawn_count == 1)
			player_ui_remember_player1_profile(TRUE);
	}

	return;
}

void game_dispose_from_old_map(
	void)
{
	recomp_abandon(); /* port: even a restart of the same map ends this attempt */
	rasterizer_dispose_from_old_map();
	game_state_dispose_from_old_map();
	cheats_dispose_from_old_map();
	recorded_animations_dispose_from_old_map();
	hs_dispose_from_old_map();
	cinematic_dispose_from_old_map();
	editor_dispose_from_old_map();
	ai_dispose_from_old_map();
	player_effect_dispose_from_old_map();
	rumble_dispose_from_old_map();
	point_physics_dispose_from_old_map();
	particle_systems_dispose_from_old_map();
	weather_particle_systems_dispose_from_old_map();
	decals_dispose_from_old_map();
	breakable_surfaces_dispose_from_old_map();
	structures_dispose_from_old_map();
	render_dispose_from_old_map();
	objects_dispose_from_old_map();
	director_dispose_from_old_map();
	observer_dispose_from_old_map();
	interface_dispose_from_old_map();
	players_dispose_from_old_map();
	contrails_dispose_from_old_map();
	particles_dispose_from_old_map();
	effects_dispose_from_old_map();
	game_sound_dispose_from_old_map();
	sound_classes_dispose_from_old_map();
	sound_dispose_from_old_map();
	game_allegiance_dispose_from_old_map();
	update_server_delete();
	game_engine_dispose_from_old_map();
	/* port: release the local variant after the gametype has finished with its placements */
	forge_sidecar_dispose_map();
	scenario_dispose_from_old_map();
	game_time_dispose_from_old_map();
	ui_widgets_close_all();
	ui_widgets_safe_to_load(FALSE);
	game_globals->active = FALSE;

	return;
}

void game_frame(
	real dt)
{
	real frame_dt;

	if (game_globals->players_are_double_speed)
		frame_dt = dt * 0.5f;
	else
		frame_dt = dt;

	match_assert(
		"c:\\halo\\SOURCE\\game\\game.c",
		585,
		game_globals->active);

	collision_log_begin_period(1);
	particles_update(frame_dt);
	contrails_update(frame_dt);
	particle_systems_update(frame_dt);
	widgets_update(frame_dt);
	game_sound_update(frame_dt);
	scenario_frame_update(frame_dt);
	rasterizer_frame_update(frame_dt);
	numeric_countdown_timer_update();
	collision_log_end_period();

	return;
}

void remove_quitting_players_from_game(
	void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long current_time;

	/* port: also in network co-op, which has no game engine. Without this a
	player who left kept their unit, and it respawned. */
	if (!game_engine_running() && !network_coop_active())
		return;

	current_time = game_time_get();
	data_iterator_new(&iterator, player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		long quit_time = player->quit_out_of_game_time;

		if (quit_time != NONE && !player->quit_out_of_game)
		{
			/* port: at its time or past it (a client's clock may jump the
			ticks it missed to the host's, game_time_set_distributed) */
			if (current_time >= quit_time)
			{
				long unit_index = player->unit_index;

				player->quit_out_of_game = TRUE;
				if (unit_index != NONE)
				{
					unit_get(unit_index);
					unit_kill_no_statistics(player->unit_index);
				}
			}
		}
	}

	return;
}

void game_set_game_variant_from_name(
	const char *name)
{
	struct game_variant variant;
	struct game_variant temporary_variant;

	variant = *game_engine_get_variant_by_name(&temporary_variant, name);
	game_set_game_variant(&variant);

	return;
}

/* ---------- private code */
