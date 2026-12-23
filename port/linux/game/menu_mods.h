/*
MENU_MODS.H

The PC main menu's Installed Mods and Community Maps tabs.
*/

#ifndef MENU_MODS_H
#define MENU_MODS_H

#include "math/integer_math.h"

struct widget_instance;

#define MOD_ROWS 7

struct mod_picture
{
	long index;
	struct bitmap_data *bitmap;
	rectangle2d source;
};

void mods_picture_create(struct mod_picture *entry, unsigned char const *rgba,
	unsigned long width, unsigned long height);
void mods_picture_draw(struct mod_picture *entry, rectangle2d box, short style, rectangle2d const *join);
void mods_picture_dispose(struct mod_picture *entry);

struct mods_view
{
	short first, chosen, count;
	struct widget_instance *rows[MOD_ROWS];
	struct widget_instance *buttons[4];
	short focused_button;
};

boolean pc_menu_mods_active(struct widget_instance *screen);
boolean pc_menu_mods_buttons(struct widget_instance *screen);
void menu_mods_reset(void);
boolean menu_mods_community(void);
boolean menu_mods_details(void);
void menu_mods_conflict(long mod);
boolean menu_mods_header(point2d offset);
short menu_mods_rows(void);
short menu_mods_page(short x, short y, short count);
void menu_mods_hover(short x, short y);
boolean mods_button_focus(rectangle2d box, boolean focused);
boolean menu_mods_button(short button);
void menu_mods_stick(short x, short y);
void menu_mods_draw(struct widget_instance *list, point2d offset, short port, struct mods_view const *view);
void mods_wide_text(char const *text, wchar_t *wide, short length);
rectangle2d mods_box(short x0, short y0, short x1, short y1, point2d offset);
void mods_lines(rectangle2d box, wchar_t const *text, short lines, pixel32 color, boolean center);
void mods_panel_button(rectangle2d box, short port, short button, wchar_t const *label, boolean focus, boolean enabled);
rectangle2d mods_card_picture_bounds(rectangle2d card, short *style);
rectangle2d mods_row_picture_bounds(rectangle2d row, short width, short *style);
rectangle2d mods_preview_bounds(rectangle2d panel, short *style);
void mods_preview_text(rectangle2d panel, short style, wchar_t const *title, wchar_t const *author,
	wchar_t const *description, boolean warning);
void mods_panel_facts(rectangle2d panel, wchar_t const *const names[4], wchar_t const *const values[4]);
char const *mods_search_field(struct widget_instance *list, char const *query, short length);
void mods_search_key(char key);
void mods_search_end(boolean keep);

#endif
