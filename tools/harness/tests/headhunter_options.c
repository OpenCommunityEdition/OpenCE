/* The gametype editor's two score rows and the objective indicator. */
#include "harness.h"
#include <stddef.h>

#define NUMBEROF(a) ((long)(sizeof(a) / sizeof((a)[0])))
#define PIN(n, low, high) ((n) < (low) ? (low) : (n) > (high) ? (high) : (n))
#define VARIANT_FIELD(field) (short)offsetof(struct game_variant, field)
enum { _radar_players_none, _game_variant_draw_object_in_motion_sensor_bit };
struct game_variant
{
	long game_engine_index;
	struct { long score_to_win, goal_radar, flags; real health; boolean teams; } universal_variant;
};
struct game_variant_options { byte mode, radar_players; };
struct widget_instance
{
	char const *name;
	short type;
	boolean visible;
	struct widget_instance *child, *next;
	struct { struct { short selected_index; } list; } parameters;
};
static struct game_variant variant;
static struct game_variant_options options;
static struct { boolean setup; } gametype_edit;
static struct game_variant *edit_variant(void) { return &variant; }
static struct game_variant_options *edit_options(void) { return &options; }
#define gametype_option_setting_index(option) 0
#define setting_write(key, value) TRUE
#define platform_log(...) ((void)0)

#include "under_test.inc"

static void edit(boolean hunting, long limit, short choice)
{
	struct widget_instance minutes = { "koth_score_to_win_spinner", 2 };
	struct widget_instance skulls = { "skulls_to_win_spinner", 2 };
	struct widget_instance radar = { "indicator_options_radar display_spinner", 2 };
	struct widget_instance markers = { .name = "op_radar display", .child = &radar };
	struct widget_instance indicators = { .child = &markers };
	struct widget_instance target = { .name = "op_skulls_to_win", .child = &skulls };
	struct widget_instance time = { .name = "op_score_to_win", .child = &minutes, .next = &target };
	struct widget_instance rules = { .child = &time };

	variant.game_engine_index = game_engine_king;
	options.mode = hunting ? _game_mode_headhunter : _game_mode_none;
	variant.universal_variant.score_to_win = limit;
	variant.universal_variant.goal_radar = 3;
	gametype_options_each(&rules, FALSE);
	gametype_options_each(&indicators, FALSE);
	CHECK(target.visible == hunting && time.visible == !hunting, "wrong score row");
	CHECK((hunting ? skulls : minutes).parameters.list.selected_index == choice, "limit %ld", limit);
	CHECK(radar.parameters.list.selected_index == 3, "missing in-view markers");
	gametype_options_each(&rules, TRUE);
	gametype_options_each(&indicators, TRUE);
	CHECK(variant.universal_variant.score_to_win == limit, "OK changed %ld", limit);
	CHECK(variant.universal_variant.goal_radar == 3, "OK changed the markers");

	minutes.parameters.list.selected_index = 1;
	skulls.parameters.list.selected_index = 7;
	radar.parameters.list.selected_index = 2;
	gametype_options_each(&rules, TRUE);
	gametype_options_each(&indicators, TRUE);
	CHECK(variant.universal_variant.score_to_win == (hunting ? 25 : 2), "wrong units on save");
	CHECK(variant.universal_variant.goal_radar == 2, "cannot turn markers off");
}

int main(void)
{
	edit(TRUE, 25, 7);
	edit(TRUE, 50, 10);
	edit(TRUE, 37, 13);
	edit(TRUE, 0, 0);
	edit(FALSE, 10, 3);
	return 0;
}
