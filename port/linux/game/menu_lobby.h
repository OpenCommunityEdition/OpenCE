/*
MENU_LOBBY.H

The PC pregame screen's roster and match panel.
*/

#ifndef MENU_LOBBY_H
#define MENU_LOBBY_H

#include "math/integer_math.h"

#define LOBBY_ROWS 8

struct network_game;
struct network_player;
struct network_preview;

/* What the advertisement itself tells us before a roster arrives. */
struct lobby_summary
{
	wchar_t const *server;
	char const *map;
	wchar_t const *mode;
	short maximum, machines;
};

struct lobby_view
{
	struct network_game const *game;
	struct network_preview const *preview;
	struct lobby_summary const *summary;
	wchar_t const *profiles;
	boolean open;
	struct network_player **players;
	short count, first, focused;
	short local_machine, host_machine, local_players;
	short seconds;
	boolean host, dedicated, cooperative, mcc, voting, action_focused;
	boolean previous_focused, next_focused;
	wchar_t const *map_name;
	wchar_t const *publisher;
	wchar_t const *difficulty;
};

short menu_lobby_action_y(boolean mcc, boolean campaign);
void menu_lobby_draw(rectangle2d const *bounds, struct lobby_view const *view);

#endif
