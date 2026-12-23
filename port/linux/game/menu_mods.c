/*
MENU_MODS.C

The Mods screen keeps the list and its pending edits for both tabs.
Closing the list reverts changes that the player has not saved.
*/

#include "cseries.h"
#include "menu_mods.h"
#include "menu_community_maps.h"
#include "menu_button_glyphs.h"
#include "menu_map_selection.h"
#include "menu_map_vote.h"
#include "input/input.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cutscene/cinematics.h"
#include "text/unicode.h"
#include "../src/port_mods.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MOD_BLUE 0xFF2896FFUL
#define MOD_LIGHT 0xFFBDDFFFUL
#define MOD_WARNING 0xFFFFD15AUL

static void mods_pictures_clear(void);

static wchar_t const *const categories[] = { L"ALL MAPS", L"MULTIPLAYER", L"CAMPAIGN" };

static struct
{
	boolean community;
	boolean details;
	long conflict, first_map, map_count;
} mods_menu = { FALSE, FALSE, NONE };

enum { MOD_MAP_ROWS = 9 };

void menu_mods_reset(void)
{
	mods_pictures_clear();
	mods_menu.details = FALSE;
	mods_menu.conflict = NONE;
	mods_menu.first_map = mods_menu.map_count = 0;
	mods_menu.community = FALSE;
	menu_community_reset();
}

boolean menu_mods_community(void)
{
	return mods_menu.community;
}

boolean menu_mods_details(void)
{
	return mods_menu.details;
}

short menu_mods_rows(void)
{
	return MIN(MOD_ROWS, menu_map_selection_rows());
}

void menu_mods_conflict(long mod)
{
	mods_menu.conflict = mod;
	mods_menu.details = TRUE;
}

boolean menu_mods_button(short button)
{
	if (mods_menu.details)
	{
		if (mods_menu.conflict != NONE && button == _gamepad_analog_button_x)
		{
			if (port_mods_status(mods_menu.conflict, NULL, 0) == _port_mod_incompatible)
				port_mods_turn(mods_menu.conflict, TRUE);
			button = _gamepad_analog_button_b;
		}
		if (button == _gamepad_analog_button_b || button == _gamepad_binary_button_back ||
			button == _gamepad_analog_button_y || button == _gamepad_analog_button_a)
		{
			mods_menu.conflict = NONE;
			mods_menu.details = FALSE;
		}
		else if (mods_menu.conflict == NONE)
		{
			if (button == _gamepad_binary_button_dpad_left && mods_menu.first_map)
				mods_menu.first_map -= MOD_MAP_ROWS;
			if (button == _gamepad_binary_button_dpad_right && mods_menu.first_map + MOD_MAP_ROWS < mods_menu.map_count)
				mods_menu.first_map += MOD_MAP_ROWS;
		}
		return TRUE;
	}
	if (mods_menu.community && menu_community_button(button))
		return TRUE;
	if (button == _gamepad_analog_button_white || button == _gamepad_analog_button_black)
	{
		mods_menu.community = !mods_menu.community;
		if (mods_menu.community)
			menu_community_open();
		return TRUE;
	}
	if (!mods_menu.community && button == _gamepad_analog_button_y)
	{
		mods_menu.first_map = 0;
		mods_menu.details = port_mods_count() > 0;
		return TRUE;
	}
	if (!mods_menu.community)
		return FALSE;

	if (button == _gamepad_analog_button_b || button == _gamepad_binary_button_back)
		mods_menu.community = FALSE;
	return TRUE;
}

void menu_mods_stick(short x, short y)
{
	if (y == SHORT_MIN || y == SHORT_MAX)
		menu_community_button(y == SHORT_MIN ? _gamepad_binary_button_dpad_down : _gamepad_binary_button_dpad_up);
	else if (x == SHORT_MIN || x == SHORT_MAX)
		menu_community_button(x == SHORT_MIN ? _gamepad_binary_button_dpad_left : _gamepad_binary_button_dpad_right);
}

static void mods_tabs(struct widget_instance *list, point2d offset, short port, boolean category)
{
	static wchar_t const *const tabs[] = { L"INSTALLED MODS", L"COMMUNITY MAPS" };
	static short const header[] = { 281, 313, 457, 607, 639 };
	static short const filters[] = { 0, 32, 132, 238, 341, 373 };
	static short const xbox_header[] = { 230, 262, 400, 548, 580 };
	static short const xbox_filters[] = { 56, 88, 158, 253, 324, 356 };
	short const *edges = category ? filters : header;
	short count = category ? NUMBEROF(categories) : NUMBEROF(tabs);
	short selected = category ? menu_community_category() : mods_menu.community;
	short top = category ? 75 : 38;
	real scale = 0.75f;
	short i;

	if (menu_xbox_selection())
	{
		/* (the categories sit below the Xbox action row) */
		edges = category ? xbox_filters : xbox_header;
		top = category ? 448 : 40;
		if (category)
			scale = 0.66f;
	}
	for (i = -1; i <= count; i++)
	{
		rectangle2d box;
		boolean right = i == count;
		short button;

		set_rectangle2d(&box, edges[i + 1], top, edges[i + 2], top + 28);
		offset_rectangle2d(&box, offset.x, offset.y);
		if (i < 0 || right)
		{
			short x = (box.x0 + box.x1) / 2;
			rectangle2d glyph;

			set_rectangle2d(&glyph, x - 12, box.y0 + 6, x + 12, box.y1 - 6);
			menu_button_glyph_tab(category, right, port, &glyph);
		}
		else
		{
			menu_panel_name(&box, category ? categories[i] : tabs[i], MENU_PANEL_CENTER,
				scale, 0xFF7EBCF0, TRUE, i == selected);
			if (i == selected)
				continue;
			/* (the other two categories are one step in either direction) */
			right = i == (selected + 1) % count;
		}
		if (category)
			button = right ? _gamepad_analog_button_right_trigger : _gamepad_analog_button_left_trigger;
		else
			button = right ? _gamepad_analog_button_black : _gamepad_analog_button_white;
		ui_widget_port_button_target(list, &box, button);
	}
}

static void mods_back(struct widget_instance *list, point2d offset, short port)
{
	rectangle2d box;

	set_rectangle2d(&box, 510, 415, 638, 439);
	if (menu_xbox_selection())
		offset_rectangle2d(&box, -54, 0);
	offset_rectangle2d(&box, offset.x, offset.y);
	ui_widget_port_button_target(list, &box, _gamepad_analog_button_b);
	if ((!menu_xbox_prompts() && !menu_controller_navigation(port)) ||
		!menu_controller_caption(box, _gamepad_analog_button_b, port, L"BACK", FALSE, 1.0f))
	{
		struct bitmap_data *bitmap = menu_panel_bitmap("pc\\bitmaps\\text_button_background", 0);
		rectangle2d source;

		set_rectangle2d(&source, 0, 0, 128, 24);
		if (bitmap)
			draw_bitmap_in_rect(bitmap, &box, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
		box.y1 -= 2;
		menu_panel_text(&box, L"BACK", FALSE, TRUE, 1.0f, 0xFFD4D4D4);
	}
}

/* One screenful of pictures, including failed reads. Only the menu thread
creates textures. The list releases them on close or a new mods scan. */
static struct mod_picture pictures[MOD_ROWS], fallback;

void mods_picture_dispose(struct mod_picture *entry)
{
	if (entry->bitmap)
		bitmap_delete(entry->bitmap);
	entry->bitmap = NULL;
	entry->index = NONE;
}

static unsigned long picture_scan;
static short next_picture;

static void mods_pictures_clear(void)
{
	short i;

	for (i = 0; i < NUMBEROF(pictures); i++)
		mods_picture_dispose(&pictures[i]);
	mods_picture_dispose(&fallback);
	picture_scan = port_mods_scans();
	next_picture = 0;
}

/* A package on a drafting grid for mods without artwork. */
static pixel32 mods_package_pixel(int x, int y)
{
	int u = abs(x - 256), v = abs(y - 128);
	int radius = u * u + v * v;
	int edge = 2 * v + u;
	int light = MAX(0, 46 - radius / 600);

	if ((u <= 36 && abs(edge - 70) <= 5) || (abs(u - 34) <= 2 && v <= 18) ||
		(y <= 128 && u < 35 && abs(2 * v - u) <= 5) || (y >= 128 && u <= 2 && v <= 35))
		return 0xFFE0F7FF;
	if (abs(radius - 3600) < 120 || (u < 24 && abs(radius - 5400) < 200))
		return 0xFF71CFFF;
	if (abs(radius - 5200) < 76 || abs(radius - 8400) < 88 ||
		(radius > 5800 && radius < 7400 && (u * 12 / MAX(1, v) == 0 || (u * 3 + v * 2) % 12 < 2)))
		return 0xFF236699;
	if (radius > 9000 && (!(u % 21) || !(v % 21)))
		return 0xFF10365A;
	return 0xFF011327 + (pixel32)light * 0x000103;
}

void mods_picture_create(struct mod_picture *entry, unsigned char const *rgba,
	unsigned long width, unsigned long height)
{
	enum { TEXTURE_WIDTH = 512, TEXTURE_HEIGHT = 256, ARGB = 11 };
	short x, y;
	pixel32 *pixels;

	entry->bitmap = bitmap_2d_new(TEXTURE_WIDTH, TEXTURE_HEIGHT, 0, ARGB);
	if (!entry->bitmap)
		return;
	pixels = (pixel32 *)(uintptr_t)entry->bitmap->base_address;
	if (pixels)
	{
		/* Keep the image's aspect ratio for the different crops. */
		short w = (short)MIN(TEXTURE_WIDTH, MAX(1, width * TEXTURE_HEIGHT / height));
		short h = (short)MIN(TEXTURE_HEIGHT, MAX(1, height * TEXTURE_WIDTH / width));

		set_rectangle2d(&entry->source, 0, 0, w, h);
		memset(pixels, 0, TEXTURE_WIDTH * TEXTURE_HEIGHT * sizeof(*pixels));
		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				pixel32 *pixel = pixels + y * TEXTURE_WIDTH + x;

				if (rgba)
				{
					unsigned char const *p = rgba + 4 * ((y * height / h) * width + x * width / w);

					*pixel = ((pixel32)p[3] << 24) | (p[0] << 16) | (p[1] << 8) | p[2];
				}
				else
					*pixel = mods_package_pixel(x, y);
			}
		}
		bitmap_rebuild(entry->bitmap);
	}
	if (!pixels || !entry->bitmap->hardware_format)
	{
		bitmap_delete(entry->bitmap);
		entry->bitmap = NULL;
	}
}

static void mods_picture(long mod, rectangle2d box, short style, rectangle2d const *join)
{
	struct mod_picture *entry = NULL;
	short i;

	if (picture_scan != port_mods_scans())
		mods_pictures_clear();
	for (i = 0; i < NUMBEROF(pictures); i++)
		if (pictures[i].index == mod)
			entry = &pictures[i];
	if (!entry)
	{
		unsigned long width, height;
		unsigned char *rgba = port_mods_preview(mod, &width, &height);

		entry = &pictures[next_picture];
		next_picture = (short)((next_picture + 1) % NUMBEROF(pictures));
		mods_picture_dispose(entry);
		entry->index = mod;
		if (rgba)
		{
			mods_picture_create(entry, rgba, width, height);
			free(rgba);
		}
	}
	if (!entry->bitmap)
	{
		if (!fallback.bitmap)
			mods_picture_create(&fallback, NULL, 512, 256);
		entry = &fallback;
	}
	mods_picture_draw(entry, box, style, join);
}

void mods_picture_draw(struct mod_picture *entry, rectangle2d box, short style, rectangle2d const *join)
{
	if (!entry->bitmap)
		return;
	if (style == MENU_THUMBNAIL_BORDERED)
	{
		/* (unlike a map's preview, a mod's picture can have any aspect ratio) */
		short width = box.x1 - box.x0, height = box.y1 - box.y0;
		short w = entry->source.x1, h = entry->source.y1;
		rectangle2d frame = box;

		inset_rectangle2d(&frame, -1, -1);
		draw_quad(&frame, MOD_BLUE);
		draw_quad(&box, 0xFF001733);
		if (width * h > height * w)
			inset_rectangle2d(&box, (width - MAX(1, height * w / h)) / 2, 0);
		else
			inset_rectangle2d(&box, 0, (height - MAX(1, width * h / w)) / 2);
		draw_bitmap_in_rect(entry->bitmap, &box, &entry->source, NULL, 0xFFFFFFFF, NULL, TRUE);
	}
	else
		menu_panel_picture(entry->bitmap, entry->source, &box, style, join ? join->y0 : 0, join ? join->y1 : 0);
}

/* Layout is in 640 by 480 menu coordinates, as are the pointer targets. */
rectangle2d mods_box(short x0, short y0, short x1, short y1, point2d offset)
{
	rectangle2d box;

	set_rectangle2d(&box, x0 + offset.x, y0 + offset.y, x1 + offset.x, y1 + offset.y);
	return box;
}

boolean menu_mods_header(point2d offset)
{
	struct bitmap_data *header = menu_panel_bitmap("pc\\main_menu\\mods\\header_mods", 0);
	short left = menu_xbox_selection() ? 25 : -31;
	rectangle2d box = mods_box(left, 9, left + 435, 68, offset);
	rectangle2d source;

	if (!header)
		return FALSE;
	set_rectangle2d(&source, 0, 0, 363, 59);
	ui_widget_port_draw_portrait(header, &box, &source);
	return TRUE;
}

static rectangle2d mods_row_bounds(short row, point2d offset)
{
	rectangle2d box;
	short top;

	if (menu_xbox_selection())
	{
		menu_map_selection_bounds(TRUE, FALSE, row, &box);
		offset_rectangle2d(&box, offset.x, offset.y);
		return box;
	}
	if (menu_mods_rows() == MOD_ROWS)
	{
		/* The last row ends flush with the preview in either list. */
		top = 113 + (row * (394 - 113 - 33) + 3) / 6;
		return mods_box(0, top, 376, top + 33, offset);
	}
	top = 108 + (row * (394 - 108 - 52) + 2) / 4;
	return mods_box(0, top, 373, top + 52, offset);
}

static rectangle2d mods_arrow(boolean right, point2d offset)
{
	rectangle2d bounds;

	if (!menu_xbox_selection())
		return mods_box(right ? 357 : 325, 448, right ? 389 : 357, 476, offset);
	menu_selection_arrow_bounds(right, &bounds);
	offset_rectangle2d(&bounds, offset.x, offset.y - 19);
	return bounds;
}

short menu_mods_page(short x, short y, short count)
{
	point2d origin = { 0 };
	short side;

	if (mods_menu.community || mods_menu.details || count <= menu_mods_rows())
		return 0;
	for (side = 0; side < 2; side++)
	{
		rectangle2d box = mods_arrow(side, origin);

		if (x >= box.x0 && x < box.x1 && y >= box.y0 && y < box.y1)
			return side ? 1 : -1;
	}
	return 0;
}

struct mod_label
{
	long mod;
	int status;
	boolean on;
	wchar_t name[130], author[136], version[36], maps[132], folder[66];
	wchar_t description[516], problem[384];
};

static void mods_label(struct mod_label *label, short place, short count)
{
	struct port_mod_info info;
	char text[384];

	memset(label, 0, sizeof(*label));
	label->mod = port_mods_at(count - place - 1);
	if (!port_mods_info(label->mod, &info))
		return;
	label->on = port_mods_on(label->mod);
	label->status = port_mods_status(label->mod, text, sizeof(text));
	mods_wide_text(text, label->problem, NUMBEROF(label->problem));
	mods_wide_text(info.name, label->name, NUMBEROF(label->name));
	mods_wide_text(info.folder, label->folder, NUMBEROF(label->folder));
	mods_wide_text(info.description, label->description, NUMBEROF(label->description));
	mods_wide_text(*info.version ? info.version : "-", label->version, NUMBEROF(label->version));
	if (*info.authors)
	{
		snprintf(text, sizeof(text), "by %s", info.authors);
		mods_wide_text(text, label->author, NUMBEROF(label->author));
	}
	if (info.map_count > 1)
		snprintf(text, sizeof(text), "%ld maps", info.map_count);
	else
		snprintf(text, sizeof(text), "%s", info.map_count ? info.maps[0] : "All maps");
	mods_wide_text(text, label->maps, NUMBEROF(label->maps));
}

void mods_lines(rectangle2d box, wchar_t const *text, short lines, pixel32 color, boolean center)
{
	while (lines > 0 && *text)
	{
		wchar_t line[128];
		boolean paragraph;

		text = selection_line(text, line, FALSE, box.x1 - box.x0, 0.94f, &paragraph);
		if (*text && lines == 1)
			ustrcat(line, L"...");
		menu_panel_text(&box, line, FALSE, center, 0.94f, color);
		offset_rectangle2d(&box, 0, 16);
		lines--;
	}
}

static void mods_state(struct mod_label const *label, rectangle2d box, short alignment)
{
	menu_panel_label(&box, label->on ? L"ON" : L"OFF", TRUE, alignment, 0.75f,
		label->on ? 0xFF90FF70 : MOD_LIGHT);
	if (label->status != _port_mod_fine)
	{
		struct bitmap_data *icon = menu_panel_bitmap("pc\\mods\\status",
			label->status == _port_mod_out_of_order ? 1 : 2);
		rectangle2d source;

		if (alignment == MENU_PANEL_LEFT)
			box.x0 += 36;
		else
			box.x0 -= 18;
		box.y0 = (box.y0 + box.y1) / 2 - 8;
		box.y1 = box.y0 + 16;
		box.x1 = box.x0 + 16;
		set_rectangle2d(&source, 0, 0, 24, 24);
		if (icon)
			draw_bitmap_in_rect(icon, &box, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
	}
}

static void mods_facts(struct mod_label const *label, rectangle2d panel, short chosen, short count)
{
	static wchar_t const *const names[] = { L"Priority", L"Version", L"Maps", L"Folder" };
	char text[32];
	wchar_t priority[32];
	wchar_t const *values[] = { priority, label->version, label->maps, label->folder };

	snprintf(text, sizeof(text), "%d of %d", chosen + 1, count);
	mods_wide_text(text, priority, NUMBEROF(priority));
	mods_panel_facts(panel, names, values);
}

void mods_panel_facts(rectangle2d panel, wchar_t const *const names[4], wchar_t const *const values[4])
{
	short i;

	for (i = 0; i < 4; i++)
	{
		rectangle2d box;
		short y = panel.y1 - 91 + i * 21;

		set_rectangle2d(&box, panel.x0 + 18, y, panel.x1 - 18, y + 19);
		menu_panel_text(&box, names[i], FALSE, FALSE, 0.88f, MOD_LIGHT);
		box.x0 += 58;
		menu_panel_label(&box, values[i], FALSE, MENU_PANEL_RIGHT, 0.88f, 0xFFFFFFFF);
		if (i < 3)
		{
			set_rectangle2d(&box, panel.x0 + 18, y + 20, panel.x1 - 18, y + 21);
			draw_quad(&box, 0x304DAAFF);
		}
	}
}

rectangle2d mods_preview_bounds(rectangle2d panel, short *style)
{
	short middle = (panel.x0 + panel.x1) / 2;
	rectangle2d box;

	if (menu_mods_rows() == MOD_ROWS && menu_original_thumbnails())
	{
		*style = MENU_THUMBNAIL_BORDERED;
		set_rectangle2d(&box, middle - 47, panel.y0 + 17, middle + 47, panel.y0 + 94);
	}
	else
	{
		*style = MENU_THUMBNAIL_PREVIEW;
		set_rectangle2d(&box, panel.x0 + 2, panel.y0 + 2, panel.x1 - 2, panel.y0 + 137);
	}
	return box;
}

void mods_preview_text(rectangle2d panel, short style, wchar_t const *title, wchar_t const *author,
	wchar_t const *description, boolean warning)
{
	short y = panel.y0 + (style == MENU_THUMBNAIL_BORDERED ? 102 : 117);
	rectangle2d box;

	set_rectangle2d(&box, panel.x0 + 10, y, panel.x1 - 10, y + 23);
	menu_panel_name(&box, title, MENU_PANEL_CENTER, 1.0f, MOD_BLUE, FALSE, FALSE);
	box.y0 = y + 24;
	box.y1 = y + 42;
	menu_panel_text(&box, author, FALSE, TRUE, 0.88f, 0xFFFFFFFF);
	inset_rectangle2d(&box, 8, 0);
	box.y0 = y + (*author ? 49 : 28);
	box.y1 = box.y0 + 16;
	mods_lines(box, description, (short)((panel.y1 - 92 - box.y0) / 16), warning ? MOD_WARNING : 0xFFE0F0FF, TRUE);
}

static void mods_preview(struct mod_label const *label, rectangle2d panel, rectangle2d const *join,
	struct mods_view const *view)
{
	short style;
	rectangle2d box = mods_preview_bounds(panel, &style);

	mods_picture(label->mod, box, style, join);
	mods_preview_text(panel, style, label->name, label->author,
		*label->problem ? label->problem : label->description, *label->problem != 0);
	mods_facts(label, panel, view->chosen, view->count);
}

static void mods_card(struct mod_label const *label, rectangle2d card, boolean selected, short place)
{
	wchar_t number[16], title[128];
	wchar_t const *rest;
	wchar_t version[172];
	char text[16];
	boolean paragraph;
	rectangle2d box;
	short x = card.x0, y = card.y0;

	set_rectangle2d(&box, x + 2, y + 16, card.x1 - 2, y + 102);
	mods_picture(label->mod, box, MENU_THUMBNAIL_TILE, NULL);
	snprintf(text, sizeof(text), "#%d", place + 1);
	mods_wide_text(text, number, NUMBEROF(number));
	set_rectangle2d(&box, x + 11, y + 7, card.x1 - 10, y + 27);
	menu_panel_text(&box, number, FALSE, FALSE, 0.95f, 0xFFFFFFFF);
	rest = selection_line(label->name, title, TRUE, 138, 0.98f, &paragraph);
	set_rectangle2d(&box, x + 10, y + 126, card.x1 - 9, y + 146);
	menu_panel_name(&box, title, MENU_PANEL_LEFT, 0.98f, MOD_BLUE, TRUE, selected);
	offset_rectangle2d(&box, 0, 19);
	menu_panel_name(&box, rest, MENU_PANEL_LEFT, 0.98f, MOD_BLUE, TRUE, selected);
	offset_rectangle2d(&box, 0, 23);
	menu_panel_text(&box, label->author, FALSE, FALSE, 0.88f, MOD_LIGHT);
	box.y0 = y + 195;
	box.y1 = box.y0 + 16;
	mods_lines(box, *label->problem ? label->problem : label->description, 4,
		*label->problem ? MOD_WARNING : selected ? MOD_LIGHT : 0xFF58B8FF, FALSE);
	version[0] = 0;
	if (ustrcmp(label->version, L"-"))
	{
		ustrcpy(version, L"v");
		ustrcat(version, label->version);
		ustrcat(version, L" \x00B7 ");
	}
	ustrcat(version, label->maps);
	box.y0 = y + 270;
	box.y1 = box.y0 + 18;
	menu_panel_text(&box, version, FALSE, FALSE, 0.9f, MOD_LIGHT);
	offset_rectangle2d(&box, 0, 19);
	mods_state(label, box, MENU_PANEL_LEFT);
}

static void mods_row(struct mod_label const *label, rectangle2d box, short place, boolean selected)
{
	boolean strip = menu_mods_rows() != MOD_ROWS;
	short middle = (box.y0 + box.y1) / 2;
	short x = box.x0;
	char text[16];
	wchar_t number[16];
	rectangle2d part;

	snprintf(text, sizeof(text), "%d", place + 1);
	mods_wide_text(text, number, NUMBEROF(number));
	set_rectangle2d(&part, x + 1, box.y0, x + (strip ? 33 : 42), box.y1);
	menu_panel_text(&part, number, FALSE, TRUE, 1.0f, MOD_LIGHT);
	set_rectangle2d(&part, x + 328, box.y0, x + 374, box.y1);
	mods_state(label, part, MENU_PANEL_CENTER);
	if (strip)
	{
		set_rectangle2d(&part, x + 33, box.y0 + 2, x + 116, box.y1 - 2);
		mods_picture(label->mod, part, MENU_THUMBNAIL_ROW, NULL);
		set_rectangle2d(&part, x + 119, middle - 20, x + 307, middle + 1);
		if (!*label->author)
			offset_rectangle2d(&part, 0, 10);
		menu_panel_name(&part, label->name, MENU_PANEL_LEFT, 0.8f, 0xFF58B8FF, FALSE, selected);
		offset_rectangle2d(&part, 0, 18);
		menu_panel_text(&part, *label->author ? label->author + 3 : L"", FALSE, FALSE, 0.86f, MOD_LIGHT);
	}
	else
	{
		set_rectangle2d(&part, x + 56, box.y0 + 2, x + 312, box.y1 - 2);
		menu_panel_name(&part, label->name, MENU_PANEL_CENTER, 0.93f, MOD_BLUE, FALSE, selected);
	}
}

static void mods_headings(point2d offset)
{
	rectangle2d box = mods_box(0, 77, 74, 99, offset);

	menu_panel_text(&box, L"PRIORITY", FALSE, TRUE, 0.9f, MOD_LIGHT);
	box = mods_box(100, 77, 294, 99, offset);
	menu_panel_text(&box, L"MOD NAME", FALSE, TRUE, 0.9f, MOD_LIGHT);
	box = mods_box(311, 77, 376, 99, offset);
	menu_panel_text(&box, L"STATE", FALSE, TRUE, 0.9f, MOD_LIGHT);
}

static void mods_list(struct mods_view const *view, point2d offset)
{
	short rows = menu_mods_rows();
	short i, selected = view->chosen - view->first;
	rectangle2d panel = mods_box(387, 86, 640, 394, offset);

	if (menu_xbox_selection())
	{
		point2d origin = { 0 };
		rectangle2d arrows[2];

		arrows[0] = mods_arrow(FALSE, origin);
		arrows[1] = mods_arrow(TRUE, origin);
		menu_selection_cards(selected, offset, view->count, view->count > rows ? arrows : NULL);
	}
	else
	{
		mods_headings(offset);
		menu_panel_draw(&panel);
	}
	for (i = 0; i < rows && view->first + i < view->count; i++)
	{
		short place = view->first + i;
		rectangle2d box = mods_row_bounds(i, offset);
		struct mod_label label;

		mods_label(&label, place, view->count);
		if (view->rows[i])
			ui_widget_port_editor_target(view->rows[i], &box);
		if (menu_xbox_selection())
			mods_card(&label, box, i == selected, place);
		else
		{
			if (i == selected || rows != MOD_ROWS)
				menu_panel_draw(&box);
			if (i == selected)
			{
				menu_panel_join(&panel, box);
				mods_preview(&label, panel, &box, view);
			}
			mods_row(&label, box, place, i == selected);
		}
	}
}

void mods_panel_button(rectangle2d box, wchar_t const *label, boolean focus, boolean enabled)
{
	struct bitmap_data *bitmap = menu_panel_bitmap("pc\\bitmaps\\text_button_background", focus && enabled);
	rectangle2d source;

	set_rectangle2d(&source, 0, 0, 128, 24);
	if (bitmap)
		draw_bitmap_in_rect(bitmap, &box, &source, NULL, enabled ? 0xFFFFFFFF : 0x66FFFFFF, NULL, TRUE);
	box.y1 -= 2;
	menu_panel_name(&box, label, MENU_PANEL_CENTER, 0.75f, enabled ? 0xFFE0F0FF : 0xFF477096,
		TRUE, focus && enabled);
}

static void mods_buttons(struct mods_view const *view, point2d offset)
{
	static short const left[] = { 0, 125, 399, 524 };
	static wchar_t const *const labels[] = { L"MOVE UP", L"MOVE DOWN", L"OK", L"CANCEL" };
	short i;

	for (i = 0; i < NUMBEROF(left); i++)
	{
		boolean enabled = i == 0 ? view->chosen > 0 : i == 1 ? view->chosen + 1 < view->count : TRUE;
		boolean focus = i == view->focused_button || (view->focused_button == NONE && i == 2);
		rectangle2d box = mods_box(left[i], 415, left[i] + 116, 440, offset);

		if (enabled && view->buttons[i])
			ui_widget_port_editor_target(view->buttons[i], &box);
		mods_panel_button(box, labels[i], focus, enabled);
	}
	if (view->count > menu_mods_rows())
	{
		for (i = 0; i < 2; i++)
		{
			struct bitmap_data *arrow = menu_panel_bitmap(i ? "pc\\bitmaps\\arrow_sm_right" : "pc\\bitmaps\\arrow_sm_left", 0);
			rectangle2d box = mods_arrow(i, offset);
			rectangle2d source;

			inset_rectangle2d(&box, 11, 8);
			set_rectangle2d(&source, 0, 0, 6, 11);
			if (arrow)
				draw_bitmap_in_rect(arrow, &box, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
		}
	}
}

static void mods_xbox_buttons(struct widget_instance *list, struct mods_view const *view,
	point2d offset, short port, wchar_t const *action)
{
	static short const edges[] = { 84, 187, 306, 436, 550 };
	static short const buttons[] = { _gamepad_analog_button_x, _gamepad_analog_button_y,
		_gamepad_analog_button_a, _gamepad_analog_button_b };
	wchar_t const *labels[] = { L"SAVE", L"DETAILS", action, L"CANCEL" };
	short i;

	for (i = 0; i < NUMBEROF(buttons); i++)
	{
		rectangle2d box = mods_box(edges[i], 412, edges[i + 1], 443, offset);

		if (i == 2 && !action)
			continue;
		ui_widget_port_button_target(list, &box, buttons[i]);
		inset_rectangle2d(&box, 3, 0);
		menu_xbox_prompt(box, buttons[i], port, labels[i], FALSE, 1.0f, MENU_PANEL_CENTER);
	}
	for (i = 0; i < 2; i++)
	{
		boolean enabled = i ? view->chosen + 1 < view->count : view->chosen > 0;
		short button = i ? _gamepad_analog_button_right_trigger : _gamepad_analog_button_left_trigger;
		short left = 60 + 125 * i;
		rectangle2d box = mods_box(left, 448, left + 115, 476, offset);

		if (enabled)
			ui_widget_port_button_target(list, &box, button);
		menu_xbox_prompt(box, button, port, i ? L"MOVE RIGHT" : L"MOVE LEFT", FALSE,
			enabled ? 1.0f : 0.42f, MENU_PANEL_LEFT);
	}
}

static void mods_footer(struct widget_instance *list, struct mods_view const *view, point2d offset, short port)
{
	short enabled = 0, i;
	boolean changed = port_mods_changed();
	long mod = port_mods_at(view->count - view->chosen - 1);
	int status = port_mods_status(mod, NULL, 0);
	wchar_t const *action = port_mods_on(mod) ? L"DISABLE" : L"ENABLE";
	rectangle2d box;
	char text[48];
	wchar_t count[48];

	if (mod == NONE || status == _port_mod_unplayable)
		action = NULL;
	else if (!port_mods_on(mod) && status == _port_mod_incompatible)
		action = L"CONFLICT";
	for (i = 0; i < view->count; i++)
		enabled += port_mods_on(i);
	snprintf(text, sizeof(text), "%d OF %d ENABLED", enabled, view->count);
	mods_wide_text(text, count, NUMBEROF(count));
	if (menu_xbox_selection() && view->count)
	{
		mods_xbox_buttons(list, view, offset, port, action);
		box = mods_box(410, 447, 580, 461, offset);
		menu_panel_label(&box, count, FALSE, MENU_PANEL_RIGHT, 0.94f, MOD_LIGHT);
		offset_rectangle2d(&box, 0, 15);
		if (changed)
			menu_panel_label(&box, L"UNSAVED", FALSE, MENU_PANEL_RIGHT, 0.94f, MOD_WARNING);
	}
	else
	{
		mods_buttons(view, offset);
		if (view->count)
		{
			box = mods_box(262, 415, 378, 440, offset);
			ui_widget_port_button_target(list, &box, _gamepad_analog_button_y);
			mods_panel_button(box, L"DETAILS", FALSE, TRUE);
		}
		box = mods_box(0, 450, 141, 474, offset);
		box.x0 += menu_panel_text(&box, count, FALSE, FALSE, 0.94f, MOD_LIGHT) + 11;
		box.x1 = offset.x + 260;
		if (changed)
			menu_panel_text(&box, L"UNSAVED", FALSE, FALSE, 0.94f, MOD_WARNING);
		if (action && view->focused_button == NONE)
		{
			box = mods_box(540, 448, 640, 476, offset);
			ui_widget_port_button_target(list, &box, _gamepad_analog_button_a);
			menu_panel_prompt(&box, _gamepad_analog_button_a, port, L"", action, TRUE);
		}
	}
}

static void mods_details_draw(struct widget_instance *list, struct mods_view const *view,
	point2d offset, short port)
{
	struct port_mod_info info;
	struct mod_label label;
	rectangle2d panel = mods_box(170, 86, 470, 394, offset);
	rectangle2d box;
	long i;

	mods_label(&label, view->chosen, view->count);
	mods_menu.map_count = port_mods_info(label.mod, &info) ? info.map_count : 0;
	if (mods_menu.conflict != NONE)
	{
		box = mods_box(147, 128, 493, 350, offset);
		menu_panel_draw(&box);
		box = mods_box(161, 144, 479, 177, offset);
		menu_panel_name(&box, L"MOD CONFLICT", MENU_PANEL_CENTER, 1.0f, MOD_BLUE, FALSE, FALSE);
		offset_rectangle2d(&box, 0, 36);
		menu_panel_name(&box, label.name, MENU_PANEL_CENTER, 0.9f, 0xFFFFFFFF, FALSE, FALSE);
		box = mods_box(162, 225, 478, 241, offset);
		mods_lines(box, label.problem, 4, MOD_WARNING, TRUE);
		box = mods_box(161, 301, 339, 328, offset);
		ui_widget_port_button_target(list, &box, _gamepad_analog_button_x);
		menu_xbox_prompt(box, _gamepad_analog_button_x, port, L"ENABLE ANYWAY", FALSE, 1.0f, MENU_PANEL_CENTER);
		box = mods_box(356, 301, 472, 328, offset);
		ui_widget_port_button_target(list, &box, _gamepad_analog_button_b);
		mods_panel_button(box, L"BACK", TRUE, TRUE);
		return;
	}
	if (mods_menu.map_count > 1)
	{
		panel = mods_box(14, 86, 314, 394, offset);
		box = mods_box(326, 86, 626, 394, offset);
		menu_panel_draw(&box);
		box = mods_box(334, 97, 618, 125, offset);
		menu_panel_name(&box, L"MAPS", MENU_PANEL_CENTER, 0.95f, MOD_BLUE, FALSE, FALSE);
		for (i = 0; i < MOD_MAP_ROWS && mods_menu.first_map + i < mods_menu.map_count; i++)
		{
			wchar_t name[128];

			offset_rectangle2d(&box, 0, 24);
			mods_wide_text(info.maps[mods_menu.first_map + i], name, NUMBEROF(name));
			menu_panel_text(&box, name, FALSE, TRUE, 0.98f, 0xFFFFFFFF);
		}
		if (mods_menu.map_count > MOD_MAP_ROWS)
			for (i = 0; i < 2; i++)
			{
				boolean enabled = i ? mods_menu.first_map + MOD_MAP_ROWS < mods_menu.map_count : mods_menu.first_map > 0;

				box = mods_box(347 + i * 142, 354, 463 + i * 142, 379, offset);
				if (enabled)
					ui_widget_port_button_target(list, &box, i ? _gamepad_binary_button_dpad_right : _gamepad_binary_button_dpad_left);
				mods_panel_button(box, i ? L"NEXT" : L"PREVIOUS", FALSE, enabled);
			}
	}
	menu_panel_draw(&panel);
	mods_preview(&label, panel, NULL, view);
	mods_back(list, offset, port);
}

void menu_mods_draw(struct widget_instance *list, point2d offset, short port, struct mods_view const *view)
{
	short extra = (short)halo_screen_ui_offset_current();
	rectangle2d box = mods_box(-extra, 71, 640 + extra, 409, offset);

	draw_gradient_quad(&box, 0x9A021E3D, 0xBA000818, TRUE);
	if (mods_menu.details && view->count)
	{
		mods_details_draw(list, view, offset, port);
		return;
	}
	if (!mods_menu.community || !menu_community_dialog())
		mods_tabs(list, offset, port, FALSE);
	if (mods_menu.community)
	{
		if (!menu_community_dialog())
			mods_tabs(list, offset, port, TRUE);
		menu_community_draw(list, offset, port);
		return;
	}
	if (view->count)
		mods_list(view, offset);
	else
	{
		box = mods_box(40, 201, 600, 232, offset);
		menu_panel_name(&box, L"No mods installed", MENU_PANEL_CENTER, 1.0f, MOD_BLUE, FALSE, FALSE);
		offset_rectangle2d(&box, 0, 31);
		menu_panel_text(&box, L"Put each mod in its own folder inside mods.", FALSE, TRUE, 1.0f, MOD_LIGHT);
		if (menu_xbox_selection())
		{
			mods_back(list, offset, port);
			return;
		}
	}
	mods_footer(list, view, offset, port);
}
