/*
MENU_MAP_VOTE.H

The dedicated server ballot and the panels shared with the lobby.
*/

#ifndef MENU_MAP_VOTE_H
#define MENU_MAP_VOTE_H

#include "math/integer_math.h"

struct network_map_vote_status;
struct bitmap_data;

struct bitmap_data *menu_panel_bitmap(char const *name, short frame);
void menu_panel_footer(short left, short top);
void menu_panel_draw(rectangle2d const *bounds);
short menu_map_display_index(char const *map_name);
void menu_map_thumbnail(char const *map_name, rectangle2d const *bounds);
short menu_panel_width(wchar_t const *text, boolean large, real scale);
short menu_panel_text(rectangle2d const *bounds, wchar_t const *text, boolean large, boolean centered,
	real scale, pixel32 color);
void menu_panel_server_text(rectangle2d const *bounds, wchar_t const *text, boolean large, real scale, pixel32 color);
void menu_panel_prompt(rectangle2d const *bounds, short button, short port, wchar_t const *before,
	wchar_t const *after, boolean highlighted);

short menu_map_vote_column(short count, short choice);
void menu_map_vote_bounds(short count, short choice, rectangle2d *bounds);
short menu_map_vote_move(short count, short row, short column, short dx, short dy);
void menu_map_vote_choice(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short choice, boolean focused);
void menu_map_vote_details(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short focused, short port);

#endif
