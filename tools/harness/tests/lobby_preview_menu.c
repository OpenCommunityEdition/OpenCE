/*
LOBBY_PREVIEW_MENU.C

The pre-join screen can receive an older page, or only the advertisement.
Neither may act on the roster of a game the client has already joined.
*/

#include "harness.h"

#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(value,low,high) ((value) < (low) ? (low) : (value) > (high) ? (high) : (value))
struct advertised_game { short player_count, maximum_player_count; boolean open; };
#include "pages.h"
#define csmemset memset
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define ui_play_audio_feedback_sound(x) ((void)0)
struct network_preview
{
	struct
	{
		short player_count;
		struct { short game_engine_index; struct { boolean teams; } universal_variant; } variant;
	} game;
	short red;
};
struct widget_instance
{
	char const *name;
	struct widget_instance *parent, *child, *next, *focused_child;
	boolean visible, disabled;
	short horizontal_offset;
	struct { struct { short selected_index; } list; } parameters;
};

enum { _multiplayer_mode_server_browser = 1 };
static struct widget_instance *starred;
static void browser_favourite(struct widget_instance *item) { starred = item; }
static struct { short mode; struct network_preview const *preview; struct lobby_pages preview_pages, lobby_pages; } multiplayer;
static struct { struct { short margin; } view; short chosen, first, count; } lobby_browser;
static struct network_preview page;
static struct advertised_game game = { 17, 32, TRUE };
static short players = 1, requested, blue;
static boolean gone, ready;
static struct advertised_game *preview_game(void) { return gone ? NULL : &game; }
static short lobby_local_player_count(void) { return players; }
static void preview_direct_update(void) {}
static void lobby_join_help(struct widget_instance *list) {}
static void network_preview_reset(void) { ready = FALSE; }
static struct network_preview *network_preview_update(struct advertised_game *found, short first, short blue_first)
{
	requested = first;
	blue = blue_first;
	return found && ready ? &page : NULL;
}
#define pc_menu_tag(tag) TRUE

#include "preview.inc"

int main(int argc, char **argv)
{
	struct widget_instance screen = { "preview_screen" };
	struct widget_instance list = { "preview_list", &screen };
	struct widget_instance bar = { "preview_button_bar", &list };
	struct widget_instance pages = { "lobby_pages", &list };
	struct widget_instance status = { "preview_status", &list };
	struct widget_instance join = { "preview_button_join", &bar };
	struct widget_instance add = { "preview_button_add", &bar };
	struct widget_instance back = { "preview_button_back", &bar };
	struct widget_instance next = { "lobby_next", &pages };
	struct widget_instance prev = { "lobby_previous", &pages };

	CHECK(argc == 2, "case");
	screen.child = &list;
	list.child = list.focused_child = &bar;
	bar.next = &pages;
	pages.child = &prev;
	prev.next = &next;
	pages.next = &status;
	bar.child = bar.focused_child = &join;
	bar.visible = TRUE;
	join.next = &add;
	add.next = &back;
	preview_reset();
	page.game.player_count = game.player_count;
	preview_update(&screen);
	CHECK(!multiplayer.preview && !pages.visible && !status.visible && !join.disabled, "advertisement only");
	ready = TRUE;
	preview_update(&screen);
	CHECK(multiplayer.preview && pages.visible, "roster arrived");

	if (!strcmp(argv[1], "pages"))
	{
		int i;

		CHECK(!pc_menu_lobby_scroll(&screen, 387, 150, -1), "wheel outside roster");
		CHECK(pc_menu_lobby_scroll(&screen, 21, 150, -1), "wheel missed roster");
		preview_update(&screen);
		CHECK(requested == 8, "lost request while old page visible");
		lobby_page(&next);
		lobby_page(&next);
		preview_update(&screen);
		CHECK(requested == 16, "partial last page");
		page.game.player_count = 128;
		preview_update(&screen);
		for (i = 0; i < 20; i++)
			lobby_page(&next);
		CHECK(multiplayer.preview_pages.first[0] == 120, "last full page");
		preview_reset();
		CHECK(!multiplayer.preview && !multiplayer.preview_pages.first[0], "stale page after leaving");
	}
	else if (!strcmp(argv[1], "teams"))
	{
		struct widget_instance rows[16];
		short i;

		page.game.variant.game_engine_index = page.game.variant.universal_variant.teams = 1;
		page.game.player_count = 26;
		page.red = 9;
		preview_update(&screen);
		pc_menu_lobby_scroll(&screen, 204, 150, -1);
		preview_update(&screen);
		CHECK(requested == 0 && blue == 8, "Blue wheel moved Red");
		lobby_page(&next);
		preview_update(&screen);
		CHECK(requested == 8 && blue == 8, "Red pager moved Blue");
		multiplayer.lobby_pages = multiplayer.preview_pages;
		list.child = rows;
		for (i = 0; i < 16; i++)
		{
			rows[i].parent = &list;
			rows[i].next = i == 15 ? NULL : &rows[i + 1];
		}
		lobby_column(&rows[14]);
		CHECK(list.focused_child == rows, "past last Red player");
		lobby_column(rows);
		CHECK(list.focused_child == rows + 8, "did not cross back to Blue");
	}
	else if (!strcmp(argv[1], "expired"))
	{
		list.focused_child = &pages;
		lobby_page(&next);
		ready = FALSE;
		preview_update(&screen);
		CHECK(!pages.visible && list.focused_child == &bar && !join.disabled, "stale page blocked join");
		gone = TRUE;
		preview_update(&screen);
		CHECK(status.visible && join.disabled && add.disabled && bar.focused_child == &back, "game gone");
	}
	else if (!strcmp(argv[1], "party"))
	{
		players = 2;
		game.maximum_player_count = game.player_count + 2;
		preview_update(&screen);
		CHECK(!join.disabled && add.disabled, "exact fit");
		players++;
		preview_update(&screen);
		CHECK(join.disabled && add.disabled && bar.focused_child == &back, "not enough slots");
		game.maximum_player_count = 128;
		players = MAXIMUM_LOCAL_PLAYERS;
		preview_update(&screen);
		CHECK(!join.disabled && add.disabled, "four profiles");
	}
	else if (!strcmp(argv[1], "browser"))
	{
		struct widget_instance first = { "server_item_1", &list };
		struct widget_instance last = { "server_item_15", &list };

		screen.name = "server_browser_screen";
		list.name = "join_game_items_list";
		multiplayer.mode = _multiplayer_mode_server_browser;
		list.child = &first;
		first.next = &last;
		list.visible = TRUE;
		lobby_browser.view.margin = -11;
		lobby_browser.count = BROWSER_ROWS + 1;
		lobby_browser.chosen = BROWSER_ROWS - 1;
		CHECK(pc_menu_browser_star_click(&first, -11) && starred == &first, "left of star");
		CHECK(pc_menu_browser_star_click(&last, 10) && starred == &last, "right of star");
		CHECK(!pc_menu_browser_star_click(&first, 11) && !pc_menu_browser_star_click(&first, -12) &&
			starred == &last, "outside star");
		multiplayer.mode = 0;
		screen.name = "join_game_screen";
		CHECK(pc_menu_browser_star_click(&first, 0) && starred == &first, "system link favourite");
		CHECK(pc_menu_lobby_scroll(&screen, 30, 150, 1) && lobby_browser.chosen == BROWSER_ROWS - 2,
			"system link wheel");
		screen.name = "server_browser_screen";
		lobby_browser.chosen = BROWSER_ROWS - 1;
		CHECK(!pc_menu_lobby_scroll(&screen, -12, 150, -1), "off the left edge");
		CHECK(!pc_menu_lobby_scroll(&screen, 590, 400, -1), "over the summary");
		CHECK(pc_menu_lobby_scroll(&screen, -10, 150, -1), "wide row");
		CHECK(lobby_browser.first == BROWSER_ROWS && list.focused_child == &first, "onto the second page");
		CHECK(pc_menu_lobby_scroll(&screen, 640, 150, -4) && lobby_browser.chosen == BROWSER_ROWS, "last game");
		CHECK(pc_menu_lobby_scroll(&screen, 640, 150, 1) && !lobby_browser.first && list.focused_child == &last,
			"back to the first page");
		list.visible = FALSE;
		CHECK(!pc_menu_lobby_scroll(&screen, 25, 150, 1), "behind Filters");
	}
	else CHECK(FALSE, "unknown case");
	return 0;
}
