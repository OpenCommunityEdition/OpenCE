/* hud.c's teammates' names, hidden and shown by controls.teammate_names (F3) */
#include <stdio.h>
#include <string.h>

typedef int boolean;
typedef float real;
#define TRUE 1
#define FALSE 0
#define NONE (-1)
#define FLAG(b) (1 << (b))
#define TEST_FLAG(flags, bit) (((flags) & (unsigned)FLAG(bit)) != 0)
#define CHECK(condition) do { if (!(condition)) { printf("line %d: %s\n", __LINE__, #condition); return 1; } } while (0)

#include "halo_keyboard.h"

enum { _player_names_none, _player_names_all, _player_names_allies, _player_names_enemies };

struct player_datum { long team_index; long unit_index; };
struct data_iterator { long datum_index; long next; };

/* the local player, a teammate and an enemy */
static struct player_datum players[] = { { 0, 10 }, { 0, 11 }, { 1, 12 } };
static struct { short local_player_index; } render;
static void *player_data;
static unsigned long held;
static short setting = _player_names_all;
static int allies, enemies;

unsigned long halo_keyboard_actions(short controller_index) { return controller_index == 0 ? held : 0; }
static short hud_player_names_setting(void) { return setting; }
static long local_player_get_player_index(short index) { (void)index; return 0; }
static struct player_datum *player_get(long index) { return &players[index]; }
static boolean game_engine_display_team_indicators(void) { return TRUE; }
static boolean game_engine_running(void) { return TRUE; }
static real hud_player_name_enemy_range(void) { return 25.0f; }
static void game_engine_motion_sensor_viewer(short index) { (void)index; }
static boolean game_engine_draw_object_in_motion_sensor(long unit_index) { (void)unit_index; return TRUE; }
static void data_iterator_new(struct data_iterator *iterator, void *data) { (void)data; iterator->next = 0; }
static void *data_iterator_next(struct data_iterator *iterator)
{
	if (iterator->next >= 3)
		return NULL;
	iterator->datum_index = iterator->next++;
	return &players[iterator->datum_index];
}
static void hud_draw_player_name(long index, boolean ally, boolean indicator, real range)
{
	(void)index; (void)indicator; (void)range;
	if (ally)
		allies++;
	else
		enemies++;
}

static const struct { const char *name; } config_settings[] =
{
	{ "controls.jump" }, { "controls.vote_yes" }, { "controls.teammate_names" }, { "game.name" }
};
static struct { const char *string; } config_values[] = { { "Space" }, { "F1" }, { "F3" }, { "F3" } };
#define NUMBER_OF_CONFIG_SETTINGS 4
#define BOOL int

#include "under_test.inc"

/* a frame with the key down or up: the allies' and enemies' names drawn */
static void frame(boolean down)
{
	held = down ? 1UL << HALO_KEYBOARD_TEAMMATE_NAMES : 0;
	allies = enemies = 0;
	hud_draw_player_names();
}

static int toggle(void)
{
	int index;

	frame(FALSE);
	CHECK(allies == 1 && enemies == 1);
	/* one press, held for many frames, hides them once */
	for (index = 0; index < 50; index++)
	{
		frame(TRUE);
		CHECK(allies == 0 && enemies == 1);
	}
	frame(FALSE);
	CHECK(allies == 0 && enemies == 1);
	frame(TRUE);
	CHECK(allies == 1 && enemies == 1);
	frame(FALSE);
	CHECK(allies == 1 && enemies == 1);
	return 0;
}

/* display.player_names still says whose names show at all */
static int settings(void)
{
	setting = _player_names_enemies;
	frame(FALSE);
	CHECK(allies == 0 && enemies == 1);
	frame(TRUE);
	frame(FALSE);
	CHECK(allies == 0 && enemies == 1);
	frame(TRUE);
	frame(FALSE);
	setting = _player_names_allies;
	frame(FALSE);
	CHECK(allies == 1 && enemies == 0);
	frame(TRUE);
	CHECK(allies == 0 && enemies == 0);
	/* a press while no names are drawn counts too */
	frame(FALSE);
	setting = _player_names_none;
	frame(TRUE);
	CHECK(allies == 0 && enemies == 0);
	frame(FALSE);
	setting = _player_names_all;
	frame(FALSE);
	CHECK(allies == 1 && enemies == 1);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "upgrade"))
	{
		CHECK(!config_f3_bound(2));
		config_values[0].string = "F3";
		CHECK(config_f3_bound(2));
		config_values[0].string = "Space, f3 ";
		CHECK(config_f3_bound(2));
		config_values[0].string = "F30, F13";
		CHECK(!config_f3_bound(2));
		config_values[1].string = " F3 , F1";
		CHECK(config_f3_bound(2));
		return 0;
	}
	if (argc == 2 && !strcmp(argv[1], "toggle"))
		return toggle();
	if (argc == 2 && !strcmp(argv[1], "settings"))
		return settings();
	return 2;
}
