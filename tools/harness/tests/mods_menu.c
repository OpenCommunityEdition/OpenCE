/*
MODS_MENU.C

The Mods list, its pending edits and the targets of the two tabs.
*/

#include "harness.h"

#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(a,b,c) MIN(MAX(a,b),c)
#define MENU_PANEL_CENTER 1
typedef struct { short x, y; } point2d;
typedef struct { short x0, y0, x1, y1; } rectangle2d;
struct widget_instance { char const *name; struct widget_instance *parent; long definition_tag_index; struct widget_instance *focused_child; };
static struct widget_instance list = { "mods_list", NULL, 0, NULL };
static struct widget_instance *active;
static struct { boolean initialized, initialization_thread; } widget_globals;
struct port_mod { long position, saved_position; int disabled, saved_disabled, refusal; char const *folder; };
static struct
{
	long mod_count, ordered[32];
	struct port_mod mods[32];
} port_mods, stored;
static short focused, saved, applied, reverted;
static boolean xbox;
static short layout = 10;

#define pc_menu_tag(tag) ((tag) == 1)
#define gametype_selection_screen(screen) FALSE
#define ui_mouse_menu() active
#define port_mods_status(index, text, size) 0
#define port_mods_revert() (port_mods = stored, reverted++)
#define port_mods_save() (stored = port_mods, saved++)
#define mods_apply() (applied++)
#define focus_row(parent, index) (focused = (index))
static struct widget_instance *named(struct widget_instance *screen, char const *name, short index) { return &list; }
#define ui_play_audio_feedback_sound(...) ((void)0)
#define menu_map_selection_rows() (xbox ? 3 : layout)
#define halo_screen_ui_offset_current() 0
#define mods_pictures_clear() ((void)0)

static boolean menu_xbox_selection(void) { return xbox; }
#define menu_xbox_prompts() menu_xbox_selection()
#define menu_controller_navigation(port) FALSE
#define menu_controller_caption(...) xbox
#define menu_button_glyph_tab(...) ((void)0)
#define menu_panel_name(box, text, align, scale, ...) ((void)(scale))
static short draw_text(void) { return 1; }
#define menu_panel_text(...) draw_text()
#define menu_panel_bitmap(...) NULL
#define draw_bitmap_in_rect(...) ((void)0)
#define draw_gradient_quad(...) ((void)0)
#define menu_xbox_prompt(box, button, port, label, ...) ((void)(label))
#define menu_panel_label(...) ((void)0)
#define menu_panel_prompt(...) ((void)0)
#define menu_panel_draw(box) ((void)(box))
#define menu_panel_join(...) ((void)0)
#define menu_selection_cards(selected, offset, count, arrows) ((void)(arrows))
#define mods_label(label, ...) ((void)(label))
#define mods_headings(...) ((void)0)
#define mods_preview(...) ((void)0)
#define mods_card(...) ((void)0)
#define mods_row(...) ((void)0)
struct mod_label { int unused; };

static short targets, row_targets;
static rectangle2d hit_rows[7];
static struct { rectangle2d bounds; short button; } target[16];

static void ui_widget_port_editor_target(struct widget_instance *widget, rectangle2d const *box)
{
	CHECK(widget == &list && row_targets < NUMBEROF(hit_rows), "bad row target");
	hit_rows[row_targets++] = *box;
}

static void ui_widget_port_button_target(struct widget_instance *widget, rectangle2d const *box, short button)
{
	CHECK(widget == &list && targets < NUMBEROF(target), "bad target");
	target[targets].bounds = *box;
	target[targets++].button = button;
}

/* Only the chosen mod's own regular preview may reach the PNG reader. */
#define MAXIMUM_PATH_LENGTH 64
#define platform_data_root() "root"
static struct posix_file_information { unsigned long size_low, size_high; } preview;
static int link, short_read, opened;
typedef int SDL_IOStream;

static int posix_plain_entry(char const *path, int directory)
{
	CHECK(!strcmp(path, directory ? "root/mods/audio" : "root/mods/audio/preview.png"), "preview path");
	return link != (directory ? 1 : 2);
}

#define posix_stat(path, file) (*(file) = preview, 0)
#define SDL_IOFromFile(path, mode) (opened++, &opened)
#define SDL_ReadIO(stream, bytes, size) ((size) - short_read)
#define SDL_CloseIO(stream) ((void)0)

static unsigned char *png_decode_rgba(unsigned char const *bytes, unsigned long size, unsigned long maximum,
	unsigned long side, unsigned long decoded, unsigned long *width, unsigned long *height)
{
	CHECK(size == 16 && maximum == 4194304 && side == 2048 && decoded == 16777216, "preview bounds");
	return (unsigned char *)"pixels";
}

#include "under_test.inc"

static short hit(short x, short y)
{
	point2d offset = { 7, 5 };
	struct mods_view view = { 0 };
	short i, result = NONE;

	view.count = (short)port_mods_count();
	view.focused_button = NONE;
	for (i = 0; i < MOD_ROWS; i++)
		view.rows[i] = &list;
	targets = row_targets = 0;
	menu_mods_draw(&list, offset, 0, &view);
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
	struct widget_instance screen = { "mods_screen", NULL, 1, NULL };
	char name[32];
	struct widget_instance row = { name, &list, 1, NULL };
	long i, mod;

	snprintf(name, sizeof(name), "op_mod_%d", MOD_ROWS);
	stored.mod_count = NUMBEROF(stored.mods);
	for (i = 0; i < stored.mod_count; i++)
		stored.ordered[i] = stored.mods[i].position = stored.mods[i].saved_position = i;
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
	else CASE("layouts")
	{
		hit(0, 0);
		CHECK(row_targets == 7 && hit_rows[0].y0 == 118 && hit_rows[6].y1 == 399, "original");
		CHECK(menu_mods_page(340, 460, 8) == -1 && menu_mods_page(370, 460, 7) == 0, "original pages");
		layout = 5;
		hit(0, 0);
		CHECK(row_targets == 5 && hit_rows[0].y0 == 113 && hit_rows[4].y1 == 399, "filmstrip");
		CHECK(menu_mods_page(370, 460, 7) == 1, "filmstrip pages");
		xbox = TRUE;
		CHECK(hit(130, 430) == _gamepad_analog_button_x && hit(240, 430) == _gamepad_analog_button_y &&
			hit(350, 430) == _gamepad_analog_button_a && hit(500, 430) == _gamepad_analog_button_b, "action row");
		CHECK(hit(120, 466) == NONE && hit(230, 466) == _gamepad_analog_button_right_trigger, "first mod");
		CHECK(row_targets == 3 && hit_rows[0].x0 == 82 && hit_rows[2].x1 == 576, "Xbox");
		CHECK(menu_mods_page(50, 200, 7) == -1 && menu_mods_page(581, 200, 7) == 1, "Xbox pages");
		port_mods.mod_count = 1;
		CHECK(hit(230, 466) == NONE && row_targets == 1 && !menu_mods_page(581, 200, 1), "one mod");
	}
	else CASE("cards")
	{
		xbox = TRUE;
		strcpy(name, "op_mod_1");
		list.focused_child = &row;
		CHECK(mods_direction(&screen, _gamepad_binary_button_dpad_right) && mods_screen.chosen == 1, "next card");
		CHECK(mods_scroll(&screen, 1, TRUE, FALSE) && mods_screen.chosen == 3 && !focused, "next group");
		CHECK(menu_mods_button(_gamepad_analog_button_y) && menu_mods_details(), "details");
		CHECK(hit(550, 50) == NONE && !row_targets && !menu_mods_page(581, 200, 7), "target behind details");
		CHECK(menu_mods_button(_gamepad_analog_button_x) && menu_mods_details(), "save through details");
		CHECK(mods_scroll(&screen, 1, FALSE, TRUE) && mods_screen.chosen == 3, "wheel through details");
		CHECK(menu_mods_button(hit(550, 430)) && !menu_mods_details(), "close details");
		CHECK(mods_direction(&screen, _gamepad_analog_button_right_trigger) && mods_screen.chosen == 4, "move right");
		CHECK(mods_scroll(&screen, -8, FALSE, TRUE) && !mods_screen.chosen, "clamp wheel");
		CHECK(mods_direction(&screen, _gamepad_binary_button_dpad_left) && mods_screen.chosen == 31, "wrap");
	}
	else CASE("pending")
	{
		CHECK(!port_mods_changed(), "new list");
		CHECK(mods_toggle(&row) && port_mods_changed(), "toggle");
		CHECK(mods_toggle(&row) && !port_mods_changed(), "undo toggle");
		CHECK(mods_move(&row, 1) && port_mods_changed(), "reorder");
		CHECK(mods_move(&row, -1) && !port_mods_changed(), "undo reorder");
	}
	else CASE("art")
	{
		unsigned long w, h;

		port_mods.mods[0].folder = "audio";
		CHECK(!port_mods_preview(-1, &w, &h) && !port_mods_preview(32, &w, &h), "invalid index");
		CHECK(!port_mods_preview(0, &w, &h), "empty file");
		preview.size_low = 4194305;
		CHECK(!port_mods_preview(0, &w, &h), "oversize");
		preview.size_low = 16;
		preview.size_high = 1;
		CHECK(!port_mods_preview(0, &w, &h), "truncated size");
		preview.size_high = 0;
		for (link = 1; link <= 2; link++)
			CHECK(!port_mods_preview(0, &w, &h), "linked mod or artwork");
		CHECK(!opened, "opened a rejected preview");
		link = 0;
		short_read = 1;
		CHECK(!port_mods_preview(0, &w, &h), "short read");
		short_read = 0;
		CHECK(port_mods_preview(0, &w, &h) && opened == 2, "valid preview");
	}
	else return 2;
	return 0;
}
