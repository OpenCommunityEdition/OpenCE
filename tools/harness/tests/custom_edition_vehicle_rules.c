/*
CUSTOM_EDITION_VEHICLE_RULES.C (test)

A Custom Edition map's multiplayer vehicles as Custom Edition places them
(custom_edition_objects.c): by each placement's team, its allowed and
default spawn flags for the game type, and its vehicle's place among the
globals' first six multiplayer vehicles; the default set, a set of one type,
none, a custom set and the PC set; teams and a free for all, which takes
its counts from both teams in turn. Then who decides: the host's flag in the
game's settings (network_coop.c), which a client of an older host never
sees, and the host's refusal of machines that did not join for the rules
and its advertisement (network_server_manager.c).
test_custom_edition_vehicle_rules.py takes the code (rules.inc, network.inc).
*/

#include "harness.h"
#include <stddef.h>

typedef unsigned short word;
#define SET_FLAG(f, b, v) ((v) ? ((f) |= FLAG(b)) : ((f) &= ~FLAG(b)))
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))
#define TAG_BLOCK_GET_ELEMENT(block, index, type) ((type *)((char *)(block)->address + (index) * sizeof(type)))

#include "enums.inc"
#include "../../../port/linux/include/halo_port_limits.h"

/* the game's structures, as much of them as the code reads */
struct tag_block { long count; void *address; void *definition; };
struct tag_reference { unsigned long group_tag; char *name; long name_length; long index; };
struct scenario_object_datum { short palette_entry_index; short name_index; byte rest[0x24]; };
struct scenario_object_palette_entry { struct tag_reference reference; unsigned long unused[8]; };
struct scenario { struct tag_block vehicles; struct tag_block vehicle_palette; };
struct game_globals_vehicle { struct tag_reference vehicle; };
struct game_globals_multiplayer_information { struct tag_block vehicles; };
struct game_globals { struct tag_block multiplayer_information; };
struct universal_variant { boolean teams; long vehicle_set; };
struct game_variant { short game_engine_index; struct universal_variant universal_variant; };
struct game_variant_options { byte vehicle_set[2]; byte vehicle_counts[2][NUMBER_OF_VARIANT_VEHICLES]; };
struct network_game_map { long version; char name[0x80]; };
struct network_game { struct network_game_map map; struct game_variant variant; byte cooperative_flags; };

enum { MAXIMUM_NETWORK_MACHINE_COUNT = 4, _network_game_server_state_pregame = 0, _network_game_server_state_in_game,
	_rejection_code_version_too_old = 7 };
struct network_game_server_client_machine { int connection, machine_index; };
struct network_game_server
{
	struct network_game game;
	struct network_game_server_client_machine client_machines[MAXIMUM_NETWORK_MACHINE_COUNT];
};

static struct scenario scenario;
static struct game_globals globals;
static struct game_globals_multiplayer_information information;
static struct game_variant variant;
static struct game_variant_options options;
static struct network_game_server host;
static boolean custom_edition_map, engine_running, loading, enemy_entry;
static short connection;
static int server_state;
static word features[MAXIMUM_NETWORK_MACHINE_COUNT];
static unsigned long refused;
static unsigned int configured_version;

static struct scenario *global_scenario_get(void) { return &scenario; }
static struct game_globals *scenario_get_game_globals(void) { return &globals; }
static struct game_variant *game_engine_get_variant(void) { return &variant; }
static struct game_variant_options const *game_variant_options_get(void) { return &options; }
static boolean custom_edition_cache_tags_loaded(void) { return custom_edition_map; }
static boolean game_engine_running(void) { return engine_running; }
static boolean custom_edition_level_name(char const *name) { return !strncmp(name, "custom_maps\\", 12); }
static boolean mcc_level_name(char const *name) { return !strncmp(name, "mcc_maps\\", 9); }
static short game_connection(void) { return connection; }
static struct network_game *network_game_get_game(void) { return &host.game; }
static unsigned int network_version_advertised(int mcc) { return mcc && configured_version < 44 ? 44 : configured_version; }
static boolean network_game_server_requires_enemy_entry(struct network_game_server *s) { (void)s; return enemy_entry; }
static int network_game_server_get_state(struct network_game_server *s, void *unused) { (void)s; return server_state; }
static boolean network_game_server_game_is_loading(struct network_game_server *s) { (void)s; return loading; }
static boolean network_game_server_client_machine_is_joined_to_game(struct network_game_server *s,
	struct network_game_server_client_machine *machine) { (void)s; return machine->machine_index != NONE; }
static boolean network_game_server_client_machine_is_local(struct network_game_server *s,
	struct network_game_server_client_machine *machine) { (void)s; return machine->machine_index == 0; }
static boolean network_game_server_supports(long index, word feature) { return (features[index] & feature) != 0; }
static void network_game_server_refuse_late_joiner(struct network_game_server *s,
	struct network_game_server_client_machine *machine, int reason)
{
	(void)s;
	CHECK(reason == _rejection_code_version_too_old, "refused for reason %d", reason);
	refused |= FLAG(machine->machine_index);
}

boolean custom_edition_vehicle_rules_game(char const *level_name, short game_engine_index);
boolean network_game_port_custom_edition_vehicles(void);

#include "rules.inc"
#include "network.inc"

/* ---------- the world */

/* the vehicles' tags: the six of the globals in their order, then one they
do not list; a placement's palette entry is the vehicle's place here */
enum { warthog, ghost, scorpion, banshee, gun_turret, rocket_warthog, jet, NUMBER_OF_TAGS };
static long const tag_indices[NUMBER_OF_TAGS] = { 0xE1000101, 0xE1010102, 0xE1020103, 0xE1030104, 0xE1040105,
	0xE1050106, 0xE1060107 };

/* a game type's spawn flags: placed by default, allowed */
#define DEFAULT(bit) (1u << (bit))
#define ALLOWED(bit) (1u << ((bit) + 8))
#define SLAYER (DEFAULT(0) | ALLOWED(0))

enum { red, blue };

static struct scenario_object_palette_entry palette[NUMBER_OF_TAGS];
static struct game_globals_vehicle globals_vehicles[8];
static struct custom_edition_vehicle_placement placements[32];

/* the six multiplayer vehicles listed (the first `count`), a slayer game
on a Custom Edition map, by this build's own rules, no placements */
static void world(long count)
{
	long index;

	memset(placements, 0, sizeof(placements));
	for (index = 0; index < NUMBER_OF_TAGS; index++)
		palette[index].reference.index = tag_indices[index];
	for (index = 0; index < count; index++)
		globals_vehicles[index].vehicle.index = tag_indices[index];
	scenario.vehicle_palette.count = NUMBER_OF_TAGS;
	scenario.vehicle_palette.address = palette;
	scenario.vehicles.count = 0;
	scenario.vehicles.address = placements;
	information.vehicles.count = count;
	information.vehicles.address = globals_vehicles;
	globals.multiplayer_information.count = 1;
	globals.multiplayer_information.address = &information;
	memset(&variant, 0, sizeof(variant));
	memset(&options, 0, sizeof(options));
	variant.game_engine_index = game_engine_slayer;
	custom_edition_map = TRUE;
	engine_running = TRUE;
	connection = _game_connection_local;
}

static long place(short tag, char team, unsigned flags)
{
	long index = scenario.vehicles.count++;

	placements[index].object.palette_entry_index = tag;
	placements[index].multiplayer_team_index = team;
	placements[index].multiplayer_spawn_flags = (word)flags;
	return index;
}

static boolean placed(long index)
{
	return custom_edition_vehicle_placement_allowed(&placements[index].object);
}

/* the placements placed, as bits by index */
static unsigned long placed_set(void)
{
	unsigned long result = 0;
	long index;

	for (index = 0; index < scenario.vehicles.count; index++)
	{
		if (placed(index))
			result |= 1ul << index;
	}
	return result;
}

static void teams(byte red_set, byte blue_set)
{
	variant.universal_variant.teams = TRUE;
	options.vehicle_set[red] = red_set;
	options.vehicle_set[blue] = blue_set;
}

/* a set of four of one variant vehicle type */
#define ONE_TYPE_SET(type) ((byte)(_game_engine_vehicles_warthog + (type)))

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	/* the default set: allowed and placed by default in the game type, any
	of the six types; never a vehicle the globals do not list, one only
	allowed, one placed by default without being allowed, or one of
	another game type */
	CASE("default")
	{
		world(6);
		place(warthog, red, SLAYER);
		place(banshee, blue, SLAYER);
		place(gun_turret, red, SLAYER);
		place(rocket_warthog, blue, SLAYER);
		place(jet, red, SLAYER);
		place(ghost, red, ALLOWED(0));
		place(ghost, blue, DEFAULT(0));
		place(scorpion, red, DEFAULT(1) | ALLOWED(1));
		teams(_game_engine_vehicles_default, _game_engine_vehicles_default);
		CHECK(placed_set() == 0x0F, "team game placed 0x%lx", placed_set());
		variant.game_engine_index = game_engine_ctf;
		CHECK(placed_set() == 0x80, "CTF placed 0x%lx", placed_set());
		variant.game_engine_index = game_engine_slayer;
		variant.universal_variant.teams = FALSE;
		CHECK(placed_set() == 0x0F, "free for all placed 0x%lx", placed_set());
		CHECK(custom_edition_vehicles_by_placement() && custom_edition_vehicle_rules(), "not by placement");
		return 0;
	}
	/* a set of one type: a team's first four allowed placements of it, in
	the scenario's order, and none of another type */
	CASE("one-type")
	{
		long index;

		world(6);
		for (index = 0; index < 6; index++)
			place(warthog, red, index == 1 ? DEFAULT(0) : ALLOWED(0));
		place(ghost, red, SLAYER);
		for (index = 0; index < 5; index++)
			place(ghost, blue, ALLOWED(0));
		place(warthog, blue, SLAYER);
		teams(ONE_TYPE_SET(_variant_vehicle_warthog), ONE_TYPE_SET(_variant_vehicle_ghost));
		/* (red's warthogs 0, 2, 3, 4; blue's ghosts 7 to 10) */
		CHECK(placed_set() == 0x79D, "placed 0x%lx", placed_set());
		return 0;
	}
	/* a custom set's counts, of the types the globals' banshee, gun turret
	and rocket warthog are, which the variant's options order otherwise */
	CASE("custom")
	{
		world(6);
		place(banshee, red, ALLOWED(0));
		place(banshee, red, ALLOWED(0));
		place(gun_turret, red, ALLOWED(0));
		place(gun_turret, red, ALLOWED(0));
		place(gun_turret, red, ALLOWED(0));
		place(rocket_warthog, red, ALLOWED(0));
		place(rocket_warthog, blue, ALLOWED(0));
		teams(VARIANT_VEHICLE_SET_CUSTOM, VARIANT_VEHICLE_SET_CUSTOM);
		options.vehicle_counts[red][_variant_vehicle_banshee] = 1;
		options.vehicle_counts[red][_variant_vehicle_gun_turret] = 2;
		options.vehicle_counts[red][_variant_vehicle_rocket_warthog] = 1;
		CHECK(placed_set() == 0x2D, "placed 0x%lx", placed_set());
		return 0;
	}
	/* a free for all takes red's set and counts, and its placements from the
	team with fewer placed, red's when even, else from the other */
	CASE("free-for-all")
	{
		long index;

		world(6);
		place(warthog, red, ALLOWED(0));
		for (index = 0; index < 5; index++)
			place(warthog, blue, ALLOWED(0));
		options.vehicle_set[red] = ONE_TYPE_SET(_variant_vehicle_warthog);
		options.vehicle_set[blue] = _game_engine_vehicles_none;
		/* (red's one, then blue's first three) */
		CHECK(placed_set() == 0x0F, "one red placed 0x%lx", placed_set());
		world(6);
		for (index = 0; index < 3; index++)
		{
			place(ghost, red, ALLOWED(0));
			place(ghost, blue, ALLOWED(0));
		}
		options.vehicle_set[red] = ONE_TYPE_SET(_variant_vehicle_ghost);
		/* (two of each) */
		CHECK(placed_set() == 0x0F, "three each placed 0x%lx", placed_set());
		return 0;
	}
	/* a team byte other than blue's is red's */
	CASE("team-byte")
	{
		world(6);
		place(warthog, 2, ALLOWED(0));
		place(warthog, -1, ALLOWED(0));
		place(warthog, blue, ALLOWED(0));
		teams(VARIANT_VEHICLE_SET_CUSTOM, VARIANT_VEHICLE_SET_CUSTOM);
		options.vehicle_counts[red][_variant_vehicle_warthog] = 2;
		CHECK(placed_set() == 0x03, "placed 0x%lx", placed_set());
		return 0;
	}
	/* none: no vehicle at the start, and a script may create any */
	CASE("none")
	{
		world(6);
		place(warthog, red, SLAYER);
		variant.universal_variant.vehicle_set = _game_engine_vehicles_none;
		options.vehicle_set[red] = options.vehicle_set[blue] = _game_engine_vehicles_none;
		CHECK(!placed(0), "placed with none");
		CHECK(custom_edition_vehicles_by_placement(), "a script cannot create a vehicle");
		return 0;
	}
	/* the PC set: every placement placed by default in the game type,
	whatever its vehicle, allowed or not */
	CASE("pc")
	{
		world(6);
		place(jet, red, DEFAULT(0));
		place(warthog, blue, ALLOWED(0));
		place(banshee, red, SLAYER);
		options.vehicle_set[red] = VARIANT_VEHICLE_SET_PC;
		CHECK(placed_set() == 0x05, "placed 0x%lx", placed_set());
		return 0;
	}
	/* a shorter globals list types the vehicles it lists alone, a vehicle
	listed twice is the first's type, and none of a map without
	multiplayer globals is placed */
	CASE("globals")
	{
		world(1);
		place(warthog, red, SLAYER);
		place(ghost, red, SLAYER);
		CHECK(placed_set() == 0x01, "short list placed 0x%lx", placed_set());
		world(6);
		globals_vehicles[2].vehicle.index = tag_indices[warthog];
		place(warthog, red, ALLOWED(0));
		place(warthog, red, ALLOWED(0));
		options.vehicle_set[red] = ONE_TYPE_SET(_variant_vehicle_scorpion);
		CHECK(placed_set() == 0, "listed twice placed 0x%lx as a scorpion", placed_set());
		world(6);
		globals.multiplayer_information.count = 0;
		place(warthog, red, SLAYER);
		CHECK(!placed(0), "placed without multiplayer globals");
		return 0;
	}
	/* a client of a host that did not say so in the game's settings (an
	older host): by the default spawn flags alone, and not at all with none */
	CASE("older-host")
	{
		world(6);
		place(jet, red, DEFAULT(0));
		place(warthog, red, ALLOWED(0));
		connection = _game_connection_network_client;
		host.game.cooperative_flags = 0;
		CHECK(!custom_edition_vehicle_rules(), "rules without the host's flag");
		CHECK(placed_set() == 0x01, "placed 0x%lx", placed_set());
		variant.universal_variant.vehicle_set = _game_engine_vehicles_none;
		CHECK(!custom_edition_vehicles_by_placement(), "by placement with none");
		SET_FLAG(host.game.cooperative_flags, _network_game_custom_edition_vehicles_bit, TRUE);
		CHECK(custom_edition_vehicle_rules() && custom_edition_vehicles_by_placement(), "flag ignored");
		return 0;
	}
	/* not these rules: race, a stock map, the campaign */
	CASE("other-games")
	{
		world(6);
		place(jet, red, 0);
		variant.game_engine_index = game_engine_race;
		CHECK(!custom_edition_vehicles_by_placement() && !custom_edition_vehicle_rules() && placed(0), "race");
		variant.game_engine_index = game_engine_slayer;
		custom_edition_map = FALSE;
		CHECK(!custom_edition_vehicles_by_placement() && !custom_edition_vehicle_rules() && placed(0), "stock map");
		custom_edition_map = TRUE;
		engine_running = FALSE;
		CHECK(!custom_edition_vehicles_by_placement() && !custom_edition_vehicle_rules() && placed(0), "campaign");
		return 0;
	}
	/* the host's decision as a game starts: a game type whose placements name
	it on a Custom Edition map, its other flags kept */
	CASE("host-decision")
	{
		strcpy(host.game.map.name, "custom_maps\\hugeass");
		host.game.variant.game_engine_index = game_engine_oddball;
		host.game.cooperative_flags = FLAG(_network_game_enemy_vehicle_entry_bit);
		network_game_port_custom_edition_vehicles_start(&host.game);
		CHECK(host.game.cooperative_flags == (FLAG(_network_game_enemy_vehicle_entry_bit) |
			FLAG(_network_game_custom_edition_vehicles_bit)), "flags 0x%x", host.game.cooperative_flags);
		host.game.variant.game_engine_index = game_engine_race;
		network_game_port_custom_edition_vehicles_start(&host.game);
		CHECK(!TEST_FLAG(host.game.cooperative_flags, _network_game_custom_edition_vehicles_bit), "race");
		host.game.variant.game_engine_index = game_engine_none;
		CHECK(!network_game_port_custom_edition_vehicles_enabled(&host.game), "co-op");
		host.game.variant.game_engine_index = game_engine_king;
		strcpy(host.game.map.name, "levels\\test\\bloodgulch\\bloodgulch");
		CHECK(!network_game_port_custom_edition_vehicles_enabled(&host.game), "stock map");
		connection = _game_connection_local;
		host.game.cooperative_flags = 0;
		CHECK(network_game_port_custom_edition_vehicles(), "a local game without the rules");
		return 0;
	}
	/* the host takes for such a game only machines that joined for it,
	never refuses its own, refuses none for another game, and advertises
	at least 47 for it */
	CASE("host-admission")
	{
		long index;

		for (index = 0; index < MAXIMUM_NETWORK_MACHINE_COUNT; index++)
		{
			host.client_machines[index].connection = 1;
			host.client_machines[index].machine_index = index == 3 ? NONE : index;
		}
		features[1] = HALO_PORT_JOIN_ENEMY_ENTRY;
		features[2] = HALO_PORT_JOIN_CUSTOM_EDITION_VEHICLES;
		configured_version = 44;
		strcpy(host.game.map.name, "custom_maps\\hugeass");
		host.game.variant.game_engine_index = game_engine_slayer;
		host.game.cooperative_flags = 0;
		server_state = _network_game_server_state_pregame;
		CHECK(network_game_server_requires_custom_edition_vehicles(&host), "lobby ignored the next game");
		CHECK(network_game_server_advertised_version(&host) == 47, "advertised %u",
			network_game_server_advertised_version(&host));
		network_game_server_check_features(&host);
		CHECK(!refused, "refused 0x%lx before the start", refused);
		network_game_port_custom_edition_vehicles_start(&host.game);
		network_game_server_check_features(&host);
		CHECK(refused == FLAG(1), "refused 0x%lx", refused);
		server_state = _network_game_server_state_in_game;
		host.game.variant.game_engine_index = game_engine_race;
		CHECK(network_game_server_requires_custom_edition_vehicles(&host), "late arrival took the next game's");
		host.game.cooperative_flags = 0;
		refused = 0;
		network_game_server_check_features(&host);
		CHECK(!refused && !network_game_server_requires_custom_edition_vehicles(&host) &&
			network_game_server_advertised_version(&host) == 44, "a game without the rules");
		/* (the join word of a version 47 client of a version 47 host) */
		CHECK(HALO_PORT_JOIN_VERSION(46 | HALO_PORT_JOIN_FEATURES | HALO_PORT_JOIN_LOBBY |
			HALO_PORT_JOIN_CUSTOM_EDITION_VEHICLES) == 46, "join word refused");
		return 0;
	}
	return 2;
}
