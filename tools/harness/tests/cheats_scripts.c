#include "harness.h"

#include "cheat_globals.inc"
struct cheat_globals cheat;
static boolean rider_ejection = TRUE, player_autoaim_flag = TRUE, player_magnetism_flag = TRUE;
static boolean client = TRUE;
static int warnings, loads;
#define csmemcmp memcmp
#define csmemset memset
#define cheats_load() (loads++)
#define console_warning(...) (warnings++)
#define error(...) ((void)0)
#define _error_log 0
static boolean network_game_distributed_client(void) { return client; }
static boolean game_time_reset_speed(void) { return FALSE; }
static boolean cheats_network_client_rasterizer_enforce(void) { return FALSE; }
#include "cheats.inc"

/* a client's tick: its rules put back, then the map's scripts, then the frames between */
static void tick(boolean scripts_rider_ejection, int frames)
{
	cheats_network_client_enforce();
	rider_ejection = scripts_rider_ejection;
	cheats_network_client_scripts_ran();
	while (frames-- > 0)
		cheats_network_client_enforce();
}

static void new_map(void)
{
	cheats_dispose_from_old_map();
	cheats_initialize_for_new_map();
	warnings = 0;
}

int main(int argc, char **argv)
{
	char const *name = argc > 1 ? argv[1] : "";
	int i;

	if (!strcmp(name, "map-script"))
	{
		/* Extinction's continuous script turns rider ejection off each tick */
		new_map();
		for (i = 0; i < 300; i++)
			tick(FALSE, 2);
		CHECK(!rider_ejection, "the map's rider_ejection was put back");
		CHECK(warnings == 0, "%d warnings for the map's own script", warnings);
	}
	else if (!strcmp(name, "map-script-cheat"))
	{
		new_map();
		cheats_network_client_enforce();
		cheat.infinite_ammo = TRUE;
		player_magnetism_flag = FALSE;
		cheats_network_client_scripts_ran();
		for (i = 0; i < 10; i++)
			cheats_network_client_enforce();
		CHECK(cheat.infinite_ammo && !player_magnetism_flag, "what the map's scripts set was put back");
		CHECK(warnings == 0, "%d warnings for the map's own script", warnings);
	}
	else if (!strcmp(name, "before-joining"))
	{
		/* set in the console before joining: the host's rules, once */
		cheat.deathless_player = TRUE;
		rider_ejection = FALSE;
		player_autoaim_flag = FALSE;
		new_map();
		for (i = 0; i < 10; i++)
			tick(TRUE, 2);
		CHECK(!cheat.deathless_player && rider_ejection && player_autoaim_flag, "a cheat set before joining stayed");
		CHECK(warnings == 1, "%d warnings, not one", warnings);
	}
	else if (!strcmp(name, "between-ticks"))
	{
		/* changed between the ticks, as only the player could: put back */
		new_map();
		tick(FALSE, 0);
		cheat.omnipotent = TRUE;
		rider_ejection = TRUE;
		cheats_network_client_enforce();
		CHECK(!cheat.omnipotent && !rider_ejection, "a change of the player's own stayed");
		CHECK(warnings == 1, "%d warnings, not one", warnings);
	}
	else if (!strcmp(name, "next-map"))
	{
		/* the last map's rules are not the next one's */
		new_map();
		tick(FALSE, 0);
		cheat.bottomless_clip = TRUE;
		cheats_network_client_scripts_ran();
		new_map();
		CHECK(loads == 2, "cheats.txt not read for each map");
		cheats_network_client_enforce();
		CHECK(rider_ejection && !cheat.bottomless_clip, "the last map's rules kept on the next");
	}
	else if (!strcmp(name, "host"))
	{
		/* the host keeps its own, and records none */
		client = FALSE;
		new_map();
		rider_ejection = FALSE;
		cheat.jetpack = TRUE;
		cheats_network_client_scripts_ran();
		cheats_network_client_enforce();
		CHECK(!rider_ejection && cheat.jetpack && !warnings, "the host's own were changed");
		client = TRUE;
		cheats_network_client_enforce();
		CHECK(rider_ejection && !cheat.jetpack, "the host's own were kept as the map's");
	}
	else if (!strcmp(name, "client-then-host"))
	{
		/* a client's map turned rider ejection off; then the machine hosts:
		the client's map's rules went with it */
		new_map();
		for (i = 0; i < 10; i++)
			tick(FALSE, 2);
		cheat.infinite_ammo = TRUE;
		cheats_network_client_scripts_ran();
		client = FALSE;
		new_map();
		cheats_network_client_enforce();
		CHECK(rider_ejection, "the client's map's rider_ejection stayed off in the machine's own game");
		CHECK(!cheat.infinite_ammo, "the client's map's cheat stayed in the machine's own game");
	}
	else if (!strcmp(name, "client-then-menu"))
	{
		/* leaving to the menu disposes of the map before any next one */
		new_map();
		tick(FALSE, 2);
		client = FALSE;
		cheats_dispose_from_old_map();
		CHECK(rider_ejection, "the client's map's rider_ejection outlived the map");
	}
	else if (!strcmp(name, "host-keeps-own"))
	{
		/* a machine that was no client keeps its own across maps, as the game does */
		client = FALSE;
		new_map();
		rider_ejection = FALSE;
		new_map();
		CHECK(!rider_ejection, "a host's own rider_ejection was put back");
	}
	else
		return 2;

	return 0;
}
