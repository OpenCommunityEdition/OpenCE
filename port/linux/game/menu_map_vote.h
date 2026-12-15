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
enum
{
	MENU_THUMBNAIL_PREVIEW,
	MENU_THUMBNAIL_ROW,
	MENU_THUMBNAIL_TILE,
	MENU_THUMBNAIL_BORDERED
};

boolean menu_original_thumbnails(void);
void menu_map_thumbnail(char const *map_name, rectangle2d const *bounds, short style, short join_top, short join_bottom);
pixel32 menu_panel_fade(pixel32 color, unsigned long elapsed, unsigned long duration);
short menu_panel_width(wchar_t const *text, boolean large, real scale);
short menu_panel_text(rectangle2d const *bounds, wchar_t const *text, boolean large, boolean centered,
	real scale, pixel32 color);
void menu_panel_server_text(rectangle2d const *bounds, wchar_t const *text, boolean large, real scale, pixel32 color);

enum
{
	MENU_PANEL_LEFT,
	MENU_PANEL_CENTER,
	MENU_PANEL_RIGHT
};

void menu_panel_label(rectangle2d const *bounds, wchar_t const *text, boolean large, short alignment,
	real scale, pixel32 color);
enum
{
	MENU_MAP_GLYPH_WIDTH = 17,
	MENU_MAP_GLYPH_GAP = 4
};

void menu_panel_map_glyph(rectangle2d bounds, int format, pixel32 color, boolean thumbnail);
void menu_panel_prompt(rectangle2d const *bounds, short button, short port, wchar_t const *before,
	wchar_t const *after, boolean highlighted);

short menu_map_vote_column(short count, short choice);
void menu_map_vote_bounds(short count, short choice, rectangle2d *bounds);
short menu_map_vote_move(short count, short row, short column, short dx, short dy);
void menu_map_vote_choice(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short choice, boolean focused);
void menu_map_vote_details(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short choice, boolean focused, short port, unsigned long elapsed);

#endif
