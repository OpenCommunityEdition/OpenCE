#include "harness.h"

/* The globals' weapon list: a weapon's definition index is 100 more than its
place in the list. */
#define WEAPON_DEFINITION(list_index) (100 + (list_index))

struct game_variant_options { long loadout; };
static struct game_variant_options options;
static struct { struct { long weapon_set; } universal_variant; } global_variant;
static boolean custom_edition, mcc;

static struct game_variant_options const *game_variant_options_get(void) { return &options; }
static boolean custom_edition_cache_tags_loaded(void) { return custom_edition; }
/* (an MCC map has its own loader: the Custom Edition one is not loaded) */
static boolean mcc_cache_tags_loaded(void) { return mcc; }
static long weapon_definition_index_to_list_index(long definition_index)
{
	return definition_index == NONE ? NONE : definition_index - WEAPON_DEFINITION(0);
}
static long list_index_to_weapon_definition_index(long list_index)
{
	return list_index == NONE ? NONE : WEAPON_DEFINITION(list_index);
}

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *case_name = argc == 2 ? argv[1] : "";
	long slot;

	global_variant.universal_variant.weapon_set = _game_engine_weapons_normal;
	CASE("xbox")
	{
		/* (the Xbox's maps' unfinished flamethrower and gravity rifle) */
		for (slot = _weapon_list_flamethrower; slot <= _weapon_list_gravity_rifle; slot++)
		{
			CHECK(game_engine_remap_weapon(WEAPON_DEFINITION(slot)) == WEAPON_DEFINITION(_weapon_list_rocket_launcher),
				"slot %ld is not a rocket launcher on an Xbox map", slot);
		}
	}
	else CASE("xbox-custom-loadout")
	{
		options.loadout = _loadout_custom;
		CHECK(game_engine_remap_weapon(WEAPON_DEFINITION(_weapon_list_gravity_rifle)) ==
			WEAPON_DEFINITION(_weapon_list_rocket_launcher), "a custom loadout kept the gravity rifle");
	}
	else CASE("custom-edition")
	{
		/* (Bigass V3's ODST pistol and gauss sniper) */
		custom_edition = TRUE;
		for (slot = _weapon_list_flamethrower; slot <= _weapon_list_gravity_rifle; slot++)
		{
			CHECK(game_engine_remap_weapon(WEAPON_DEFINITION(slot)) == WEAPON_DEFINITION(slot),
				"slot %ld became %ld on a Custom Edition map", slot,
				game_engine_remap_weapon(WEAPON_DEFINITION(slot)));
		}
	}
	else CASE("mcc")
	{
		/* (Bigass V3 from the Steam Workshop) */
		mcc = TRUE;
		for (slot = _weapon_list_flamethrower; slot <= _weapon_list_gravity_rifle; slot++)
		{
			CHECK(game_engine_remap_weapon(WEAPON_DEFINITION(slot)) == WEAPON_DEFINITION(slot),
				"slot %ld became %ld on an MCC map", slot,
				game_engine_remap_weapon(WEAPON_DEFINITION(slot)));
		}
	}
	else CASE("custom-edition-custom-loadout")
	{
		custom_edition = TRUE;
		options.loadout = _loadout_custom;
		CHECK(game_engine_remap_weapon(WEAPON_DEFINITION(_weapon_list_flamethrower)) ==
			WEAPON_DEFINITION(_weapon_list_flamethrower), "a custom loadout replaced the map's weapon");
	}
	else CASE("custom-edition-weapon-set")
	{
		/* (a weapon set still applies to the map's weapons) */
		custom_edition = TRUE;
		global_variant.universal_variant.weapon_set = _game_engine_weapons_rocket_launchers;
		CHECK(game_engine_remap_weapon(WEAPON_DEFINITION(_weapon_list_gravity_rifle)) ==
			WEAPON_DEFINITION(_weapon_list_rocket_launcher), "rocket launchers only kept the map's weapon");
	}
	else return 2;

	return 0;
}
