/*
MAP_SELECTION_NAVIGATION.C

The PC selection lists and Xbox cards.
*/

#include "harness.h"

#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(a,b,c) MIN(MAX(a,b),c)

static short visible_rows;
#define config_changes() ((unsigned long)visible_rows)
#define config_string(key) (visible_rows == 3 ? "xbox" : visible_rows == 5 ? "filmstrip" : "original")
#define MAXIMUM_ROWS 16
#define pc_menu_mods_active(screen) FALSE
#define menu_mods_page(x, y, count) 0
#define menu_mods_community() FALSE
#define menu_community_click(x, y) FALSE
#define menu_community_scroll(steps) FALSE
#define mods_scroll(screen, delta, page, wheel) FALSE
#define mods_direction(screen, button) FALSE
#define NUMBER_OF_GAME_DIFFICULTY_LEVELS 4

typedef struct { short x0, y0, x1, y1; } rectangle2d;
struct widget_instance
{
	char const *name;
	struct widget_instance *parent, *child, *next, *focused_child;
	boolean visible;
	short vertical_offset;
	struct { short number_of_sprite_frames, current_frame_index; } animation;
	struct { struct { short selected_index; } list; } parameters;
	struct widget_instance *previous;
	short type, definition_tag_index;
	boolean disabled;
};

static struct { struct { short count; } child_widgets; } definition;
#define ui_widget_definition_get(tag) (&definition)
#define widget_instance_get_topmost_parent(widget) (widget)
#define widget_instance_can_handle_events(widget) TRUE
#define widget_instance_can_receive_events(widget) TRUE
#define widget_instance_refocus_passthrough(widget) ((void)(widget))
struct mcc_map_browser { short chosen, count; };
static struct mcc_map_browser mcc_solo_browser, mcc_host_browsers[2];
static struct { short first, color; } color_list;
static struct { short first, chosen, count; } profile_list;
static struct { short kind, first, chosen, step; boolean hosting, campaign; }
	level_list, map_list, mcc_solo_list, mcc_host_list;

#define pc_menu_tag(tag) TRUE
#define CUSTOM_MAP_LIST_ROWS 9
#define ROW_TEXT_LENGTH 64
#define list_scrolls_at_end() FALSE
#define map_own_list(list) FALSE
#define text_set(widget,text) ((void)0)
static struct
{
	short bank_count, bank_shown, gametype_first, gametype_chosen;
	short bank[26];
	long gametypes[26];
} multiplayer;

static void gametype_bank_read(short bank)
{
	multiplayer.bank_shown = bank;
	multiplayer.bank_count = bank == 2 ? 0 : 26;
	multiplayer.gametype_first = multiplayer.gametype_chosen = 0;
}
#define ui_play_audio_feedback_sound(sound) ((void)0)
#define mcc_map_browser_open(browser,campaign) ((void)0)
#include "custom_edition_folders.h"
#include <wchar.h>
#ifdef _WIN32
#define csstrcasecmp _stricmp
#else
#include <strings.h>
#define csstrcasecmp strcasecmp
#endif
#define ustrncpy wcsncpy
#define CUSTOM_EDITION_MAP_DIRECTORY "d:\\custom_maps\\"
#define CUSTOM_EDITION_MAPS_MAXIMUM 32
#include "browser.inc"
struct custom_edition_map { char folder[96], name[52]; wchar_t display_name[64]; };
static struct { struct custom_edition_map maps[32], campaigns[32]; short count, campaign_count; }
	custom_edition_maps_globals;
static struct custom_edition_map_browser custom_solo_browser, custom_host_browsers[2];
boolean custom_edition_browser_back(struct custom_edition_map_browser *browser);
#define custom_edition_maps_count(sp) ((sp) ? custom_edition_maps_globals.campaign_count : custom_edition_maps_globals.count)
static short custom_edition_maps_display_index_of(boolean campaign, short index)
{
	return index == NONE ? NONE : (campaign ? 0x6000 : 0x4000) + index;
}
#define map_kind_count(kind,mp,solo) 31
#define map_step_count() 31
#define map_step_open(list,step,entry) ((void)0)
#define map_list_update(list) ((void)0)
#define level_list_update(list) ((void)0)

enum { BUTTON_A, BUTTON_B, BUTTON_X, BUTTON_Y };
static void map_difficulty_text(short difficulty, wchar_t *text) { text[0] = 0; }

#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))
static int progress_reads;

static unsigned mcc_progress_flags(long profile, char const *level)
{
	progress_reads++;
	return profile == 1 && !strcmp(level, "mcc_maps\\second") ? 4 : 0;
}

static void forge_edit_maps_select_state(short **first, short **chosen, short *count)
{
	static short f, c;
	*first = &f;
	*chosen = &c;
	*count = 0;
}
static void forge_edit_maps_on_selection_changed(void) {}
static boolean forge_edit_maps_change_tab(struct widget_instance *list, short tab)
{
	(void)list;
	(void)tab;
	return FALSE;
}

#include "under_test.inc"

static void entry_name(short entry, wchar_t *text)
{
	text[0] = L'A' + entry;
	text[1] = 0;
}

static void check_navigation(char const *case_name, boolean solo)
{
	struct widget_instance screen = { solo ? "solo_level_select_screen" : "connected_map_select_wrapper" };
	struct widget_instance list = { solo ? "solo_level_select_list" : "mp_map_select_list_2", &screen };
	struct widget_instance rows[11] = { 0 };
	short i;

	screen.child = &list;
	list.child = rows;
	rows[0].name = "list_item_0";
	for (i = 1; i <= visible_rows; i++)
	{
		rows[i - 1].next = &rows[i];
		rows[i].name = "list_item_row";
		rows[i].parent = &list;
	}
	level_list.kind = MAP_KIND_SINGLEPLAYER;
	map_list.kind = MAP_KIND_MULTIPLAYER;
	map_list.hosting = TRUE;
	CASE("xbox")
	{
		rectangle2d box, bank;
		struct widget_instance bar = { "mp_map_select_button_bar", &list };
		struct widget_instance back = { "common_button_back", &bar };

		CHECK(menu_player_selection_rows() == 3 && menu_map_selection_rows() == 3, "card count");
		profile_list.count = 1;
		CHECK(profile_item_count() == 3, "new profile slots");
		profile_list.count = 3;
		CHECK(profile_item_count() == 4, "new profile after a full page");
		for (i = 1; i <= 3; i++)
		{
			pc_menu_map_selection_hit_bounds(&rows[i], &box);
			CHECK(box.x0 == 75 + (i - 1) * 167 && box.y0 == 77 && box.y1 == 401, "card %d", i);
			menu_map_selection_tab(TRUE, FALSE, i - 1, &bank);
			CHECK(bank.x0 + bank.x1 == box.x0 + box.x1 && bank.y1 < box.y0, "off-centre bank %d", i);
		}
		pc_menu_map_selection_hit_bounds(&back, &box);
		CHECK(box.x0 < 400 && box.x1 < 470, "back should precede select");
		list.focused_child = &rows[1];
		for (i = 0; i < 3; i++)
			CHECK(pc_menu_map_selection_button(&screen, _gamepad_binary_button_dpad_right), "right");
		CHECK((solo ? level_list.first : map_list.first) == 1, "scroll beyond third card");
		CHECK(pc_menu_map_selection_click(&screen, 55, 200) && list.focused_child == &rows[2], "left arrow");
		CHECK(pc_menu_map_selection_click(&screen, 580, 200) && list.focused_child == &rows[3], "right arrow");
		CHECK(pc_menu_map_selection_click(&screen, 410, 54), "custom edition");
		CHECK(pc_menu_map_selection_click(&screen, 145, 425) == !solo, "campaign");
		if (!solo)
		{
			map_list.step = MAP_STEP_DIFFICULTIES;
			rows[3].next = &rows[4];
			rows[4].name = "list_item_row";
			rows[4].parent = &list;
			list.focused_child = &rows[4];
			map_list.first = 0;
			CHECK(map_kind_rows_update(&list, &map_list.first, 4, map_difficulty_text) == 3 && rows[4].visible,
				"Legendary lost when the map page has three cards");
			CHECK(!pc_menu_map_selection_click(&screen, 55, 200), "hidden arrow");
			CHECK(!pc_menu_map_selection_button(&screen, _gamepad_binary_button_dpad_right), "difficulty is vertical");
		}
	}
	CASE("back")
	{
		struct widget_instance wrapper = { "gametype_select_screen_wrapper" };
		struct widget_instance header = { "header", &screen };
		struct widget_instance *root = solo ? &screen : &wrapper;

		if (!solo)
		{
			screen.name = "gametype_select_screen";
			list.name = "gametype_select_list_2";
			gametype_bank_read(GAMETYPE_BANK_STANDARD);
			wrapper.child = wrapper.focused_child = &screen;
			screen.parent = &wrapper;
		}
		screen.definition_tag_index = 1;
		screen.child = &header;
		header.next = screen.focused_child = &list;
		list.type = _ui_widget_type_column_list;
		focus_row(&list, 2);
		/* (the initializer chose the row before history restored focus to the list) */
		widget_instance_set_focused_child_by_index(1, root, 1);
		CHECK(pc_menu_map_selection_button(root, _gamepad_binary_button_dpad_down),
			"first press after Back was lost");
		CHECK(focused_row(&list) == 3, "Back lost the selected row");
	}
	CASE("empty")
	{
		struct widget_instance bar = { "button_bar" }, ok = { "ok" }, back = { "back" };
		short first = 0;

		rows[visible_rows].next = &bar;
		bar.child = bar.focused_child = &ok;
		ok.next = &back;
		ok.visible = back.visible = TRUE;
		focus_row(&list, 1);
		CHECK(map_kind_rows_update(&list, &first, 0, entry_name) == NONE, "selected a missing map");
		CHECK(!ok.visible && back.visible && list.focused_child == &bar && bar.focused_child == &back,
			"empty category did not offer only Back");
		focus_row(&list, 1);
		CHECK(map_kind_rows_update(&list, &first, 1, entry_name) == 0, "lost selection after changing tabs");
		CHECK(ok.visible && bar.focused_child == &ok, "OK did not return with the maps");
	}
	CASE("styles")
	{
		struct widget_instance menus = { "menus_spinner", &rows[0] };
		char const *names[] = { "op_menus", "op_map_selection_layout", "op_map_thumbnail_style",
			"op_high_res_hud", "op_high_res_text", "op_widescreen_loading", "button_bar" };

		for (i = 0; i < 7; i++)
		{
			rows[i].name = names[i];
			rows[i].visible = TRUE;
			rows[i].parent = &list;
			rows[i].vertical_offset = i == 6 ? 414 : 73 + 30 * i;
			rows[i].next = i == 6 ? NULL : &rows[i + 1];
		}
		rows[0].child = &menus;
		focus_row(&list, 2);
		menus.parameters.list.selected_index = 1;
		menu_style_rows_show(&list);
		menu_style_rows_show(&list);
		CHECK(!rows[1].visible && !rows[2].visible && list.focused_child == rows, "Xbox kept a style row");
		CHECK(rows[3].vertical_offset == 103 && rows[5].vertical_offset == 163, "gap on Xbox");
		menus.parameters.list.selected_index = 0;
		menu_style_rows_show(&list);
		menu_style_rows_show(&list);
		CHECK(rows[1].visible && rows[2].visible, "PC did not restore both style rows");
		CHECK(rows[3].vertical_offset == 163 && rows[5].vertical_offset == 223, "PC rows moved");
		CHECK(rows[6].vertical_offset == 414, "styles moved the footer");
	}
	CASE("editor-empty")
	{
		struct widget_instance bar = { "playlist_button_bar" }, create = { "new" }, remove = { "delete" };
		struct widget_instance ok = { "playlist_button_ok" }, back = { "back" };
		short first = 0;

		list.name = "playlist_select_list";
		rows[visible_rows].next = &bar;
		bar.child = &create;
		bar.focused_child = &ok;
		create.next = &remove;
		remove.next = &ok;
		ok.next = &back;
		create.visible = remove.visible = ok.visible = back.visible = TRUE;
		map_kind_rows_update(&list, &first, 0, entry_name);
		CHECK(create.visible && back.visible && !ok.visible && !remove.visible, "wrong empty editor actions");
		CHECK(bar.focused_child == &create, "empty editor focused a hidden button");
		bar.focused_child = &back;
		map_kind_rows_update(&list, &first, 0, entry_name);
		CHECK(bar.focused_child == &back, "cannot reach Back from Create New");
		map_kind_rows_update(&list, &first, 1, entry_name);
		CHECK(ok.visible && remove.visible, "editor actions did not return with saved variants");
	}
	CASE("controller")
	{
		short *first = solo ? &level_list.first : &map_list.first;

		*first = 0;
		focus_row(&list, 1);
		for (i = 1; i < 31; i++)
		{
			CHECK(pc_menu_map_selection_button(&screen, _gamepad_binary_button_dpad_down), "lost focus at %d", i);
			CHECK(*first + focused_row(&list) - 1 == i, "missed entry %d", i);
		}
		CHECK(!pc_menu_map_selection_button(&screen, _gamepad_binary_button_dpad_down), "blocked footer");
		CHECK(pc_menu_map_selection_scroll(&screen, 50) && !*first && focused_row(&list) == 1, "wheel wrapped");
		CHECK(pc_menu_map_selection_button(&screen, _gamepad_analog_button_white), "left bumper");
		CHECK((solo ? level_list.kind : map_list.kind) == (solo ? MAP_KIND_MCC_SINGLEPLAYER :
			MAP_KIND_MCC_MULTIPLAYER), "wrong MCC category");
		CHECK(pc_menu_map_selection_button(&screen, _gamepad_analog_button_right_trigger) == !solo, "trigger");
		map_list.hosting = FALSE;
		CHECK(!pc_menu_map_selection_button(&screen, _gamepad_analog_button_left_trigger), "split-screen campaign");
	}
	if (!strcmp(case_name, "gametype") || !strcmp(case_name, "editor"))
	{
		if (solo)
			return;
		screen.name = "gametype_select_screen";
		list.name = !strcmp(case_name, "editor") ? "playlist_select_list" : "gametype_select_list_2";
		gametype_bank_read(GAMETYPE_BANK_STANDARD);
		for (i = 0; i < multiplayer.bank_count; i++)
		{
			multiplayer.bank[i] = multiplayer.bank_count - 1 - i;
			multiplayer.gametypes[i] = 100 + i;
		}
		focus_row(&list, 1);
		for (i = 1; i < multiplayer.bank_count; i++)
		{
			CHECK(pc_menu_map_selection_button(&screen, _gamepad_binary_button_dpad_down), "stopped at %d", i);
			CHECK(multiplayer.gametype_first + focused_row(&list) - 1 == i, "missed gametype %d", i);
		}
		if (!strcmp(case_name, "editor"))
		{
			CHECK(gametype_edit_profile(&list) == 100, "activated the previous gametype before redraw");
			list.focused_child = NULL;
			CHECK(gametype_edit_profile(&list) == 100, "lost selection on footer");
		}
		CHECK(pc_menu_map_selection_click(&screen, 210, 86), "OpenCE tab");
		CHECK(multiplayer.bank_shown == GAMETYPE_BANK_OPENCE && !multiplayer.gametype_first, "bank reset");
		CHECK(!pc_menu_map_selection_click(&screen, 200, 110), "unexpected second tab row");
		CHECK(pc_menu_map_selection_button(&screen, _gamepad_analog_button_black), "next bank");
		CHECK(multiplayer.bank_shown == GAMETYPE_BANK_CUSTOM && !multiplayer.bank_count, "empty custom bank");
		CHECK(gametype_edit_profile(&list) == NONE, "activated an empty bank");
		screen.name = "gametype_select_screen_wrapper";
		CHECK(pc_menu_map_selection_button(&screen, _gamepad_analog_button_black), "wrap from Custom");
		CHECK(multiplayer.bank_shown == GAMETYPE_BANK_STANDARD && focused_row(&list) == 1, "return to Standard");
		CHECK(pc_menu_map_selection_scroll(&screen, -50), "gametype wheel");
		CHECK(multiplayer.gametype_first + visible_rows == multiplayer.bank_count, "last gametype");
	}
	CASE("difficulty")
	{
		rectangle2d top, bottom;

		if (solo)
			return;
		for (i = MAP_KIND_SINGLEPLAYER; i <= MAP_KIND_MCC_SINGLEPLAYER; i += 2)
		{
			short *step = map_kind_mcc(i) ? &mcc_host_list.step : &map_list.step;

			map_list.kind = i;
			*step = MAP_STEP_DIFFICULTIES;
			CHECK(!pc_menu_map_selection_click(&screen, 209, 86), "hidden format tab");
			CHECK(!pc_menu_map_selection_click(&screen, 296, 110), "hidden multiplayer tab");
			CHECK(!pc_menu_map_selection_button(&screen, _gamepad_analog_button_black), "hidden bumper");
			CHECK(!pc_menu_map_selection_button(&screen, _gamepad_analog_button_left_trigger), "hidden trigger");
			CHECK(map_list.kind == i && *step == MAP_STEP_DIFFICULTIES, "left difficulty selection");
			pc_menu_map_selection_hit_bounds(&rows[1], &top);
			pc_menu_map_selection_hit_bounds(&rows[NUMBER_OF_GAME_DIFFICULTY_LEVELS], &bottom);
			CHECK(top.x0 == 51 && top.y0 == 78 && top.x1 == 283 && bottom.y1 == 209, "solo difficulty layout");
			*step = MAP_STEP_MAPS;
			CHECK(pc_menu_map_selection_button(&screen, _gamepad_analog_button_black), "bumper after Back");
			CHECK(map_list.kind == (i + 2) % NUMBER_OF_MAP_KINDS, "format after Back");
		}
	}
	CASE("players")
	{
		char const *screens[] = { "color_select_screen", "player_profile_manager_screen",
			"player_2_profile_screen", "player_profile_screen" };
		short capacity = visible_rows == 5 ? 5 : 11;
		short s;

		screen.focused_child = &list;
		profile_list.count = 13;
		CHECK(menu_player_selection_rows() == capacity, "player rows");
		CHECK(map_kind_first(17, 18, capacity) == 18 - capacity, "last colour");
		CHECK(map_kind_first(1, 2, capacity) == 0, "new profile after the only player");
		for (s = 0; s < 4; s++)
		{
			short bottom = 0;

			screen.name = screens[s];
			CHECK(!pc_menu_map_selection_active(&screen), "player list claimed map tabs");
			for (i = 0; i < capacity; i++)
			{
				rectangle2d box = { 0 };

				rows[i].parent = &list;
				pc_menu_map_selection_hit_bounds(&rows[i], &box);
				CHECK(box.y0 > bottom && box.y1 - box.y0 == (capacity == 5 ? 56 : 26), "player row %d", i);
				CHECK(i || box.y0 == PREVIEW_TOP, "first player row");
				CHECK(box.x0 == 20 && box.x1 == (capacity == 5 ? 389 : 400), "player target width");
				bottom = box.y1;
			}
			CHECK(bottom == PREVIEW_BOTTOM, "last player row");
			CHECK(pc_menu_map_selection_scroll(&screen, -50), "wheel through player list");
			CHECK(focused_row(&list) == capacity - 1, "last visible player row");
			CHECK((s ? profile_list.first : color_list.first) == (s ? 14 : 18) - capacity,
				"last colour or create profile");
			CHECK((s ? profile_list.chosen : color_list.color) == (s ? 13 : 17), "selection before redraw");
			CHECK(pc_menu_map_selection_scroll(&screen, 1), "second wheel event before redraw");
			CHECK((s ? profile_list.chosen : color_list.color) == (s ? 12 : 16), "consecutive wheel events");
			CHECK(pc_menu_map_selection_scroll(&screen, 50), "wheel back");
			CHECK(focused_row(&list) == 0 && !(s ? profile_list.first : color_list.first), "first player row");
		}
	}
	CASE("pointer")
	{
		rectangle2d box = { 0 };
		short bottom = 0;

		CHECK(pc_menu_map_selection_click(&screen, 209, 86), "CE label");
		CHECK((solo ? level_list.kind : map_list.kind) == (solo ? MAP_KIND_CUSTOM_SINGLEPLAYER :
			MAP_KIND_CUSTOM_MULTIPLAYER), "CE selection");
		CHECK(pc_menu_map_selection_click(&screen, 128, 110) == !solo, "Campaign label");
		CHECK(!pc_menu_map_selection_click(&screen, 480, 110), "preview changed category");
		for (i = 1; i <= visible_rows; i++)
		{
			pc_menu_map_selection_hit_bounds(&rows[i], &box);
			CHECK(box.y0 >= bottom && box.y1 > box.y0 && box.x0 == 20 && box.x1 <= 400, "row %d", i);
			bottom = box.y1;
		}
		CHECK(bottom == PREVIEW_BOTTOM, "last hit box is off the bottom edge");
		screen.name = "gametype_select_screen";
		CHECK(!pc_menu_map_selection_click(&screen, 209, 86), "intercepted unrelated menu");
	}
}

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	short kind, chosen, first;

	CASE("custom-folders")
	{
		struct custom_edition_map_browser *mp = custom_browser(MAP_KIND_CUSTOM_MULTIPLAYER, FALSE);
		struct custom_edition_map_browser *sp = custom_browser(MAP_KIND_CUSTOM_SINGLEPLAYER, TRUE);
		struct custom_edition_map *maps = custom_edition_maps_globals.maps;
		wchar_t text[64];

		strcpy(maps[0].folder, CUSTOM_EDITION_MAP_DIRECTORY "Zulu\\");
		strcpy(maps[0].name, "a");
		strcpy(maps[1].folder, CUSTOM_EDITION_MAP_DIRECTORY);
		strcpy(maps[1].name, "loose");
		strcpy(maps[2].folder, CUSTOM_EDITION_MAP_DIRECTORY "Alpha Pack\\");
		strcpy(maps[2].name, "b");
		strcpy(maps[3].folder, "h:\\maps\\");
		strcpy(maps[3].name, "installed");
		maps[4] = maps[0];
		strcpy(maps[4].name, "second");
		wcscpy(maps[4].display_name, L"Second");
		custom_edition_maps_globals.count = 5;
		custom_edition_maps_globals.campaigns[0] = maps[2];
		custom_edition_maps_globals.campaign_count = 1;
		custom_edition_browser_open(mp, FALSE, NONE);
		custom_edition_browser_open(sp, TRUE, NONE);
		CHECK(mp->count == 4 && sp->count == 1, "duplicate or empty folders");
		custom_edition_browser_text(mp, 0, text, 64);
		CHECK(!wcscmp(text, L"[Alpha Pack]"), "folder order or title");
		CHECK(map_kind_display_index(MAP_KIND_CUSTOM_MULTIPLAYER, 0, FALSE) == NONE, "folder is a map");
		CHECK(custom_edition_browser_map(mp, 2) == 1 && custom_edition_browser_map(mp, 3) == 3, "flat files");
		CHECK(custom_edition_browser_enter(mp, 1) && mp->count == 2, "open folder");
		CHECK(custom_edition_browser_enter(sp, 0) && sp->count == 1, "campaign folder");
		CHECK(map_kind_display_index(MAP_KIND_CUSTOM_SINGLEPLAYER, 0, TRUE) == 0x6000, "solo index");
		CHECK(map_kind_display_index(MAP_KIND_CUSTOM_MULTIPLAYER, 1, FALSE) == 0x4004, "MP index");
		custom_edition_browser_text(mp, 1, text, 64);
		CHECK(!wcscmp(text, L"Second") && !custom_edition_browser_enter(mp, 1), "map mistaken for folder");
		custom_edition_browser_open(mp, FALSE, NONE);
		CHECK(mp->chosen == 1 && custom_edition_browser_back(mp) && mp->chosen == 1, "lost selection");
		CHECK(!custom_edition_browser_back(mp) && sp->folder[0], "Back left the wrong view");
		custom_edition_browser_open(mp, FALSE, 4);
		CHECK(mp->count == 2 && mp->chosen == 1, "last used map in a folder");
		custom_edition_maps_globals.campaign_count = 0;
		custom_edition_browser_open(sp, TRUE, NONE);
		CHECK(!sp->folder[0] && !sp->count && !custom_edition_browser_enter(sp, 0), "stale campaign folder");
		return 0;
	}
	CASE("progress")
	{
		short frame;

		for (frame = 0; frame < 60; frame++)
		{
			CHECK(!mcc_progress_menu_flags(1, "mcc_maps\\first", frame), "first");
			CHECK(mcc_progress_menu_flags(1, "mcc_maps\\second", frame) == 4, "second");
			CHECK(!mcc_progress_menu_flags(1, "mcc_maps\\third", frame), "third");
		}
		CHECK(progress_reads == 3, "%d progress reads for three cards", progress_reads);
		CHECK(mcc_progress_menu_flags(1, "mcc_maps\\second", 1000) == 4 && progress_reads == 4, "refresh");
		CHECK(!mcc_progress_menu_flags(2, "mcc_maps\\second", 1001) && progress_reads == 5, "profile change");
		CHECK(!mcc_progress_menu_flags(NONE, "mcc_maps\\second", 1002) && progress_reads == 5, "no profile");
		return 0;
	}
	CASE("tabs")
	{
		for (kind = 0; kind < NUMBER_OF_MAP_KINDS; kind++)
		{
			CHECK(map_kind_tab(kind, FALSE, -1) == (kind + 4) % 6, "previous format changed category");
			CHECK(map_kind_tab(kind, FALSE, 3) == (kind + 2) % 6, "next format changed category");
			CHECK(map_kind_tab(kind, FALSE, 1) == MAP_KIND_CUSTOM_SINGLEPLAYER + kind % 2, "CE tab");
			CHECK(map_kind_tab(kind, TRUE, 1) == (kind | 1), "multiplayer tab");
			CHECK(map_kind_tab(kind, TRUE, -1) == (kind ^ 1), "left trigger");
			CHECK(map_kind_tab(kind, TRUE, 2) == (kind ^ 1), "right trigger");
		}
	}
	CASE("xbox")
	{
		visible_rows = 3;
		check_navigation(case_name, TRUE);
		check_navigation(case_name, FALSE);
		return 0;
	}
	for (visible_rows = 5; visible_rows <= 10; visible_rows += 5)
	{
		check_navigation(case_name, TRUE);
		check_navigation(case_name, FALSE);
		CASE("scroll")
		{
			first = 0;
			for (chosen = 0; chosen < 31; chosen++)
			{
				first = map_kind_scroll(first, chosen, 31);
				CHECK(first == MAX(0, chosen + 1 - visible_rows), "scrolling down at %d", chosen);
			}
			while (--chosen >= 0)
			{
				first = map_kind_scroll(first, chosen, 31);
				CHECK(first == MIN(chosen, 31 - visible_rows), "scrolling up at %d", chosen);
			}
		}
		CASE("folder")
		{
			CHECK(map_kind_scroll(7, 7, 30) == 7, "moved first folder on return");
			CHECK(map_kind_scroll(7, 6 + visible_rows, 30) == 7, "moved last folder on return");
			CHECK(map_kind_scroll(7, 2, 3) == 0, "catalog shrank");
			CHECK(map_kind_scroll(7, 0, 0) == 0, "empty catalog");
		}
	}
	return 0;
}
