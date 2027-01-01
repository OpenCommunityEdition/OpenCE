/*
CUSTOM_EDITION_OBJECTS.C

The multiplayer vehicles of Halo Custom Edition maps (custom_edition_cache.h).

This build chooses a multiplayer game's vehicles by type: only the first
three of the globals' multiplayer vehicles are ever created, and of those
the ones the game variant's vehicle set names (game_engine_remap_vehicle).
Custom Edition chooses them by placement, and its maps are made for that.
A vehicle placement names its team and, for each game type, whether it may
be placed (allowed) and whether it is placed by default. Its type is its
vehicle's place among the first six of the globals' multiplayer vehicles
(warthog, ghost, scorpion, banshee, gun turret, rocket warthog), and a
vehicle not among them is never placed at the start. With the default set a
team's allowed placements are placed if they are placed by default; another
set places a team's first allowed placements of each type, up to the set's
count of that type (four of the set's type for one type's set). A free for
all takes red's set, and its counts from both teams' placements in turn. A
script may then create any vehicle.

Maps depend on that. hugeass.map places one jet by default only in oddball,
and its scripts recreate that jet while it exists and turn the map to night
when a biped under it dies; placed in a slayer game, the jet is recreated on
the biped and the map turns to night at once. A map's banshees, gun turrets
and rocket warthogs are placed when its globals list them, and a vehicle
they do not list only when the map's scripts create it.

The host says in each game's settings whether it places them so
(network_game_port_custom_edition_vehicles): hosts built before did not,
and their clients place a map's vehicles as they did, by the default spawn
flags alone. The PC vehicle set keeps that rule too. Race has no spawn flag,
and keeps this build's rule.

Two of Custom Edition's limits are not kept: it lists no more than eight
placements of a type for a team, and writes a ninth past its list (some
maps allow more: docs/custom_edition_caches.md), and it reads a shorter
globals list of vehicles past its end. This build places every one of those
placements by the rules above, and takes a vehicle past the list for none
(in no measured map is one placed there).
*/

/* ---------- headers */

#include "cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "networking/network_game_manager.h"
#include "cache_file_formats.h"
#include "custom_edition_cache.h"
#include "network_coop.h"

/* ---------- constants */

/* a game variant's vehicle sets (game_engine.c's game_engine_vehicles): the
map's default vehicles, none, then four of each variant vehicle type in turn
(game_engine.h) */
enum
{
	_game_engine_vehicles_default = 0,
	_game_engine_vehicles_none,
	_game_engine_vehicles_warthog,
};

/* the count of its type a vehicle set of one type places */
#define VEHICLE_SET_TYPE_COUNT 4

/* the game types a vehicle placement is placed in by default; the bit
eight above each says it may be placed in that game type */
enum
{
	_multiplayer_spawn_slayer_default_bit = 0,
	_multiplayer_spawn_ctf_default_bit,
	_multiplayer_spawn_king_default_bit,
	_multiplayer_spawn_oddball_default_bit,
};
#define MULTIPLAYER_SPAWN_ALLOWED_BIT(default_bit) ((default_bit) + 8)

/* the multiplayer vehicles of the globals, in order: a vehicle placement's
type */
enum
{
	_multiplayer_vehicle_warthog = 0,
	_multiplayer_vehicle_ghost,
	_multiplayer_vehicle_scorpion,
	_multiplayer_vehicle_banshee,
	_multiplayer_vehicle_gun_turret,
	_multiplayer_vehicle_rocket_warthog,
	NUMBER_OF_MULTIPLAYER_VEHICLES
};

/* ---------- structures */

/* A vehicle placement: a scenario object, a unit's fields, and then the
vehicle's own, of which the multiplayer team and spawn flags come first.
OpenSauce (scenario_object_definitions_structures.hpp, s_scenario_vehicle)
leaves those 0x20 bytes unnamed; in hugeass.map the byte at 0x58 is 1 on
exactly the blue team's vehicles, and the word at 0x5A is 0x0303, 0x0404,
0x0808, 0x0F0F or 0 by vehicle, the game types' default and allowed bits
(docs/custom_edition_caches.md). */
struct custom_edition_vehicle_placement
{
	struct scenario_object_datum object;
	byte unit[0x30];
	char multiplayer_team_index;
	byte pad59;
	word multiplayer_spawn_flags;
	byte unused[0x1C];
};

typedef char verify_custom_edition_vehicle_placement_spawn_flags_offset[
	offsetof(struct custom_edition_vehicle_placement, multiplayer_spawn_flags) == 0x5A ? 1 : -1];
typedef char verify_custom_edition_vehicle_placement_size[
	sizeof(struct custom_edition_vehicle_placement) == 0x78 ? 1 : -1];

/* ---------- private variables */

/* the variant vehicle type (game_engine.h) of each multiplayer vehicle */
static byte const multiplayer_vehicle_variant_types[NUMBER_OF_MULTIPLAYER_VEHICLES] =
{
	_variant_vehicle_warthog,
	_variant_vehicle_ghost,
	_variant_vehicle_scorpion,
	_variant_vehicle_banshee,
	_variant_vehicle_gun_turret,
	_variant_vehicle_rocket_warthog,
};

/* ---------- private code */

/* the spawn flag that places a vehicle by default in the game engine's game
type, or NONE */
static short default_spawn_flag_bit(
	short game_engine_index)
{
	switch (game_engine_index)
	{
	case game_engine_slayer:
		return _multiplayer_spawn_slayer_default_bit;
	case game_engine_ctf:
		return _multiplayer_spawn_ctf_default_bit;
	case game_engine_king:
		return _multiplayer_spawn_king_default_bit;
	case game_engine_oddball:
		return _multiplayer_spawn_oddball_default_bit;
	default:
		return NONE;
	}
}

/* whether a game of a type whose vehicle placements name it runs on a
Custom Edition map */
static boolean custom_edition_multiplayer_game(
	void)
{
	return custom_edition_cache_tags_loaded() &&
		game_engine_running() &&
		default_spawn_flag_bit(game_engine_get_variant()->game_engine_index) != NONE;
}

/* the placement's team: blue's, else red's (any other team is red's) */
static short placement_team(
	struct custom_edition_vehicle_placement const *vehicle)
{
	return vehicle->multiplayer_team_index == 1 ? 1 : 0;
}

/* the placement's multiplayer vehicle type: its vehicle's place among the
globals' first, else NONE */
static short placement_multiplayer_vehicle_type(
	struct scenario_object_datum const *placement)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *information;
	long definition_index;
	short type;

	if (!VALID_INDEX(placement->palette_entry_index, scenario->vehicle_palette.count) ||
		game_globals->multiplayer_information.count < 1)
	{
		return NONE;
	}
	definition_index = TAG_BLOCK_GET_ELEMENT(&scenario->vehicle_palette, placement->palette_entry_index,
		struct scenario_object_palette_entry)->reference.index;
	information = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0,
		struct game_globals_multiplayer_information);
	for (type = 0; definition_index != NONE && type < NUMBER_OF_MULTIPLAYER_VEHICLES &&
		type < information->vehicles.count; type++)
	{
		if (TAG_BLOCK_GET_ELEMENT(&information->vehicles, type, struct game_globals_vehicle)->vehicle.index ==
			definition_index)
		{
			return type;
		}
	}
	return NONE;
}

/* the count of a multiplayer vehicle type a team's vehicle set (other than
the default and the PC set) places */
static long vehicle_set_count(
	byte set,
	byte const *counts,
	short type)
{
	short variant_type = multiplayer_vehicle_variant_types[type];

	if (set == VARIANT_VEHICLE_SET_CUSTOM)
		return counts[variant_type];
	return set - _game_engine_vehicles_warthog == variant_type ? VEHICLE_SET_TYPE_COUNT : 0;
}

/* ---------- public code */

boolean custom_edition_vehicle_rules_game(
	char const *level_name,
	short game_engine_index)
{
	return custom_edition_level_name(level_name) && default_spawn_flag_bit(game_engine_index) != NONE;
}

boolean custom_edition_vehicle_rules(
	void)
{
	return custom_edition_multiplayer_game() && network_game_port_custom_edition_vehicles();
}

boolean custom_edition_vehicles_by_placement(
	void)
{
	/* (an older host's, unless the variant has no vehicles) */
	return custom_edition_vehicle_rules() ||
		(custom_edition_multiplayer_game() &&
		game_engine_get_variant()->universal_variant.vehicle_set != _game_engine_vehicles_none);
}

boolean custom_edition_vehicle_placement_allowed(
	struct scenario_object_datum const *placement)
{
	struct custom_edition_vehicle_placement const *vehicle = (struct custom_edition_vehicle_placement const *)placement;
	struct game_variant_options const *options;
	struct tag_block *placements;
	boolean teams;
	short team, side, default_bit, allowed_bit, type;
	long count, index, rank = NONE;
	long listed[2] = { 0, 0 };
	long placed[2] = { 0, 0 };

	/* (read only once the map and game are known to be Custom Edition's) */
	if (!custom_edition_vehicles_by_placement())
		return TRUE;
	default_bit = default_spawn_flag_bit(game_engine_get_variant()->game_engine_index);
	if (!custom_edition_vehicle_rules())
		return TEST_FLAG(vehicle->multiplayer_spawn_flags, default_bit);
	options = game_variant_options_get();
	teams = game_engine_get_variant()->universal_variant.teams;
	team = placement_team(vehicle);
	side = teams ? team : 0;
	if (options->vehicle_set[side] == VARIANT_VEHICLE_SET_PC)
		return TEST_FLAG(vehicle->multiplayer_spawn_flags, default_bit);

	allowed_bit = MULTIPLAYER_SPAWN_ALLOWED_BIT(default_bit);
	type = placement_multiplayer_vehicle_type(placement);
	if (type == NONE || !TEST_FLAG(vehicle->multiplayer_spawn_flags, allowed_bit))
		return FALSE;
	if (options->vehicle_set[side] == _game_engine_vehicles_default)
		return TEST_FLAG(vehicle->multiplayer_spawn_flags, default_bit);

	count = vehicle_set_count(options->vehicle_set[side], options->vehicle_counts[side], type);
	if (!count)
		return FALSE;

	/* (a team cannot take more than the whole set, even if the other
	team has no placements in a free for all) */
	placements = &global_scenario_get()->vehicles;
	for (index = 0; index < placements->count; index++)
	{
		struct custom_edition_vehicle_placement const *other =
			TAG_BLOCK_GET_ELEMENT(placements, index, struct custom_edition_vehicle_placement);

		if (other == vehicle)
		{
			if (teams)
				return TRUE;
			rank = listed[team];
		}
		if (TEST_FLAG(other->multiplayer_spawn_flags, allowed_bit) &&
			placement_multiplayer_vehicle_type(&other->object) == type)
		{
			listed[placement_team(other)]++;
			if (rank == NONE && listed[team] >= count)
				return FALSE;
		}
	}

	/* (a free for all takes one from the team with fewer placed, red's when
	even, else from the other) */
	for (; count > 0; count--)
	{
		short next = placed[0] <= placed[1] ? 0 : 1;

		if (placed[next] >= listed[next])
			next = 1 - next;
		if (placed[next] >= listed[next])
			break;
		placed[next]++;
	}
	return VALID_INDEX(rank, placed[team]);
}
