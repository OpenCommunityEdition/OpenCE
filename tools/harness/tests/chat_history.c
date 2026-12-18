/*
CHAT_HISTORY.C (test)

network_chat.c's ring and drawing. A narrow fake font column fits one
character per row so the letters tell us exactly which rows were drawn.
*/

#include "harness.h"
#include <wchar.h>
#include "config.inc"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define PIN(n, lo, hi) MAX((lo), MIN((n), (hi)))
#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define SHORT_MAX 32767
#define csstrlen strlen
#define csmemset memset
#define csstrncpy strncpy
#define pc_menu_tag(tag) ((tag) == 1)
#define config_changes() 0
#define chat_in_lobby() TRUE
#define chat_shown() TRUE
#define chat_hidden() FALSE
#define console_is_active() FALSE
#define chat_filter_shown(...) ((void)0)
#define text_filter_suspend() ((void)0)
#define text_filter_resume() ((void)0)
#define draw_string_set_draw_mode(...) ((void)0)
#define rasterizer_text_set_scale(scale, x, y) ((void)(y))
#define chat_keyboard_draw(...) abort()
#define chat_edge_clear_of_letterbox(y, ...) (y)
#define chat_color(index, lobby, alpha, out) (*(out) = (alpha))
#define chat_text_color(lobby, alpha, out) (*(out) = (alpha))
#define chat_draw_row(font, bounds, name, color, text, ...) record((bounds)->y0, (text)[0])

typedef struct { short x0, y0, x1, y1; } rectangle2d;
typedef real real_argb_color;
#define MAXIMUM_NUMBER_OF_LOCAL_PLAYERS 4
enum { _ui_widget_type_column_list = 1, _ui_widget_type_spinner_list };
enum { _widget_dpad_updown_tabs_thru_children_bit, _widget_dpad_leftright_tabs_thru_children_bit,
	_widget_pass_unhandled_events_to_children_bit };
struct ui_widget_definition { long flags; struct { long count; } event_handlers; };
static struct ui_widget_definition *ui_widget_definition_get(long tag) { abort(); }
#define ui_mouse_child_index(widget) 0
#define widget_instance_can_receive_events(widget) TRUE
static struct widget_instance
{
	char const *name;
	short local_player_index;
	long definition_tag_index;
	struct widget_instance *focused_child, *parent;
	short type;
	boolean visible;
	struct { struct { void *list_items; short number_of_items; } list; } parameters;
} screen = { "lobby_screen", NONE, 1, NULL };
static struct
{
	boolean initialized, initialization_thread;
	struct widget_instance *active_widgets[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
} widget_globals = { TRUE, FALSE, { &screen } };
static struct
{
	short first, chosen, count;
	struct { short margin; } view;
} lobby_browser;
static short browser_focus = NONE;
#define named(menu, name, index) ((menu)->focused_child)
#define lobby_browser_focus_row(list, row) (browser_focus = (row))
static struct chat_line chat_lines[CHAT_MAXIMUM_LINES];
static struct { struct lobby_pages lobby_pages, preview_pages; } multiplayer;
static short chat_line_count, chat_newest_line, chat_scroll;
static unsigned long now;
static unsigned long system_milliseconds(void) { return now; }
static char page[5];
static boolean indicator;
static boolean hosting = TRUE;
#define global_network_game_server_get() (hosting ? &screen : NULL)

static void draw_quad(rectangle2d const *thumb, unsigned long color)
{
	CHECK(thumb->x0 >= 349 && thumb->x1 < 360, "indicator overlaps buttons or chat");
	CHECK(thumb->y0 >= 410 && thumb->y1 <= 476 && thumb->y1 > thumb->y0, "indicator outside footer");
	indicator = TRUE;
}

static short chat_string_width(rectangle2d const *measure, wchar_t const *text, short count)
{
	return (short)(10 * (count == NONE ? wcslen(text) : (size_t)count));
}

static void record(short y, wchar_t letter)
{
	CHECK(y >= 0 && y < 40 && !(y % 10), "row outside the footer at %d", y);
	CHECK(page[y/10] == '.', "overlap at %d", y);
	page[y/10] = (char)letter;
}

static rectangle2d messages = { 0, 0, 16, 20 };
static rectangle2d const *hud_messaging_port_bounds(void)
{
	return &messages;
}
#include "under_test.inc"

static void show(boolean lobby, boolean typing, char const *expected)
{
	rectangle2d window = { 0, 0, 16, 40 };

	strcpy(page, "....");
	chat_draw_lines(0, window, 40, NONE, typing, lobby, FALSE, 0, 16, 40, CHAT_LINES_SHOWN_SCREEN, 1.0f, 10);
	indicator = FALSE;
	chat_history_draw_scrollbar(349);
	CHECK(!strcmp(page, expected), "expected %s, drew %s", expected, page);
}

static void say(char const *text)
{
	chat_new_line(text)->color = _chat_color_notice;
}

int main(int argc, char **argv)
{
	char const *case_name = argv[1];

	CASE("touch-wrapped")
	{
		rectangle2d window = { 0, 0, 16, 40 };
		short rows = CHAT_LINES_SHOWN_ANDROID;
		rectangle2d column = window;

		say("ABC");
		strcpy(page, "....");
		chat_clear_of_hud_messages(&column, &rows, 10, FALSE);
		chat_draw_lines(0, window, 40, NONE, FALSE, FALSE, TRUE, 0, 16, column.y0, rows, 1.0f, 10);
		CHECK(!strcmp(page, "..AB"), "newest message lost: %s", page);
		strcpy(page, "....");
		chat_draw_lines(0, window, 40, NONE, TRUE, FALSE, TRUE, 0, 16, column.y0, rows, 1.0f, 10);
		CHECK(!strcmp(page, ".._A"), "typing hid the newest message: %s", page);
		return 0;
	}
	say("A"); say("B"); say("C"); say("D");
	now = 20000;
	CASE("follow")
	{
		show(FALSE, FALSE, "....");
		show(TRUE, FALSE, "ABCD");
		show(TRUE, TRUE, "BCD_");
		show(TRUE, FALSE, "ABCD");
		say("E");
		show(TRUE, FALSE, "BCDE");
		chat_history_scroll(1);
		show(TRUE, FALSE, "ABCD");
		say("FG");
		show(TRUE, FALSE, "ABCD");
		CHECK(indicator, "nothing indicates older lines");
		chat_history_scroll(-3);
		show(TRUE, FALSE, "DEFG");
		CHECK(!indicator, "still showing the indicator at the bottom");
		say("H");
		show(TRUE, FALSE, "EFGH");
	}
	else CASE("wrapped")
	{
		say("EFG"); say("HI");
		show(TRUE, FALSE, "FGHI");
		chat_history_scroll(1);
		show(TRUE, FALSE, "EFGH");
		show(TRUE, TRUE, "EFG_");
		say("J");
		show(TRUE, TRUE, "EFG_");
		show(TRUE, FALSE, "EFGH");
		chat_history_scroll(3);
		show(TRUE, FALSE, "BCDE");
	}
	else CASE("oldest")
	{
		for (int i = 4; i < CHAT_MAXIMUM_LINES; i++) say("X");
		chat_history_scroll(999);
		show(TRUE, FALSE, "ABCD");
		say("Y");
		show(TRUE, FALSE, "BCDX");
		chat_history_scroll(-999);
		show(TRUE, FALSE, "XXXY");
	}
	else CASE("wheel")
	{
		CHECK(!network_chat_lobby_scroll(20, 409, 1), "wheel over player list");
		CHECK(!network_chat_lobby_scroll(390, 425, 1), "wheel over Add Player");
		CHECK(network_chat_lobby_scroll(20, 410, 1), "lobby");
		hosting = FALSE;
		CHECK(network_chat_lobby_scroll(234, 445, 1), "client scrollbar");
		CHECK(!network_chat_lobby_scroll(242, 425, 1), "client Add Player");
		CHECK(!network_chat_lobby_scroll(376, 425, 1), "client Start Now");
		screen.name = "map_vote_screen";
		CHECK(network_chat_lobby_scroll(390, 425, 1), "wider ballot chat");
		CHECK(!network_chat_lobby_scroll(510, 425, 1), "wheel over Lobby");
		screen.name = "join4_screen";
		CHECK(!network_chat_lobby_scroll(20, 410, 1), "other screen");
		CHECK(chat_history.steps == 3, "expected one step each over host, client and ballot chat");
	}
	else CASE("browser")
	{
		struct widget_instance list = { "join_game_items_list", NONE, 1, NULL };

		screen.name = "server_browser_screen";
		screen.focused_child = &list;
		list.visible = TRUE;
		lobby_browser.view.margin = 20;
		lobby_browser.count = BROWSER_ROWS + 2;
		CHECK(!pc_menu_lobby_scroll(&screen, 19, 100, -1), "scrolled outside the list");
		CHECK(!pc_menu_lobby_scroll(&screen, 200, 371, -1), "scrolled through the footer");
		CHECK(pc_menu_lobby_scroll(&screen, 20, 65, -20), "scroll to the last page");
		CHECK(lobby_browser.first == BROWSER_ROWS && browser_focus == 1, "last row on a short page");
		CHECK(pc_menu_lobby_scroll(&screen, 619, 370, 20) && !browser_focus && !lobby_browser.first,
			"scroll back to the first game");
		screen.definition_tag_index = 2;
		CHECK(!pc_menu_lobby_scroll(&screen, 20, 65, -1), "scrolled through a map's own menu");
	}
	else CASE("roster")
	{
		multiplayer.lobby_pages.count[0] = 128;
		CHECK(!pc_menu_lobby_scroll(&screen, 125, 458, -1), "scrolled roster through chat");
		CHECK(!pc_menu_lobby_scroll(&screen, 411, 345, -1), "scrolled through Switch Team");
		CHECK(pc_menu_lobby_scroll(&screen, 20, 83, -2), "roster");
		CHECK(multiplayer.lobby_pages.first[0] == 2, "lost wheel steps");
		CHECK(pc_menu_lobby_scroll(&screen, 386, 395, -127), "roster bottom");
		CHECK(multiplayer.lobby_pages.first[0] == 120, "scrolled beyond player 128");
		screen.name = "map_vote_screen";
		CHECK(!pc_menu_lobby_scroll(&screen, 25, 140, 1), "scrolled through ballot");
		screen.name = "lobby_screen";
		CHECK(pc_menu_lobby_scroll(&screen, 25, 140, 127), "roster top");
		CHECK(!multiplayer.lobby_pages.first[0], "scrolled past top");
		multiplayer.lobby_pages.count[0] = LOBBY_ROWS;
		CHECK(!pc_menu_lobby_scroll(&screen, 25, 140, 1), "intercepted short list");
	}
	else CASE("nested")
	{
		struct widget_instance button = { "lobby_button_setup", NONE, 1, NULL };
		struct widget_instance bar = { "lobby_host_bar", NONE, 1, &button };
		struct widget_instance list = { "lobby_list", NONE, 1, &bar };
		struct widget_instance setup = { "server_settings_screen", 0, 1, NULL };

		screen.focused_child = &list;
		list.type = bar.type = _ui_widget_type_column_list;
		bar.parent = &list;
		button.parent = &bar;
		CHECK(!ui_mouse_widget_is_item(&bar), "click between buttons would activate one");
		CHECK(ui_mouse_widget_is_item(&button), "Setup no longer clickable");
		list.name = "preview_list";
		bar.name = "preview_button_bar";
		button.name = "preview_button_join";
		CHECK(!ui_mouse_widget_is_item(&bar), "empty preview footer could join the game");
		CHECK(ui_mouse_widget_is_item(&button), "Join Game no longer clickable");
		bar.name = "lobby_pages";
		button.name = "lobby_next";
		CHECK(!ui_mouse_widget_is_item(&bar), "page number could turn the page");
		CHECK(ui_mouse_widget_is_item(&button), "next page no longer clickable");
		bar.definition_tag_index = 2;
		CHECK(ui_mouse_widget_is_item(&bar), "changed a map's own widget");
		CHECK(network_chat_lobby_scroll(352, 479, 1), "nested focus lost chat");
		CHECK(!network_chat_lobby_scroll(353, 479, 1), "past right edge");
		CHECK(!network_chat_lobby_scroll(20, 480, 1), "past bottom");
		widget_globals.active_widgets[0] = &setup;
		widget_globals.active_widgets[1] = &screen;
		CHECK(!network_chat_lobby_scroll(20, 415, 1), "scrolled behind settings");
		widget_globals.active_widgets[0] = NULL;
		screen.local_player_index = 1;
		CHECK(!network_chat_lobby_scroll(20, 415, 1), "scrolled another player's menu");
		screen.local_player_index = 0;
		screen.definition_tag_index = 2;
		CHECK(!network_chat_lobby_scroll(20, 415, 1), "custom screen with the same name");
		screen.definition_tag_index = 1;
		chat_input.active = TRUE;
		CHECK(network_chat_lobby_scroll(420, 456, 1), "typing focus leaked wheel to Setup");
		CHECK(chat_history.steps == 2, "unexpected scroll");
	}
	else return 2;
	return 0;
}
