/*
LOBBY_PREVIEW_MENU.C

The pre-join screen can receive an older page, or only the advertisement.
Neither may act on the roster of a game the client has already joined.
*/

#include "harness.h"

#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(value,low,high) ((value) < (low) ? (low) : (value) > (high) ? (high) : (value))
struct advertised_game { short player_count, maximum_player_count; boolean open; };
struct network_preview { struct { short player_count; } game; short first; };
struct widget_instance
{
	char const *name;
	struct widget_instance *parent, *child, *next, *focused_child;
	boolean visible, disabled;
	struct { struct { short selected_index; } list; } parameters;
};

static struct { struct network_preview const *preview; short preview_first; } multiplayer;
static struct network_preview page;
static struct advertised_game game = { 17, 32, TRUE };
static short players = 1, requested, lobby_player_count;
static boolean gone, ready;
static struct advertised_game *preview_game(void) { return gone ? NULL : &game; }
static short lobby_local_player_count(void) { return players; }
static void preview_direct_update(void) {}
static void lobby_join_help(struct widget_instance *list) {}
static void network_preview_reset(void) { ready = FALSE; }
static struct network_preview *network_preview_update(struct advertised_game *found, short first)
{
	requested = first;
	return found && ready ? &page : NULL;
}
#define pc_menu_tag(tag) TRUE
#define lobby_scroll(rows) CHECK(FALSE, "moved the joined lobby")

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

	CHECK(argc == 2, "case");
	screen.child = &list;
	list.child = list.focused_child = &bar;
	bar.next = &pages;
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
		CHECK(requested == 8 && !page.first, "lost request while old page visible");
		lobby_page(&next);
		lobby_page(&next);
		preview_update(&screen);
		CHECK(requested == 16, "partial last page");
		page.game.player_count = 128;
		for (i = 0; i < 20; i++)
			lobby_page(&next);
		CHECK(multiplayer.preview_first == 120, "last full page");
		preview_reset();
		CHECK(!multiplayer.preview && !multiplayer.preview_first, "stale page after leaving");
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
	else CHECK(FALSE, "unknown case");
	return 0;
}
