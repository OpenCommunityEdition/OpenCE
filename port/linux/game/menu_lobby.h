/*
MENU_LOBBY.H

The PC pregame screen's roster and match panel.
*/

#ifndef MENU_LOBBY_H
#define MENU_LOBBY_H

#include "math/integer_math.h"

#define LOBBY_ROWS 8
#define BROWSER_ROWS 15
#define BROWSER_STAR_WIDTH 22

struct browser_row
{
	wchar_t name[64], map[64], ping[32];
	wchar_t const *mode;
	short players, maximum, bots;
	unsigned char map_format;
	boolean grey, marked, locked, dedicated, favourite;
};

struct browser_view
{
	struct browser_row rows[BROWSER_ROWS];
	short count, first, selected, hovered, focused, margin;
	short games_reporting_bots;
	short sorted, header_focus, nav_focus;
	boolean ascending;
	long players, bots;
	char const *map, *ce_map;
	wchar_t const *source, *mode, *status;
	wchar_t notice[128], reason[128];
};

short menu_browser_row_top(short index);
short menu_browser_edge(short column, short margin);
void menu_browser_draw(rectangle2d const *screen, struct browser_view const *view, short port);

struct network_game;
struct network_player;
struct network_preview;

/* the advertisement alone, until a roster arrives */
struct lobby_summary
{
	wchar_t const *server;
	char const *map;
	wchar_t const *mode;
	short maximum, machines;
};

struct lobby_pages
{
	short first[2], count[2];
	boolean teams, paired;
};

struct lobby_view
{
	struct network_game const *game;
	struct network_preview const *preview;
	struct lobby_summary const *summary;
	wchar_t const *profiles;
	boolean open;
	struct network_player **players;
	struct lobby_pages pages;
	short count, focused;
	short local_machine, host_machine, local_players;
	short seconds;
	boolean host, dedicated, split_screen, cooperative, mcc, voting, action_focused;
	short page_focus, port;
	unsigned long elapsed;
	wchar_t const *map_name;
	wchar_t const *publisher;
	wchar_t const *difficulty;
};

short menu_lobby_action_y(boolean mcc, boolean campaign);
void menu_lobby_draw(rectangle2d const *bounds, struct lobby_view const *view);

#endif
