/*
MODS_MENU.C

The Mods list, its pending edits and the targets of the two tabs.
*/

#include "harness.h"

#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define MENU_PANEL_CENTER 1
typedef struct { short x, y; } point2d;
typedef struct { short x0, y0, x1, y1; } rectangle2d;
struct widget_instance { char const *name; struct widget_instance *parent; long definition_tag_index; };
static struct widget_instance list = { "mods_list", NULL, 0 };
static struct widget_instance *active;
static struct { boolean initialized, initialization_thread; } widget_globals;
struct port_mod { long position; int disabled, refusal; };
static struct
{
	long mod_count, ordered[32];
	struct port_mod mods[32];
} port_mods, stored;
static short focused, saved, applied, reverted;
static boolean xbox;

#define pc_menu_tag(tag) ((tag) == 1)
#define gametype_selection_screen(screen) FALSE
#define ui_mouse_menu() active
#define port_mods_status(index, text, size) 0
#define port_mods_revert() (port_mods = stored, reverted++)
#define port_mods_save() (stored = port_mods, saved++)
#define mods_apply() (applied++)
#define focus_row(parent, index) (focused = (index))

static boolean menu_xbox_selection(void) { return xbox; }
#define menu_xbox_prompts() menu_xbox_selection()
#define menu_controller_navigation(port) FALSE
#define menu_controller_caption(...) xbox
#define menu_button_glyph_tab(...) ((void)0)
#define menu_panel_name(box, text, align, scale, ...) ((void)(scale))
#define menu_panel_text(...) ((void)0)
#define menu_panel_bitmap(...) NULL
#define draw_bitmap_in_rect(...) ((void)0)

static short targets;
static struct { rectangle2d bounds; short button; } target[8];

static void ui_widget_port_button_target(struct widget_instance *widget, rectangle2d const *box, short button)
{
	CHECK(widget == &list && targets < 8, "bad target");
	target[targets].bounds = *box;
	target[targets++].button = button;
}

#include "under_test.inc"

static short hit(short x, short y)
{
	point2d offset = { 7, 5 };
	short i, result = NONE;

	targets = 0;
	menu_mods_draw(&list, offset, 0);
	for (i = 0; i < targets; i++)
	{
		rectangle2d box = target[i].bounds;

		if (x >= box.x0 && x < box.x1 && y >= box.y0 && y < box.y1)
		{
			CHECK(result == NONE, "overlapping targets");
			result = target[i].button;
		}
	}
	return result;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	struct widget_instance screen = { "mods_screen", NULL, 1 };
	char name[32];
	struct widget_instance row = { name, &list, 1 };
	long i, mod;

	snprintf(name, sizeof(name), "op_mod_%d", MOD_ROWS);
	stored.mod_count = NUMBEROF(stored.mods);
	for (i = 0; i < stored.mod_count; i++)
		stored.ordered[i] = stored.mods[i].position = i;
	mods_screen_reset();
	mod = mod_at_place(mod_row_place(&row));
	CHECK(pc_menu_mods_active(&screen) && !pc_menu_mods_active(&list) && !pc_menu_mods_active(NULL), "screen");
	screen.definition_tag_index = 0;
	CHECK(!pc_menu_mods_active(&screen), "intercepted another map's widget");
	CHECK(!menu_mods_community() && !menu_mods_button(_gamepad_analog_button_a), "did not open on installed");
	CASE("switch")
	{
		CHECK(mods_move(&row, 1) && focused == MOD_ROWS - 1 && mods_screen.first == 1, "scroll");
		CHECK(mods_toggle(&row) && !port_mods_on(mod), "pending toggle on the moved mod");
		CHECK(menu_mods_button(_gamepad_analog_button_black), "right bumper");
		CHECK(menu_mods_community() && menu_mods_button(_gamepad_analog_button_a) &&
			menu_mods_button(_gamepad_analog_button_x) && menu_mods_button(_gamepad_binary_button_start) &&
			menu_mods_button(_gamepad_binary_button_dpad_up), "input fell through to the mod list");
		menu_mods_button(_gamepad_analog_button_right_trigger);
		menu_mods_button(_gamepad_analog_button_white);
		CHECK(!menu_mods_community() && mods_screen.first == 1 && mods_screen.chosen == MOD_ROWS, "lost mod selection");
		CHECK(mod_at_place(MOD_ROWS) == mod && !port_mods_on(mod) && reverted == 1 && !saved && !applied, "changed draft");
		menu_mods_button(_gamepad_analog_button_white);
		CHECK(mods_menu.category == 1, "lost category");
		menu_mods_button(_gamepad_analog_button_b);
		CHECK(mods_save() && saved == 1 && applied == 1, "save");
		mods_screen_reset();
		CHECK(mod_at_place(MOD_ROWS) == mod && !port_mods_on(mod), "lost saved changes");
	}
	else CASE("targets")
	{
		CHECK(hit(550, 50) == _gamepad_analog_button_black && hit(305, 50) == _gamepad_analog_button_white, "header");
		CHECK(hit(550, 73) == NONE && hit(385, 50) == NONE, "outside or selected tab");
		menu_mods_button(hit(550, 50));
		CHECK(hit(385, 50) != NONE && hit(550, 50) == NONE, "inactive tab");
		menu_mods_button(hit(320, 90));
		CHECK(mods_menu.category == 2, "campaign");
		xbox = TRUE;
		CHECK(hit(210, 90) == NONE && hit(210, 430) == NONE, "category covers the action row");
		menu_mods_button(hit(210, 465));
		CHECK(mods_menu.category == 1, "multiplayer");
		menu_mods_button(hit(550, 430));
		CHECK(!menu_mods_community(), "back");
	}
	else CASE("back")
	{
		CHECK(mods_toggle(&row) && mods_move(&row, 1), "draft");
		menu_mods_button(_gamepad_analog_button_black);
		menu_mods_button(_gamepad_analog_button_left_trigger);
		CHECK(mods_menu.category == 2, "previous category did not wrap");
		CHECK(menu_mods_button(_gamepad_binary_button_back) && !menu_mods_community(), "back left the menu");
		CHECK(!port_mods_on(mod) && mod_at_place(MOD_ROWS) == mod, "back discarded the draft");
		CHECK(!menu_mods_button(_gamepad_analog_button_b), "blocked cancel");
		menu_mods_button(_gamepad_analog_button_white);
		mods_screen_reset();
		CHECK(!menu_mods_community() && !mods_menu.category && reverted == 2 && !saved, "close");
		CHECK(port_mods_on(mod) && mod_at_place(MOD_ROWS - 1) == mod, "cancel kept changes");
	}
	else CASE("empty")
	{
		port_mods.mod_count = 0;
		CHECK(!mods_toggle(&row) && mods_move(NULL, 1) && !mods_screen.chosen, "empty list");
		menu_mods_button(hit(550, 50));
		CHECK(menu_mods_community(), "empty list trapped the player");
		menu_mods_button(hit(385, 50));
		CHECK(!menu_mods_community(), "cannot return");
	}
	else CASE("keyboard")
	{
		active = &screen;
		widget_globals.initialized = TRUE;
		CHECK(!ui_widget_map_selection_active(), "intercepted another map's keys");
		screen.definition_tag_index = 1;
		CHECK(ui_widget_map_selection_active(), "Mods keys");
		screen.name = "mp_map_select_screen";
		CHECK(ui_widget_map_selection_active(), "map selection keys");
		screen.name = "main_menu";
		CHECK(!ui_widget_map_selection_active(), "intercepted main menu keys");
	}
	else return 2;
	return 0;
}
