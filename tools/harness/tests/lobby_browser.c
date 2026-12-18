#include <stddef.h>
#include "harness.h"
typedef unsigned short word;
#include "enums.inc"

static struct advertised_game advertised[MAXIMUM_ADVERTISED_GAMES];
static struct { short mode; } multiplayer;
static boolean peer;
static void *global_network_game_client_get(void) { return advertised; }
static struct advertised_game *network_game_client_get_available_games(void *client) { return client; }
static boolean network_game_client_advertised_game_is_valid(struct advertised_game *game) { return game->valid; }
static boolean game_from_peer(struct advertised_game *game) { return peer; }

/* Only the selected host's search is directed. The ordinary broadcast
and the directed reply update the same slots. */
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
static struct {
	boolean joining;
	unsigned long join_time, search_address, search_attempt;
	byte identifier[6];
	struct browser_map_hint selected_map, hints[2];
	short next_hint;
	short count, first, chosen, source;
	boolean shown;
} lobby_browser;
static int starts, polls, stops;
static unsigned long now = 100;
static unsigned long system_milliseconds(void) { return now; }
static unsigned long sources[MAXIMUM_ADVERTISED_GAMES];
static boolean p2p_joined_listed_host(void) { return peer; }
static int p2p_peer_address(byte const *id, unsigned long *address)
{
	*address = 0x01024064UL;
	return TRUE;
}
static boolean network_game_client_direct_start(unsigned long address)
{
	CHECK(address == 0x64400201UL, "tunnel address in socket order");
	starts++;
	return TRUE;
}
static void network_game_client_direct_stop(void) { stops++; }
static unsigned long network_game_client_advertised_game_address(long index) { return sources[index]; }
struct network_game_client;
static void network_game_client_direct_poll(struct network_game_client *client) { polls++; }
static wchar_t const *catalog_title;
static wchar_t const *mcc_server_map_title(char const *level) { return catalog_title; }
#define mcc_level_name(path) (!strncmp(path, "mcc_maps\\", 9))
#define custom_edition_level_name(path) (!strncmp(path, "custom_maps\\", 12))

/* The server browser's choice and order of the games found
(port/linux/src/p2p_lobby.c): synthetic listings, filtered and sorted as the
menus have them (menu_functions.c's lobby_browser_update). */
typedef unsigned long pixel32;
typedef struct { short x0, y0; } rectangle2d;
typedef struct { real x0, x1, y0, y1; } real_rectangle2d;

static real scale;
static int strokes;
static real_rectangle2d lines[BROWSER_ROWS + 1];
static real halo_screen_line_scale(void) { return scale; }
static void draw_screen_quad(real_rectangle2d const *line, pixel32 start, pixel32 end, boolean vertical)
{
	CHECK(strokes <= BROWSER_ROWS, "extra divider");
	lines[strokes++] = *line;
}

struct widget_instance
{
	char const *name;
	struct widget_instance *child, *next, *focused_child;
	boolean visible, disabled;
	struct { struct { short selected_index; } list; } parameters;
};

#define ui_play_audio_feedback_sound(sound) ((void)0)
#define BUTTON_A 0
static char const *saved_source;
#define config_write(key, value) (saved_source = (value))
static boolean ui_widget_port_dispatch_event(struct widget_instance *widget, short event, short port, boolean *deleted)
{
	CHECK(event == BUTTON_A && !strcmp(widget->name, "button_refresh") && port == 2, "activate Refresh");
	return TRUE;
}

#include "under_test.inc"

static struct p2p_listing games[16];
static int count;

/* a game: its name, map, engine, players of most, dedicated, locked */
static void add(const char *name, const char *map, int engine, int players, int most, int dedicated, int locked)
{
	struct p2p_listing *game = &games[count++];

	memset(game, 0, sizeof(*game));
	snprintf(game->name, sizeof(game->name), "%s", name);
	snprintf(game->map, sizeof(game->map), "%s", map);
	game->engine_type = (unsigned char)engine;
	game->player_count = (unsigned char)players;
	game->maximum_player_count = (unsigned char)most;
	game->dedicated = (unsigned char)dedicated;
	game->master = (unsigned char)dedicated;
	game->locked = (unsigned char)locked;
	game->open = 1;
	game->ping = -1;
	game->network_version = HALO_PORT_NETWORK_VERSION;
	snprintf(game->favourite_id, sizeof(game->favourite_id), "%016x", count);
}

/* the standard set: two dedicated servers, three player games */
static void standard(void)
{
	count = 0;
	add("Bravo dedicated", "bloodgulch", 1, 12, 16, 1, 0);
	add("alpha player", "chillout", 3, 2, 6, 0, 0);
	add("Charlie empty", "prisoner", 2, 0, 16, 0, 1);
	add("delta full", "sidewinder", 2, 8, 8, 0, 0);
	add("Echo dedicated empty", "custom_maps\\hugeass", 1, 0, 32, 1, 0);
}

static struct p2p_lobby_choices all_choices(void)
{
	struct p2p_lobby_choices choices;

	memset(&choices, 0, sizeof(choices));
	choices.source = P2P_LOBBY_SOURCE_ALL;
	choices.show_empty = choices.show_full = 1;
	choices.maps = P2P_LOBBY_MAPS_YES;
	return choices;
}

static int has(int shown, const char *name)
{
	int index;

	for (index = 0; index < shown; index++)
	{
		if (!strcmp(games[index].name, name))
			return 1;
	}
	return 0;
}

static int map_checks;

/* a Custom Edition map is missing; Hugeass can be downloaded */
static int map_state(const char *map, int format)
{
	(void)format;
	map_checks++;
	if (!strcmp(map, "custom_maps\\hugeass"))
		return P2P_LOBBY_MAP_DOWNLOADABLE;
	if (!strncmp(map, "custom_maps\\", 12))
		return P2P_LOBBY_MAP_MISSING;
	return P2P_LOBBY_MAP_INSTALLED;
}

static int order_is(const char *const *names, int shown)
{
	int index;

	for (index = 0; index < shown; index++)
	{
		if (strcmp(games[index].name, names[index]))
		{
			fprintf(stderr, "place %d: %s, not %s\n", index, games[index].name, names[index]);
			return 0;
		}
	}
	return 1;
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct p2p_lobby_choices choices = all_choices();
	int shown;

	standard();
	CASE("targeted_join") {
		struct advertised_game *host = &advertised[4];

		lobby_browser.joining = TRUE;
		lobby_browser.join_time = 100;
		lobby_browser.identifier[0] = 17;
		CHECK(!lobby_browser_joined_game() && !starts, "search before tunnel connected");
		peer = TRUE;
		CHECK(!lobby_browser_joined_game() && starts == 1 && polls == 1, "no directed search");
		host->valid = TRUE;
		host->xnaddr[2] = 17;
		host->update_time = 99;
		sources[4] = 0x64400201UL;
		CHECK(!lobby_browser_joined_game(), "stale game from a previous join");
		host->update_time = 101;
		sources[4]++;
		CHECK(!lobby_browser_joined_game(), "advertisement from another address");
		sources[4]--;
		host->xnaddr[2]++;
		CHECK(!lobby_browser_joined_game(), "another host's identifier");
		host->xnaddr[2]--;
		CHECK(lobby_browser_joined_game() == host && starts == 1, "lost reply or reopened socket");
		browser_stop_join();
		browser_stop_join();
		CHECK(!lobby_browser.joining && !lobby_browser.search_address && stops == 1, "search cleanup");
	} else CASE("mcc_listing_title") {
		struct p2p_listing *host = &games[0];

		strcpy(host->map, "Creek");
		strcpy(lobby_browser.selected_map.map, host->map);
		browser_remember_map("mcc_maps\\123\\2", 10);
		CHECK(!browser_map_format(host, 11), "assumed an unavailable title matched");
		catalog_title = L"Creekside";
		browser_remember_map("mcc_maps\\123\\2", 12);
		CHECK(!browser_map_format(host, 13), "title prefix matched after rotation");
		catalog_title = L"Cr\u00e9ek";
		browser_remember_map("mcc_maps\\123\\2", 14);
		CHECK(browser_map_format(host, 15) == P2P_MAP_MCC, "lost an ASCII-folded MCC title");
		strcpy(host->map, "12345678901234567890123456789012");
		strcpy(lobby_browser.selected_map.map, host->map);
		catalog_title = L"12345678901234567890123456789012 more";
		browser_remember_map("mcc_maps\\123\\2", 16);
		CHECK(browser_map_format(host, 17) == P2P_MAP_MCC, "lost a truncated MCC title");
	} else CASE("rotation_during_join") {
		struct p2p_listing *host = &games[0];

		strcpy(lobby_browser.selected_map.map, host->map);
		browser_remember_map("custom_maps\\second", 10);
		CHECK(!browser_map_format(host, 11), "cached the next map under the selected name");
		browser_remember_map("levels\\test\\bloodgulch", 12);
		CHECK(browser_map_format(host, 13) == P2P_MAP_XBOX, "missing matching scenario");
		browser_remember_map("custom_maps\\second", 14);
		CHECK(!browser_map_format(host, 15), "kept a stale hint after rotation");
	} else CASE("legacy_glyph") {
		struct p2p_listing *host = &games[0];

		strcpy(host->map, "test");
		strcpy(lobby_browser.selected_map.map, host->map);
		CHECK(!browser_map_format(host, 1), "inferred format from map name");
		browser_remember_map("mcc_maps\\123\\test", 10);
		CHECK(browser_map_format(host, 11) == P2P_MAP_MCC, "missing cached glyph");
		host->key_hash[15]++;
		CHECK(!browser_map_format(host, 12), "different host, same map name");
		host->key_hash[15]--;
		host->map[0]++;
		CHECK(!browser_map_format(host, 13), "map changed");
		host->map[0]--;
		CHECK(!browser_map_format(host, 14), "stale format after rotation");
		browser_remember_map("custom_maps\\test", 20);
		CHECK(browser_map_format(host, 21) == P2P_MAP_CE, "missing CE glyph");
		host->map_format = P2P_MAP_XBOX;
		CHECK(browser_map_format(host, 22) == P2P_MAP_XBOX, "reported format lost");
		host->map_format = P2P_MAP_UNKNOWN;
		CHECK(!browser_map_format(host, 23), "overridden hint returned");
		browser_remember_map("levels\\test\\test", 25);
		CHECK(browser_map_format(host, 26) == P2P_MAP_XBOX, "missing Xbox glyph");
		browser_remember_map("mcc_maps\\123\\test", 30);
		CHECK(!browser_map_format(host, 300030), "hint did not expire");
	} else CASE("player_ties") {
		games[1].player_count = games[0].player_count;
		strcpy(games[1].name, "!!!AAA");
		strcpy(games[2].name, "!!!Empty");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_PLAYERS, 0);
		CHECK(!strcmp(games[0].name, "Bravo dedicated") && !strcmp(games[1].name, "!!!AAA"),
			"punctuation cannot jump a population tie");
		CHECK(games[2].player_count == 8 && !games[3].player_count, "empty stays behind occupied");
		strcpy(games[0].name, "ZZZ");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_PLAYERS, 0);
		CHECK(!strcmp(games[0].name, "ZZZ"), "a rename cannot change the order");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_NAME, 0);
		CHECK(!strcmp(games[0].name, "!!!AAA"), "explicit name sort still works");
	} else CASE("pinned") {
		int order, reverse;

		choices.favourites = "0000000000000002 0000000000000005";
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == count, "lost listings");
		for (order = 0; order < NUMBER_OF_P2P_LOBBY_SORTS; order++)
		{
			for (reverse = 0; reverse <= 1; reverse++)
			{
				p2p_lobby_sort(games, shown, order, reverse);
				CHECK(games[0].favourite && games[1].favourite && !games[2].favourite,
					"both P2P and dedicated favourites must stay pinned");
				if (order == P2P_LOBBY_SORT_PLAYERS)
				{
					CHECK(games[reverse].player_count == 2 && games[1 - reverse].player_count == 0,
						"sort within favourites");
					CHECK(games[reverse ? 4 : 2].player_count == 12, "sort other games separately");
				}
			}
		}
		choices.show_empty = 0;
		shown = p2p_lobby_filter(games, shown, &choices, NULL);
		CHECK(shown == 3 && !has(shown, "Echo dedicated empty"), "empty favourite bypassed filter");
		choices.favourites = "";
		shown = p2p_lobby_filter(games, shown, &choices, NULL);
		p2p_lobby_sort(games, shown, P2P_LOBBY_SORT_PLAYERS, 0);
		CHECK(games[0].player_count == 12 && !games[0].favourite, "unpin restores population order");
	} else CASE("favourites") {
		char one[80], both[80], removed[80];

		strcpy(games[1].favourite_id, "0000000000000001abcdef0123456789");
		CHECK(p2p_listing_toggle_favourite(&games[1], "", one, sizeof(one)), "save a broker game");
		choices.favourites = one;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == count && games[1].favourite && !games[0].favourite, "match whole ids only");
		CHECK(!p2p_listing_toggle_favourite(&games[0], one, both, 48), "no truncated id");
		CHECK(p2p_listing_toggle_favourite(&games[0], one, both, sizeof(both)), "save a master game");
		strcpy(games[0].name, "Renamed");
		strcpy(games[2].name, "Renamed");
		choices.source = P2P_LOBBY_SOURCE_FAVOURITES;
		choices.favourites = both;
		CHECK(p2p_lobby_filter(games, count, &choices, NULL) == 2, "a copy of the name is not a favourite");
		CHECK(games[0].favourite && games[1].favourite, "both kinds survive filtering");
		CHECK(p2p_listing_toggle_favourite(&games[0], both, removed, sizeof(removed)) && !strcmp(removed, one),
			"remove last");
		CHECK(p2p_listing_toggle_favourite(&games[1], both, removed, sizeof(removed)) &&
			!strcmp(removed, games[0].favourite_id), "remove first");
		CHECK(p2p_listing_toggle_favourite(&games[0], removed, both, sizeof(both)) && !*both, "clear last");
		CHECK(!p2p_lobby_filter(games, 2, &choices, NULL), "empty favourites");
	} else CASE("totals") {
		struct browser_view view;
		int i;

		count = 0;
		for (i = 0; i < BROWSER_ROWS; i++)
			add("Mixed", "ratrace", 2, 2, 128, i % 2, 0);
		games[0].bot_count = 126;
		games[1].bot_count = 1;
		games[2].bot_count = -1;
		add("Bot only", "ratrace", 2, 0, 128, 1, 0);
		games[count - 1].bot_count = 128;
		browser_population(&view, games, count);
		CHECK(view.count == 16 && view.players == 30 && view.bots == 255, "all pages include legacy populations");
		CHECK(view.games_reporting_bots == 15, "one legacy listing marks the player total");
		browser_population(&view, &games[2], 1);
		CHECK(view.players == 2 && !view.games_reporting_bots && !view.bots, "legacy only, bot total unknown");
		browser_population(&view, &games[3], 1);
		CHECK(view.players == 2 && view.games_reporting_bots == 1 && !view.bots, "confirmed zero bots");
		choices.source = P2P_LOBBY_SOURCE_BOTS;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		browser_population(&view, games, shown);
		CHECK(view.count == 3 && view.players == 4 && view.bots == 255, "filtered mixed and bot-only games");
		browser_population(&view, games, 0);
		CHECK(!view.count && !view.players && !view.bots && !view.games_reporting_bots, "no stale totals");
	} else CASE("dividers") {
		static int const heights[] = { 480, 720, 768, 800, 1080, 1440 };
		rectangle2d screen = { 0, 0 };
		struct browser_view view = { 0 };
		int i, row;

		view.selected = 1;
		view.count = BROWSER_ROWS;
		for (i = 0; i < (int)(sizeof(heights) / sizeof(heights[0])); i++)
		{
			scale = heights[i] / 480.0f;
			strokes = 0;
			browser_dividers(&screen, &view);
			CHECK(strokes == BROWSER_ROWS + 1, "one line at each boundary");
			for (row = 0; row < strokes; row++)
			{
				real bottom = (int)(menu_browser_row_top(row) * scale + 0.5f);
				real top = bottom - heights[i] / 480;

				CHECK(lines[row].y0 == top / scale && lines[row].y1 == bottom / scale,
					"uneven divider at %d lines, row %d", heights[i], row);
			}
		}
		view.first = 15;
		view.count = 18;
		strokes = 0;
		browser_dividers(&screen, &view);
		CHECK(strokes == 5, "empty slots have dividers or the footer is missing");
	} else CASE("controller") {
		struct widget_instance refresh = { "button_refresh" }, row = { "server_item_1" };
		struct widget_instance list = { "join_game_items_list" }, screen = {0};
		boolean deleted = FALSE;

		screen.child = screen.focused_child = &list;
		list.child = &row;
		row.next = &refresh;
		list.visible = refresh.visible = TRUE;
		multiplayer.mode = _multiplayer_mode_server_browser;
		lobby_browser.count = BROWSER_ROWS + 1;
#define PRESS(key) browser_controller_button(&screen, _gamepad_analog_button_##key, 2, &deleted)
		CHECK(PRESS(right_trigger) && lobby_browser.chosen == BROWSER_ROWS && list.focused_child == &row,
			"first row of short final page");
		CHECK(PRESS(right_trigger) && lobby_browser.first == BROWSER_ROWS, "stop at last page");
		CHECK(PRESS(left_trigger) && !lobby_browser.first && !lobby_browser.chosen, "previous page");
		lobby_browser.shown = TRUE;
		CHECK(PRESS(white) && saved_source && !strcmp(saved_source, "coop") && !lobby_browser.shown,
			"left bumper wraps and asks for focus on the first match");
		CHECK(PRESS(black) && !strcmp(saved_source, "all"), "right bumper wraps");
		CHECK(PRESS(x) && !PRESS(y) && !PRESS(a), "existing row actions keep A and Y");
		list.visible = FALSE;
		CHECK(!PRESS(x) && !PRESS(black) && !PRESS(right_trigger), "no shortcuts under Filters");
		list.visible = TRUE;
		lobby_browser.joining = TRUE;
		CHECK(!PRESS(x) && !PRESS(black) && !PRESS(right_trigger), "no shortcuts while joining");
		lobby_browser.joining = FALSE;
		refresh.visible = FALSE;
		multiplayer.mode = _multiplayer_mode_lan;
		lobby_browser.source = P2P_LOBBY_SOURCE_FAVOURITES;
		CHECK(!PRESS(x) && PRESS(black) && lobby_browser.source == P2P_LOBBY_SOURCE_DEDICATED &&
			!strcmp(saved_source, "all"), "system link skips bot filters and leaves Internet settings alone");
#undef PRESS
	} else CASE("bounds") {
		int i, margin;

		CHECK(menu_browser_row_top(0) == 92 && menu_browser_row_top(BROWSER_ROWS) == 343, "between header and pager");
		for (i = 0; i < BROWSER_ROWS; i++)
		{
			int height = menu_browser_row_top(i + 1) - menu_browser_row_top(i);

			CHECK(height == 16 || height == 17, "row height within one pixel");
		}
		for (margin = -11; margin <= 22; margin++)
		{
			CHECK(menu_browser_edge(0, margin) == margin && menu_browser_edge(6, margin) == 640 - margin,
				"column buttons meet both panel edges");
			for (i = 0; i < 6; i++)
				CHECK(menu_browser_edge(i + 1, margin) - menu_browser_edge(i, margin) >= 47, "room for each column");
		}
	} else CASE("source") {
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 5, "ALL GAMES: every game");
		standard();
		choices.source = P2P_LOBBY_SOURCE_DEDICATED;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 2 && has(shown, "Bravo dedicated") && has(shown, "Echo dedicated empty"), "DEDICATED: the servers");
		CHECK(!strcmp(games[0].name, "Bravo dedicated"), "kept in their order");
		standard();
		choices.source = P2P_LOBBY_SOURCE_PLAYERS;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 3 && !has(shown, "Bravo dedicated"), "P2P GAMES: the player-hosted");
	} else CASE("population") {
		games[0].bot_count = 4;
		games[1].bot_count = -1;
		games[2].bot_count = 16;
		choices.source = P2P_LOBBY_SOURCE_BOTS;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 2 && has(shown, "Bravo dedicated") && has(shown, "Charlie empty"), "mixed and bot-only");
		choices.show_empty = 0;
		CHECK(p2p_lobby_filter(games, shown, &choices, NULL) == 1, "empty means no humans");
		standard();
		games[0].bot_count = 4;
		games[1].bot_count = -1;
		choices = all_choices();
		choices.source = P2P_LOBBY_SOURCE_HUMANS;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 3 && !has(shown, "alpha player") && !has(shown, "Bravo dedicated"), "known zero only");
		standard();
		add("Co-op", "a10", 0, 2, 4, 0, 0);
		choices.source = P2P_LOBBY_SOURCE_COOP;
		CHECK(p2p_lobby_filter(games, count, &choices, NULL) == 1 && has(1, "Co-op"), "campaign only");
	} else CASE("bots_ping") {
		games[0].bot_count = 4;
		games[0].ping = 90;
		games[1].bot_count = -1;
		games[2].bot_count = 16;
		games[2].ping = 12;
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_BOTS, 0);
		CHECK(games[0].bot_count == 16 && games[1].bot_count == 4 && games[4].bot_count == -1, "most bots");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_BOTS, 1);
		CHECK(games[0].bot_count == 0 && games[3].bot_count == 16 && games[4].bot_count == -1, "fewest bots");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_PING, 0);
		CHECK(games[0].ping == 12 && games[1].ping == 90 && games[2].ping == -1, "lowest ping");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_PING, 1);
		CHECK(games[0].ping == 90 && games[1].ping == 12 && games[2].ping == -1, "highest ping");
	} else CASE("empty_full") {
		choices.show_empty = 0;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 3 && !has(shown, "Charlie empty") && !has(shown, "Echo dedicated empty"), "no empty servers");
		standard();
		choices = all_choices();
		choices.show_full = 0;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 4 && !has(shown, "delta full"), "no full servers");
		CHECK(has(shown, "Bravo dedicated"), "12 of 16 is not full");
		standard();
		games[0].bot_count = 4;
		games[1].bot_count = 3;
		games[3].bot_count = -1;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 3 && !has(shown, "Bravo dedicated") && !has(shown, "delta full"),
			"reported bots take slots, an unreported count never frees one");
	} else CASE("game_type") {
		choices.engine_type = 2;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 2 && has(shown, "Charlie empty") && has(shown, "delta full"), "Slayer's alone");
	} else CASE("maps") {
		add("Foxtrot", "custom_maps\\lockout", 1, 3, 16, 0, 0);
		choices.maps = P2P_LOBBY_MAPS_NO;
		shown = p2p_lobby_filter(games, count, &choices, map_state);
		CHECK(shown == 4 && !has(shown, "Echo dedicated empty") && !has(shown, "Foxtrot"), "NO: installed maps only");
		standard();
		add("Foxtrot", "custom_maps\\lockout", 1, 3, 16, 0, 0);
		choices.maps = P2P_LOBBY_MAPS_DOWNLOADABLE;
		shown = p2p_lobby_filter(games, count, &choices, map_state);
		CHECK(shown == 5 && has(shown, "Echo dedicated empty") && !has(shown, "Foxtrot"), "IF DOWNLOADABLE");
		standard();
		add("Foxtrot", "custom_maps\\lockout", 1, 3, 16, 0, 0);
		map_checks = 0;
		choices.maps = P2P_LOBBY_MAPS_YES;
		shown = p2p_lobby_filter(games, count, &choices, map_state);
		CHECK(shown == 6 && !map_checks, "YES: every map without checking the local catalogue");
		choices.maps = P2P_LOBBY_MAPS_NO;
		choices.source = P2P_LOBBY_SOURCE_DEDICATED;
		shown = p2p_lobby_filter(games, count, &choices, map_state);
		CHECK(shown == 1 && map_checks == 2, "only check maps on the two dedicated servers");
	} else CASE("local_join") {
		struct p2p_local_game local = { 0 };
		struct advertised_game *host = &advertised[3];

		multiplayer.mode = _multiplayer_mode_lan;
		local.index = 3;
		host->valid = TRUE;
		games[1].local = &local;
		games[1].identifier[0] = host->xnaddr[2] = 17;
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_NAME, FALSE);
		CHECK(browser_local_game(&games[0]) == host, "the selected host follows its sorted row");
		peer = TRUE;
		CHECK(!browser_local_game(&games[0]), "a tunnel game cannot be joined from LAN");
		multiplayer.mode = _multiplayer_mode_direct_link;
		CHECK(browser_local_game(&games[0]) == host, "Direct Link joins the tunnel game");
		host->key_id[0]++;
		CHECK(!browser_local_game(&games[0]), "another game has taken its place");
		host->key_id[0]--;
		host->valid = FALSE;
		CHECK(!browser_local_game(&games[0]), "a stale game cannot be joined");
	} else CASE("local_maps") {
		struct p2p_local_game missing = { { 0 }, "custom_maps\\prisoner" };
		struct p2p_local_game installed = { { 0 }, "levels\\test\\prisoner\\prisoner" };

		count = 0;
		add("System link", "Prisoner", 2, 1, 8, 0, 0);
		games[0].local = &missing;
		add("Direct Link", "Prisoner", 2, 2, 16, 1, 0);
		games[1].local = &installed;
		choices.maps = P2P_LOBBY_MAPS_NO;
		shown = p2p_lobby_filter(games, count, &choices, map_state);
		CHECK(shown == 1 && has(shown, "Direct Link"), "the full path distinguishes maps with the same title");
	} else CASE("dedicated_first") {
		static const char *const expected[] = { "Bravo dedicated", "Echo dedicated empty", "delta full",
			"alpha player", "Charlie empty" };

		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_DEDICATED, 0);
		CHECK(order_is(expected, count), "dedicated servers first, then the most players, then by name");
	} else CASE("sort_each_way") {
		static const char *const names[] = { "alpha player", "Bravo dedicated", "Charlie empty", "delta full",
			"Echo dedicated empty" };
		static const char *const names_reversed[] = { "Echo dedicated empty", "delta full", "Charlie empty",
			"Bravo dedicated", "alpha player" };
		static const char *const maps[] = { "Bravo dedicated", "alpha player", "Echo dedicated empty",
			"Charlie empty", "delta full" };
		static const char *const players[] = { "Bravo dedicated", "delta full", "alpha player", "Charlie empty",
			"Echo dedicated empty" };
		static const char *const players_reversed[] = { "Charlie empty", "Echo dedicated empty", "alpha player",
			"delta full", "Bravo dedicated" };

		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_NAME, 0);
		CHECK(order_is(names, count), "by name, whatever the case");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_NAME, 1);
		CHECK(order_is(names_reversed, count), "by name, the other way");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_MAP, 0);
		CHECK(order_is(maps, count), "by map");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_PLAYERS, 0);
		CHECK(order_is(players, count), "the most players first (equal ones by id)");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_PLAYERS, 1);
		CHECK(order_is(players_reversed, count), "the fewest first");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_LOCKED, 0);
		CHECK(!strcmp(games[0].name, "Charlie empty"), "a password's first");
		p2p_lobby_sort(games, count, P2P_LOBBY_SORT_TYPE, 0);
		CHECK(games[0].engine_type == 1 && games[count - 1].engine_type == 3, "by type");
	} else CASE("other_version") {
		add("Golf newer", "bloodgulch", 1, 15, 16, 1, 0);
		games[count - 1].network_version = HALO_PORT_NETWORK_VERSION + 1;
		choices.favourites = "0000000000000006";
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		CHECK(shown == 6 && has(shown, "Golf newer"), "kept: shown greyed");
		p2p_lobby_sort(games, shown, P2P_LOBBY_SORT_DEDICATED, 0);
		CHECK(!strcmp(games[shown - 1].name, "Golf newer"), "last, though it has the most players");
		p2p_lobby_sort(games, shown, P2P_LOBBY_SORT_PLAYERS, 1);
		CHECK(!strcmp(games[shown - 1].name, "Golf newer"), "last the other way too");
		CHECK(!strcmp(games[0].name, "Charlie empty") || !strcmp(games[0].name, "Echo dedicated empty"),
			"the fewest first");
	} else CASE("older_in_range") {
		/* an older version this build plays with: listed as any other; one
		older than the oldest, last */
		add("Golf older", "bloodgulch", 1, 15, 16, 0, 0);
		games[count - 1].network_version = HALO_PORT_NETWORK_VERSION_OLDEST;
		add("Hotel too old", "bloodgulch", 1, 14, 16, 0, 0);
		games[count - 1].network_version = HALO_PORT_NETWORK_VERSION_OLDEST - 1;
		shown = p2p_lobby_filter(games, count, &choices, NULL);
		p2p_lobby_sort(games, shown, P2P_LOBBY_SORT_PLAYERS, 0);
		CHECK(!strcmp(games[0].name, "Golf older"), "the oldest version played with: first, with the most players");
		CHECK(!strcmp(games[shown - 1].name, "Hotel too old"), "older than the oldest: last");
		CHECK(HALO_PORT_NETWORK_VERSION_PLAYS(HALO_PORT_NETWORK_VERSION, 1) &&
			!HALO_PORT_NETWORK_VERSION_PLAYS(HALO_PORT_NETWORK_VERSION + 1, 0) &&
			HALO_PORT_NETWORK_VERSION_PLAYS(HALO_PORT_NETWORK_VERSION_OLDEST, 0) &&
			!HALO_PORT_NETWORK_VERSION_PLAYS(HALO_PORT_NETWORK_VERSION_OLDEST_MCC - 1, 1),
			"the range: this version always, a newer one never, an MCC map's from its own oldest");
	} else CASE("sort_text") {
		int reverse;
		char text[32];

		CHECK(p2p_lobby_sort_parse("players", &reverse) == P2P_LOBBY_SORT_PLAYERS && !reverse, "players");
		CHECK(p2p_lobby_sort_parse("bots", &reverse) == P2P_LOBBY_SORT_BOTS && !reverse, "bots");
		CHECK(p2p_lobby_sort_parse("-ping", &reverse) == P2P_LOBBY_SORT_PING && reverse, "ping reversed");
		CHECK(p2p_lobby_sort_parse("-map", &reverse) == P2P_LOBBY_SORT_MAP && reverse, "-map: reversed");
		CHECK(p2p_lobby_sort_parse("dedicated", &reverse) == P2P_LOBBY_SORT_DEDICATED && !reverse, "dedicated");
		CHECK(p2p_lobby_sort_parse("servers", &reverse) == P2P_LOBBY_SORT_PLAYERS && !reverse,
			"servers, the old default's name: players");
		CHECK(p2p_lobby_sort_parse("-servers", &reverse) == P2P_LOBBY_SORT_PLAYERS && !reverse,
			"-servers: players, not reversed");
		CHECK(p2p_lobby_sort_parse("nonsense", &reverse) == P2P_LOBBY_SORT_PLAYERS && !reverse, "unknown: players");
		CHECK(p2p_lobby_sort_parse("-", &reverse) == P2P_LOBBY_SORT_PLAYERS && !reverse, "a lone -: players");
		CHECK(p2p_lobby_sort_parse(NULL, &reverse) == P2P_LOBBY_SORT_PLAYERS && !reverse, "none: players");
		p2p_lobby_sort_text(P2P_LOBBY_SORT_TYPE, 1, text, sizeof(text));
		CHECK(!strcmp(text, "-type"), "written back");
		p2p_lobby_sort_text(99, 0, text, sizeof(text));
		CHECK(!strcmp(text, "players"), "an unknown order written as players");
		p2p_lobby_sort_text(P2P_LOBBY_SORT_DEDICATED, 0, text, sizeof(text));
		CHECK(!strcmp(text, "dedicated"), "dedicated's name");
	} else return 2;
	return 0;
}
