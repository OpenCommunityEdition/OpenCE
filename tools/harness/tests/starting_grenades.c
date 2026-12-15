#include "harness.h"
#include "enums.inc"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&(*(block))[index])
#define _object_mask_unit 0

#include "structures.inc"

/* the globals' grenades: what a player carries of each kind */
struct game_globals_grenade
{
	short maximum_count;
	short mp_spawn_default;
};
struct game_globals
{
	struct game_globals_grenade grenades[NUMBER_OF_UNIT_GRENADE_TYPES];
};
struct engine
{
	void (*player_update)(long player_index);
};
struct player_datum
{
	long unit_index;
};
struct unit_datum
{
	struct
	{
		char grenade_counts[NUMBER_OF_UNIT_GRENADE_TYPES];
	} unit;
};

static struct game_globals globals;
static struct engine engine_instance, *game_engine = &engine_instance;
static struct { unsigned long flags; } game_engine_globals;
static struct { struct universal_variant universal_variant; } global_variant;
static struct game_variant_options options;
static struct player_datum player;
static struct unit_datum unit;
static boolean infinite, map_no_grenades, map_plasma_grenades;
static int loadouts_given;

static struct game_globals *scenario_get_game_globals(void) { return &globals; }
static struct game_variant_options *game_variant_options_get(void) { return &options; }
static struct player_datum *player_get(long player_index) { (void)player_index; return &player; }
static void *object_get_and_verify_type(long object_index, int mask) { (void)object_index; (void)mask; return &unit; }
static boolean game_engine_infinite_grenades_internal(void) { return infinite; }
static void game_engine_give_loadout(long unit_index) { (void)unit_index; loadouts_given++; }
/* (the map's starting equipment: what its flags do to the grenades) */
static void handle_custom_starting_equipment(long unit_index, long *fragmentation, long *plasma)
{
	(void)unit_index;
	if (map_no_grenades)
		*fragmentation = *plasma = 0;
	if (map_plasma_grenades)
	{
		*plasma += *fragmentation;
		*fragmentation = 0;
	}
}
static void mcc_player_postspawn_grenades(long unit_index, boolean none) { (void)unit_index; (void)none; }
static void game_modes_postspawn(long player_index) { (void)player_index; }

#include "under_test.inc"

/* a gametype's count of a kind, as the menus and the server keep it */
#define COUNT(count) ((byte)((count) + 1))
#define FRAGS unit.unit.grenade_counts[_unit_grenade_human_fragmentation]
#define PLASMAS unit.unit.grenade_counts[_unit_grenade_covenant_plasma]

/* a player spawning in a game that started with that many players, where a
player carries at most that many of each kind */
static void spawn(int players, short maximum_count, byte fragmentation, byte plasma)
{
	memset(&unit, 0, sizeof(unit));
	game_engine_globals.flags = 0;
	SET_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit, players >= 5);
	SET_FLAG(game_engine_globals.flags, _game_engine_9_or_more_players_bit, players >= 9);
	globals.grenades[_unit_grenade_human_fragmentation].maximum_count = maximum_count;
	globals.grenades[_unit_grenade_covenant_plasma].maximum_count = maximum_count;
	options.starting_fragmentation_grenades = fragmentation;
	options.starting_plasma_grenades = plasma;
	player.unit_index = 7;
	game_engine_postspawn_player_update(0);
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";

	options.loadout = _loadout_category;
	global_variant.universal_variant.weapon_set = _game_engine_weapons_normal;
	CASE("stock") {
		/* (the game's own: the most a player carries, fewer in bigger games) */
		spawn(4, 4, _starting_grenades_game, _starting_grenades_game);
		CHECK(FRAGS == 4 && PLASMAS == 0, "four players: %d frags, %d plasmas", FRAGS, PLASMAS);
		spawn(6, 4, _starting_grenades_game, _starting_grenades_game);
		CHECK(FRAGS == 2 && PLASMAS == 0, "six players: %d frags, %d plasmas", FRAGS, PLASMAS);
		spawn(12, 4, _starting_grenades_game, _starting_grenades_game);
		CHECK(FRAGS == 1 && PLASMAS == 0, "twelve players: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("counts") {
		spawn(12, 4, COUNT(2), COUNT(1));
		CHECK(FRAGS == 2 && PLASMAS == 1, "over the player count's: %d frags, %d plasmas", FRAGS, PLASMAS);
		spawn(3, 4, COUNT(0), COUNT(4));
		CHECK(FRAGS == 0 && PLASMAS == 4, "none and four: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("over_weapon_set") {
		global_variant.universal_variant.weapon_set = _game_engine_weapons_no_grenades;
		spawn(3, 4, COUNT(3), _starting_grenades_game);
		CHECK(FRAGS == 3 && PLASMAS == 0, "NO GRENADES: %d frags, %d plasmas", FRAGS, PLASMAS);
		global_variant.universal_variant.weapon_set = _game_engine_weapons_plasma_weapons;
		spawn(3, 4, COUNT(1), _starting_grenades_game);
		CHECK(FRAGS == 1 && PLASMAS == 4, "PLASMA WEAPONS, its plasmas kept: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("over_map") {
		map_no_grenades = TRUE;
		spawn(3, 4, _starting_grenades_game, _starting_grenades_game);
		CHECK(FRAGS == 0 && PLASMAS == 0, "the map's none: %d frags, %d plasmas", FRAGS, PLASMAS);
		spawn(3, 4, COUNT(2), COUNT(2));
		CHECK(FRAGS == 2 && PLASMAS == 2, "over the map's: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("carry_limit") {
		spawn(3, 2, COUNT(4), COUNT(3));
		CHECK(FRAGS == 2 && PLASMAS == 2, "no more than a player carries: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("out_of_range") {
		spawn(12, 4, 9, 200);
		CHECK(FRAGS == 1 && PLASMAS == 0, "an unknown value is the game's own: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("infinite") {
		infinite = TRUE;
		spawn(12, 4, COUNT(0), _starting_grenades_game);
		CHECK(FRAGS == 0 && PLASMAS == 1, "no frags, infinite plasmas: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else CASE("custom_loadout") {
		options.loadout = _loadout_custom;
		spawn(3, 4, COUNT(1), COUNT(1));
		CHECK(loadouts_given == 1, "the loadout given");
		CHECK(FRAGS == 1 && PLASMAS == 1, "with a custom loadout: %d frags, %d plasmas", FRAGS, PLASMAS);
	} else {
		CHECK(0, "unknown case %s", case_name);
	}
	return 0;
}
