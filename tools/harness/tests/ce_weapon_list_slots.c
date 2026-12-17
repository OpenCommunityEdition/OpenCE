/*
CE_WEAPON_LIST_SLOTS.C

A map may put its own definitions in the two slots the Xbox left
unfinished. A weapon set can still replace the map's choices.
*/

#include "harness.h"

struct tag_reference { long index; };
struct game_globals { struct { long count; struct tag_reference *address; } weapon_list; };
static struct game_globals globals;
#define scenario_get_game_globals() (&globals)
#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&(block)->address[index])

static struct { long loadout; } options;
static struct { struct { long weapon_set; } universal_variant; } global_variant;
static boolean custom_edition, mcc;
#define game_variant_options_get() (&options)
static boolean custom_edition_cache_tags_loaded(void) { return custom_edition; }
static boolean mcc_cache_tags_loaded(void) { return mcc; }

#include "under_test.inc"

int main(int argc, char **argv)
{
	/* NONE leaves the choice to the map */
	static const short replacements[] =
	{
		[_game_engine_weapons_normal] = NONE,
		[_game_engine_weapons_pistols] = _weapon_list_plasma_pistol,
		[_game_engine_weapons_assault_rifles] = _weapon_list_plasma_rifle,
		[_game_engine_weapons_plasma_weapons] = _weapon_list_plasma_rifle,
		[_game_engine_weapons_sniping] = _weapon_list_sniper_rifle,
		[_game_engine_weapons_no_sniping] = _weapon_list_rocket_launcher,
		[_game_engine_weapons_rocket_launchers] = _weapon_list_rocket_launcher,
		[_game_engine_weapons_shotguns] = _weapon_list_shotgun,
		[_game_engine_weapons_short_range] = _weapon_list_rocket_launcher,
		[_game_engine_weapons_human] = _weapon_list_rocket_launcher,
		[_game_engine_weapons_no_grenades] = NONE,
		[_game_engine_weapons_covenant] = _weapon_list_needler,
		[_game_engine_weapons_classic] = _weapon_list_rocket_launcher,
		[_game_engine_weapons_heavy] = _weapon_list_rocket_launcher
	};
	struct tag_reference weapons[_weapon_list_flag + 1];
	long slot, set, expected;
	boolean xbox;

	CHECK(argc == 2, "map format");
	xbox = !strcmp(argv[1], "xbox");
	custom_edition = !strcmp(argv[1], "ce");
	mcc = !strcmp(argv[1], "mcc");
	CHECK(xbox || custom_edition || mcc, "unknown format");
	CHECK(sizeof(replacements) / sizeof(replacements[0]) == NUMBER_OF_GAME_ENGINE_WEAPON_SETS, "missing set");
	globals.weapon_list.address = weapons;
	globals.weapon_list.count = sizeof(weapons) / sizeof(weapons[0]);
	for (slot = 0; slot < globals.weapon_list.count; slot++)
		weapons[slot].index = 100 + slot;

	for (set = 0; set < NUMBER_OF_GAME_ENGINE_WEAPON_SETS; set++)
	{
		global_variant.universal_variant.weapon_set = set;
		for (slot = _weapon_list_flamethrower; slot <= _weapon_list_gravity_rifle; slot++)
		{
			long original = xbox ? _weapon_list_rocket_launcher : slot;

			options.loadout = _loadout_category;
			expected = replacements[set] == NONE ? original : replacements[set];
			CHECK(game_engine_remap_weapon(weapons[slot].index) == weapons[expected].index,
				"weapon set %ld, slot %ld expected slot %ld", set, slot, expected);
			options.loadout = _loadout_custom;
			CHECK(game_engine_remap_weapon(weapons[slot].index) == weapons[original].index,
				"custom loadout applied set %ld to slot %ld", set, slot);
		}
	}
	options.loadout = _loadout_category;
	global_variant.universal_variant.weapon_set = _game_engine_weapons_rocket_launchers;
	CHECK(game_engine_remap_weapon(42) == 42, "definition outside the list");
	CHECK(game_engine_remap_weapon(weapons[_weapon_list_flag].index) == weapons[_weapon_list_flag].index, "flag");
	CHECK(game_engine_remap_weapon(weapons[_weapon_list_ball].index) == weapons[_weapon_list_ball].index, "ball");
	CHECK(game_engine_remap_weapon(weapons[_weapon_list_pistol].index) == weapons[_weapon_list_rocket_launcher].index,
		"ordinary slot bypassed the weapon set");
	globals.weapon_list.count = 0;
	CHECK(game_engine_remap_weapon(weapons[1].index) == weapons[1].index, "empty list");
	return 0;
}
