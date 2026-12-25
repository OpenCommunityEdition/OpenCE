#include "harness.h"

#include "config.inc"
enum { MAXIMUM_NUMBER_OF_LOCAL_PLAYERS = 4, PLAYERS = 4 };
struct player_datum { short local_player_index; };
#include "structures.inc"
static struct hud_nav_point_player_datum *nav_point_data;
static struct player_datum players[PLAYERS];
static byte game_state[0x10000];
static unsigned long allocated;
static int errors;
static void *game_state_malloc(char const *name, char const *type, unsigned long size)
{
	allocated = size;
	memset(game_state, 0x55, sizeof(game_state));
	return game_state;
}
static void *csmemset(void *buffer, int value, unsigned long size) { return memset(buffer, value, size); }
static struct player_datum *player_get(long index) { return &players[index]; }
static void error(int priority, char const *format, ...) { errors++; }
#include "under_test.inc"

/* the nav points a player's HUD has on */
static int count(short local_player_index)
{
	int index, result = 0;

	for (index = 0; index < MAXIMUM_NUMBER_OF_NAV_POINTS; index++)
		result += nav_point_data[local_player_index].nav_points[index].type != NONE;
	return result;
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];
	long index;

	for (index = 0; index < PLAYERS; index++)
		players[index].local_player_index = (short)index;
	hud_initialize_nav_points();
	hud_initialize_nav_points_for_new_map();
	CASE("empty")
	{
		/* a new map: none on, for any player, and nothing past them cleared */
		for (index = 0; index < PLAYERS; index++)
			CHECK(count((short)index) == 0, "player %ld starts with %d", index, count((short)index));
		CHECK(allocated == PLAYERS * sizeof(*nav_point_data), "%lu bytes allocated", allocated);
		CHECK(game_state[allocated] == 0x55, "written past the nav points");
	}
	CASE("many")
	{
		/* every player's HUD full, with the last player's inside what was allocated */
		long player;

		for (player = 0; player < PLAYERS; player++)
			for (index = 0; index < MAXIMUM_NUMBER_OF_NAV_POINTS; index++)
				hud_activate_nav_point(0, player, _hud_nav_point_type_object, 100 + index, 0.f);
		for (player = 0; player < PLAYERS; player++)
			CHECK(count((short)player) == MAXIMUM_NUMBER_OF_NAV_POINTS, "player %ld has %d", player, count((short)player));
		CHECK(count(0) > 4, "no more than the Xbox's");
		CHECK(!errors, "%d errors", errors);
		CHECK(game_state[allocated] == 0x55, "written past the nav points");
	}
	CASE("full")
	{
		/* one past the last is refused, and one taken off makes room for it */
		for (index = 0; index < MAXIMUM_NUMBER_OF_NAV_POINTS; index++)
			hud_activate_nav_point(0, 0, _hud_nav_point_type_object, 100 + index, 0.f);
		hud_activate_nav_point(0, 0, _hud_nav_point_type_object, 99, 0.f);
		CHECK(errors == 1 && count(0) == MAXIMUM_NUMBER_OF_NAV_POINTS, "%d errors, %d on", errors, count(0));
		hud_deactivate_nav_point(0, _hud_nav_point_type_object, 105);
		CHECK(count(0) == MAXIMUM_NUMBER_OF_NAV_POINTS - 1, "%d on", count(0));
		hud_activate_nav_point(0, 0, _hud_nav_point_type_object, 99, 0.f);
		CHECK(errors == 1 && count(0) == MAXIMUM_NUMBER_OF_NAV_POINTS, "%d errors, %d on", errors, count(0));
	}
	CASE("again")
	{
		/* one already on is changed, not added */
		hud_activate_nav_point(0, 0, _hud_nav_point_type_flag, 7, 0.f);
		hud_activate_nav_point(1, 0, _hud_nav_point_type_flag, 7, 0.f);
		CHECK(count(0) == 1, "%d on", count(0));
	}
	return 0;
}
