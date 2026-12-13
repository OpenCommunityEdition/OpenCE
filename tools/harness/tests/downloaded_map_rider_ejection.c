#include "harness.h"

typedef char const *string;
static boolean rider_ejection = TRUE;
#define csstrcmp strcmp
#include "hs_downloaded.inc"

/* a map loaded, its scripts set rider_ejection, then the map gone */
static void downloaded_map(boolean scripts_set, boolean value)
{
	hs_map_rider_ejection_hold();
	if (scripts_set)
		rider_ejection = value;
	hs_map_rider_ejection_restore();
}

int main(int argc, char **argv)
{
	char const *name = argc > 1 ? argv[1] : "";

	if (!strcmp(name, "listed"))
	{
		/* Extinction's continuous script sets it; the host's runs too */
		CHECK(!hs_name_listed("rider_ejection", hs_globals_denied_to_downloaded_maps),
			"a downloaded map may not set rider_ejection");
		CHECK(hs_name_listed("stun_enable", hs_globals_denied_to_downloaded_maps),
			"stun_enable is no longer denied to downloaded maps");
		CHECK(hs_name_listed("cheat_deathless_player", hs_globals_denied_to_downloaded_maps),
			"cheat_deathless_player is no longer denied to downloaded maps");
	}
	else if (!strcmp(name, "restored"))
	{
		/* turned off by the map, back on for the next */
		downloaded_map(TRUE, FALSE);
		CHECK(rider_ejection, "the downloaded map's rider_ejection outlived it");
	}
	else if (!strcmp(name, "during"))
	{
		/* the map's value stays while it is played */
		hs_map_rider_ejection_hold();
		rider_ejection = FALSE;
		CHECK(!rider_ejection, "the downloaded map's rider_ejection was undone while it played");
		hs_map_rider_ejection_restore();
		CHECK(rider_ejection, "the downloaded map's rider_ejection outlived it");
	}
	else if (!strcmp(name, "held-once"))
	{
		/* scripts checked twice for one map (recompiled): the value from before the map is kept */
		hs_map_rider_ejection_hold();
		rider_ejection = FALSE;
		hs_map_rider_ejection_hold();
		hs_map_rider_ejection_restore();
		CHECK(rider_ejection, "a second check of the map's scripts kept the map's own value");
	}
	else if (!strcmp(name, "set-before"))
	{
		/* turned off at the console before: still off after the map */
		rider_ejection = FALSE;
		downloaded_map(TRUE, TRUE);
		CHECK(!rider_ejection, "the value from before the downloaded map was not put back");
	}
	else if (!strcmp(name, "not-held"))
	{
		/* nothing held (no map's scripts were checked): nothing put back */
		hs_map_rider_ejection_restore();
		rider_ejection = FALSE;
		hs_map_rider_ejection_restore();
		CHECK(!rider_ejection, "rider_ejection was put back with nothing held");
	}
	else if (!strcmp(name, "extinction-then-bigass"))
	{
		/* a host plays Extinction (off each tick), then Bigass (no script
		sets it): Bigass throws riders out of flipped vehicles, as its
		clients do */
		downloaded_map(TRUE, FALSE);
		downloaded_map(FALSE, FALSE);
		CHECK(rider_ejection, "Extinction's rider_ejection outlived it into the next map");
	}
	else
		return 2;

	return 0;
}
