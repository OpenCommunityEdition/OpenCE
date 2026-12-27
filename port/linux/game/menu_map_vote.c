/*
MENU_MAP_VOTE.C

The dedicated server ballot. The list owns focus and click targets
(menu_functions.c), the server owns the order, counts and result.
*/

#include "cseries.h"
#include "menu_map_vote.h"
#include "menu_mods.h"
#include "../src/custom_edition_folders.h"
#include "../src/map_repository.h"
#include "../src/port_config.h"
#include "cutscene/cinematics.h"
#include "menu_button_glyphs.h"
#include "network_map_vote.h"
#include "network_lobby.h"
#include "../src/p2p.h"
#include "custom_edition_maps.h"
#include "mcc_menu_preview.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/unicode.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

unsigned long system_milliseconds(void);
void menus_map_display_name(char const *map_name, wchar_t *text, short size);

#define MENU_BLUE 0xFF2896FFUL

/* ---------- shared lobby panels */

struct bitmap_data *menu_panel_bitmap(char const *name, short frame)
{
	long tag = tag_loaded(BITMAP_GROUP_TAG, name);

	return tag != NONE ? bitmap_group_get_bitmap_from_sequence(tag, 0, frame) : NULL;
}

/* the middle stops follow the edge of the menu's background bitmap */
void menu_panel_footer(short left, short top)
{
	static short const stops[] = { 410, 444, 445, 480 };
	static pixel32 const colors[] = { 0xA6000A18, 0xB8010918, 0x9C010917, 0x6600091A };
	short extra = (short)halo_screen_ui_offset_current();
	short i;

	for (i = 0; i < NUMBEROF(stops) - 1; i++)
	{
		rectangle2d strip;

		set_rectangle2d(&strip, left - extra, top + stops[i], left + 640 + extra, top + stops[i + 1]);
		draw_gradient_quad(&strip, colors[i], colors[i + 1], TRUE);
	}
}

void menu_panel_draw(rectangle2d const *bounds)
{
	/* (the menu picture occupies the first 220 by 335 texels of its
	256 by 512 frame. Stretch its middle, leaving the corners intact) */
	static short const u[] = { 0, 12, 208, 220 };
	static short const v[] = { 0, 12, 323, 335 };
	short x[] = { bounds->x0, bounds->x0 + 12, bounds->x1 - 12, bounds->x1 };
	short y[] = { bounds->y0, bounds->y0 + 12, bounds->y1 - 12, bounds->y1 };
	struct bitmap_data *bitmap = menu_panel_bitmap("pc\\bitmaps\\sel_list_desc_bkd", 0);
	short i, j;

	if (!bitmap || x[2] < x[1] || y[2] < y[1])
		return;
	for (j = 0; j < 3; j++)
	{
		for (i = 0; i < 3; i++)
		{
			rectangle2d box, source;

			set_rectangle2d(&box, x[i], y[j], x[i + 1], y[j + 1]);
			set_rectangle2d(&source, u[i], v[j], u[i + 1], v[j + 1]);
			/* (shrinking the long edges picks a lower mip and blurs
			the two-pixel outline. Keep the straight sections 1:1) */
			if (i == 1)
				source.x1 = source.x0 + MIN(source.x1 - source.x0, box.x1 - box.x0);
			if (j == 1)
				source.y1 = source.y0 + MIN(source.y1 - source.y0, box.y1 - box.y0);
			ui_widget_port_draw_panel_section(bitmap, &box, &source);
		}
	}
}

struct panel_text_state
{
	long font;
	short style, justification, initial, paragraph;
	unsigned long flags;
	real_argb_color color;
};

static boolean panel_text_begin(struct panel_text_state *saved, boolean large, pixel32 color)
{
	long font = tag_loaded('font', large ? "ui\\large_ui" : "ui\\small_ui");
	real_argb_color ink;

	if (font == NONE)
		return FALSE;
	saved->font = draw_string_get_font();
	draw_string_get_color(&saved->color);
	draw_string_get_format(&saved->style, &saved->justification, &saved->flags);
	draw_string_get_indents(&saved->initial, &saved->paragraph);
	pixel32_to_real_argb_color(color, &ink);
	draw_string_set_draw_mode(font, NONE, 0, 0, &ink);
	draw_string_set_indents(0, 0);
	return TRUE;
}

static void panel_text_end(struct panel_text_state const *saved)
{
	if (saved->font != NONE)
		draw_string_set_font(saved->font);
	draw_string_set_color(&saved->color);
	draw_string_set_format(saved->style, saved->justification, saved->flags);
	draw_string_set_indents(saved->initial, saved->paragraph);
}

void menu_panel_paragraph(rectangle2d *bounds, wchar_t const *text, pixel32 color)
{
	struct panel_text_state saved;

	if (text && panel_text_begin(&saved, TRUE, color))
	{
		rasterizer_draw_unicode_string(bounds, NULL, NULL, 0, text);
		panel_text_end(&saved);
	}
}

short menu_panel_width(wchar_t const *text, boolean large, real scale)
{
	struct panel_text_state saved;
	rectangle2d measure;
	real_rectangle2d ink;

	if (!text || !*text || !panel_text_begin(&saved, large, MENU_BLUE))
		return 0;
	set_rectangle2d(&measure, 0, 0, 4096, 1024);
	rasterizer_unicode_string_ink_bounds(&measure, text, &ink);
	panel_text_end(&saved);
	return (short)((ink.x1 - ink.x0) * scale + 0.5f);
}

void menu_draw_selected_text(rectangle2d const *bounds, wchar_t const *text, real scale, real x, real y)
{
	/* (each shadow supplies the next blur sample one unit down and right) */
	static struct { short x, y, alpha, shadow; } const blur[] =
	{
		{ -2, -2, 3, 24 }, { 1, 1, 24, 3 },
		{ -1, -2, 8, 34 }, { 1, 0, 34, 8 }, { -2, -1, 8, 34 }, { 0, 1, 34, 8 },
		{ 0, -2, 12, 12 }, { 1, -1, 12, 12 }, { -2, 0, 12, 12 }, { -1, 1, 12, 12 },
		{ 1, -2, 8, 8 }, { -2, 1, 8, 8 }
	};
	real_argb_color ink_color, saved;
	short i;

	draw_string_get_color(&saved);
	pixel32_to_real_argb_color(0xFF168AFF, &ink_color);
	for (i = 0; i < NUMBEROF(blur); i++)
	{
		ink_color.alpha = saved.alpha * blur[i].alpha / 255.0f;
		draw_string_set_color(&ink_color);
		rasterizer_text_set_shadow_color(((pixel32)(blur[i].shadow * saved.alpha) << 24) | 0x168AFF);
		rasterizer_draw_unicode_string_scaled_offset(bounds, text, scale,
			x + blur[i].x * scale, y + blur[i].y * scale);
	}
	rasterizer_text_set_shadow_color(0x00000001);
	pixel32_to_real_argb_color(0xFFF1F9FF, &ink_color);
	ink_color.alpha *= saved.alpha;
	draw_string_set_color(&ink_color);
	rasterizer_draw_unicode_string_scaled_offset(bounds, text, scale, x, y);
	rasterizer_text_set_shadow_color(0);
	draw_string_set_color(&saved);
}

static short panel_text(rectangle2d const *bounds, wchar_t const *text, boolean large, short alignment,
	real scale, pixel32 color, boolean align_capitals, boolean glow)
{
	struct panel_text_state saved;
	rectangle2d measure;
	real_rectangle2d ink;
	real width = bounds->x1 - bounds->x0;
	real height = bounds->y1 - bounds->y0;
	real x, y;
	short length, drawn = 0;
	wchar_t line[128];

	if (!text || !*text || width <= 0 || height <= 0 || !panel_text_begin(&saved, large, color))
		return 0;
	/* (a published map title can be longer than even a reduced line
	will hold. Keep labels on one line and leave room for an ellipsis) */
	for (length = 0; length < (short)NUMBEROF(line) - 4 && text[length]; length++)
		line[length] = text[length] < L' ' ? L' ' : text[length];
	line[length] = 0;
	set_rectangle2d(&measure, 0, 0, 4096, 1024);
	rasterizer_unicode_string_ink_bounds(&measure, line, &ink);
	while (length && (ink.x1 - ink.x0) * scale * 0.72f > width)
	{
		length--;
		line[length] = line[length + 1] = line[length + 2] = L'.';
		line[length + 3] = 0;
		rasterizer_unicode_string_ink_bounds(&measure, line, &ink);
	}
	if (ink.x1 > ink.x0 && ink.y1 > ink.y0)
	{
		scale = MIN(scale, width / (ink.x1 - ink.x0));
		scale = MIN(scale, height / (ink.y1 - ink.y0));
		x = bounds->x0 - ink.x0 * scale;
		if (alignment == MENU_PANEL_CENTER)
			x += (width - (ink.x1 - ink.x0) * scale) * 0.5f;
		if (align_capitals)
		{
			real_rectangle2d capitals;

			/* (descenders and the slash in a player count extend below the baseline) */
			rasterizer_unicode_string_ink_bounds(&measure, L"H", &capitals);
			y = (bounds->y0 + bounds->y1 - (capitals.y0 + capitals.y1) * scale) * 0.5f;
			y = PIN(y, bounds->y0 - ink.y0 * scale, bounds->y1 - ink.y1 * scale);
		}
		else
			y = (bounds->y0 + bounds->y1 - (ink.y0 + ink.y1) * scale) * 0.5f;
		if (alignment == MENU_PANEL_RIGHT)
			x = bounds->x1 - ink.x1 * scale;
		if (glow)
			menu_draw_selected_text(&measure, line, scale, x, y);
		else
			rasterizer_draw_unicode_string_scaled_offset(&measure, line, scale, x, y);
		drawn = (short)((ink.x1 - ink.x0) * scale + 0.5f);
	}
	panel_text_end(&saved);
	return drawn;
}

short menu_panel_text(rectangle2d const *bounds, wchar_t const *text, boolean large, boolean centered,
	real scale, pixel32 color)
{
	return panel_text(bounds, text, large, centered ? MENU_PANEL_CENTER : MENU_PANEL_LEFT, scale, color, FALSE, FALSE);
}

void menu_panel_name(rectangle2d const *bounds, wchar_t const *text, short alignment,
	real scale, pixel32 color, boolean align_capitals, boolean selected)
{
	panel_text(bounds, text, TRUE, alignment, scale, color, align_capitals, selected);
}

void menu_panel_server_text(rectangle2d const *bounds, wchar_t const *text, boolean large, real scale, pixel32 color)
{
	panel_text(bounds, text, large, MENU_PANEL_RIGHT, scale, color, FALSE, FALSE);
}

void menu_panel_label(rectangle2d const *bounds, wchar_t const *text, boolean large, short alignment,
	real scale, pixel32 color)
{
	panel_text(bounds, text, large, alignment, scale, color, TRUE, FALSE);
}

static void panel_prompt(rectangle2d const *bounds, short button, short port, wchar_t const *before,
	wchar_t const *after, pixel32 color, boolean highlighted)
{
	struct panel_text_state saved;
	real_rectangle2d prefix, suffix, capitals;
	rectangle2d measure, icon;
	boolean controller = menu_controller_navigation(port);
	short width, middle;
	real gap, x, y, scale, words;

	if (!panel_text_begin(&saved, FALSE, color))
		return;
	set_rectangle2d(&measure, 0, 0, 2048, 512);
	rasterizer_unicode_string_ink_bounds(&measure, before, &prefix);
	rasterizer_unicode_string_ink_bounds(&measure, after, &suffix);
	rasterizer_unicode_string_ink_bounds(&measure, L"H", &capitals);
	words = prefix.x1 - prefix.x0 + suffix.x1 - suffix.x0;
	width = !controller && menu_button_glyph_keyboard_active(port) ? menu_button_glyph_key_width(button) : 26;
	middle = (short)((bounds->y0 + bounds->y1) / 2);
	gap = *before ? 10.0f : 5.0f;
	scale = MIN(1.0f, (bounds->x1 - bounds->x0 - width - gap) / MAX(1.0f, words));
	x = (bounds->x0 + bounds->x1 - words * scale - width - gap) * 0.5f;
	y = middle - 1.0f - (capitals.y0 + capitals.y1) * 0.5f * scale;
	if (*before)
	{
		rasterizer_draw_unicode_string_scaled_offset(&measure, before, scale, x - prefix.x0 * scale, y);
		x += (prefix.x1 - prefix.x0) * scale + 5;
	}
	set_rectangle2d(&icon, (short)(x + 0.5f), middle - 13, (short)(x + 0.5f) + width, middle + 13);
	x += width + 5;
	if (highlighted)
	{
		struct bitmap_data *glow = menu_panel_bitmap("pc\\lobby\\highlight", 0);
		rectangle2d box;
		short left = (short)(x + 0.5f);
		short right = (short)(x + (suffix.x1 - suffix.x0) * scale + 0.5f);

		/* (leave the control glyph clear of the fade) */
		set_rectangle2d(&box, left - 12, middle - 18, right + 12, middle + 16);
		if (glow)
			draw_bitmap_in_rect(glow, &box, NULL, NULL, 0xCF66B9FF, NULL, TRUE);
	}
	if (!(controller ? menu_controller_shortcut(button, port, &icon, 0xFFFFFFFFUL) :
		menu_button_glyph_legend(button, port, &icon)))
		menu_panel_text(&icon, button == 0 ? L"A" : button == 1 ? L"B" : L"X", TRUE, TRUE, 1.0f, 0xFFFFFFFFUL);
	rasterizer_draw_unicode_string_scaled_offset(&measure, after, scale, x - suffix.x0 * scale, y);
	panel_text_end(&saved);
}

void menu_panel_prompt(rectangle2d const *bounds, short button, short port, wchar_t const *before,
	wchar_t const *after, boolean highlighted)
{
	panel_prompt(bounds, button, port, before, after, highlighted ? 0xFFFFFFFFUL : MENU_BLUE, highlighted);
}

void menu_panel_action(rectangle2d const *bounds, short button, short port, wchar_t const *caption, boolean focused)
{
	panel_prompt(bounds, button, port, L"", caption, focused ? 0xFFFFFFFFUL : MENU_BLUE, FALSE);
}

/* ---------- the ballot */

static short vote_columns(short count)
{
	if (count == 8)
		return 4;
	return count >= 6 ? 3 : 1;
}

short menu_map_vote_column(short count, short choice)
{
	if (count == 7 && choice == 6)
		return 1;
	return choice % vote_columns(count);
}

void menu_map_vote_bounds(short count, short choice, rectangle2d *bounds)
{
	short left = 20, top, width = 367, height = 70;

	if (count >= 6)
	{
		short columns = vote_columns(count);
		short column = menu_map_vote_column(count, choice);

		width = columns == 4 ? 83 : 115;
		height = count == 7 ? 97 : 151;
		left += (367 - columns * width - (columns - 1) * 11) / 2 + column * (width + 11);
		top = 83 + (choice / columns) * (height + 11);
	}
	else if (count == 5)
	{
		/* (the middle row takes the odd pixel to keep both margins equal) */
		top = 83 + choice * 65 - (choice > 2);
		height = choice == 2 ? 53 : 54;
	}
	else
		top = 83 + ((4 - count) * 81 + 1) / 2 + choice * 81;
	set_rectangle2d(bounds, left, top, left + width, top + height);
}

/* up or down from LOBBY (NONE) returns to the same column */
short menu_map_vote_move(short count, short row, short column, short dx, short dy)
{
	short columns = vote_columns(count);

	/* (the seventh card sits alone below the middle column) */
	if (count == 7)
	{
		if (row == 6)
		{
			if (dx)
				return row;
			return dy < 0 ? 4 : NONE;
		}
		if ((row == NONE && dy < 0) || (row >= 3 && dy > 0))
			return 6;
	}

	if (dx)
		return row == NONE ? NONE : (short)(row - column + (column + columns + dx) % columns);
	if (row == NONE)
		return dy > 0 ? column : (short)(count - columns + column);
	row += dy * columns;
	return row < 0 || row >= count ? NONE : row;
}

static void vote_gametype(char const *name, boolean compact, wchar_t *text)
{
	short i;

	if (!strcmp(name, "ctf"))
		name = compact ? "CTF" : "CAPTURE THE FLAG";
	else if (!strcmp(name, "king") || !strcmp(name, "koth"))
		name = compact ? "KOTH" : "KING OF THE HILL";
	else if (!strcmp(name, "team_oddball") || !strcmp(name, "teamoddball"))
		name = compact ? "TEAM BALL" : "TEAM ODDBALL";
	else if (!strcmp(name, "tslayer") || !strcmp(name, "teamslayer"))
		name = "TEAM SLAYER";
	for (i = 0; i < NETWORK_MAP_VOTE_GAMETYPE_SIZE - 1 && name[i]; i++)
	{
		unsigned char c = (unsigned char)name[i];

		text[i] = c == '_' ? ' ' : c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
	}
	text[i] = 0;
}

/* the multiplayer frames share 139 by 113 usable texels. The next
column and row include black padding around the unknown picture */
struct bitmap_data *menu_map_picture(short frame, rectangle2d *source)
{
	long tag = tag_loaded(BITMAP_GROUP_TAG, "ui\\shell\\bitmaps\\mp_map_grafix");
	short mcc = mcc_menu_preview_index(tag, frame);
	struct bitmap_data *bitmap = NULL;

	if (tag == NONE)
		return NULL;
	if (mcc != NONE)
	{
		bitmap = mcc_menu_preview_bitmap(mcc, source);
		if (bitmap)
			return bitmap;
	}
	else if (frame != NONE)
	{
		short level = custom_edition_maps_campaign_level(frame);

		bitmap = custom_edition_maps_picture(tag, &frame);
		if (bitmap)
		{
			/* (campaign art has a fixed extent. CE pictures fill their bitmap) */
			set_rectangle2d(source, 0, 0, level == NONE ? bitmap->width : 140, level == NONE ? bitmap->height : 114);
			return bitmap;
		}
		bitmap = bitmap_group_get_bitmap_from_sequence(tag, 0, frame);
	}
	if (!bitmap)
		bitmap = bitmap_group_get_bitmap_from_sequence(tag, 0, 13);
	set_rectangle2d(source, 0, 0, 139, 113);
	return bitmap;
}

boolean menu_original_thumbnails(void)
{
	return !strcmp(config_string("display.map_thumbnail_style"), "original");
}

static void thumbnail_bordered(struct bitmap_data *bitmap, rectangle2d *source, rectangle2d const *box)
{
	short x = box->x0, y = box->y0, width = box->x1 - x, height = box->y1 - y;
	rectangle2d bounds = *box;
	pixel32 outline = 0x8556AFF3UL;

	ui_widget_port_draw_portrait(bitmap, &bounds, source);
	/* (the border in the map bitmap disappears on the smaller cards) */
	set_rectangle2d(&bounds, x - 1, y - 1, x + width + 1, y);
	draw_quad(&bounds, outline);
	offset_rectangle2d(&bounds, 0, height + 1);
	draw_quad(&bounds, outline);
	set_rectangle2d(&bounds, x - 1, y, x, y + height);
	draw_quad(&bounds, outline);
	offset_rectangle2d(&bounds, width + 1, 0);
	draw_quad(&bounds, outline);
}

void menu_panel_map_glyph(rectangle2d bounds, int format, pixel32 color, boolean thumbnail)
{
	wchar_t const *label;
	pixel32 tint, alpha = color & 0xFF000000UL;
	real glyph_scale = thumbnail ? 0.50f : 0.34f;

	switch (format)
	{
	case P2P_MAP_XBOX: label = L"XBX"; tint = 0x95EB81; break;
	case P2P_MAP_MCC: label = L"MCC"; tint = 0x89DFFF; break;
	case P2P_MAP_CE: label = L"CE"; tint = 0x64AAFF; break;
	default:
		label = L"?";
		tint = thumbnail ? 0xC0C9D4 : 0xA0ADBD;
		glyph_scale = thumbnail ? 0.62f : 0.46f;
		break;
	}
	if (thumbnail)
	{
		struct bitmap_data *glow = menu_panel_bitmap("pc\\lobby\\highlight", 0);
		rectangle2d shadow;
		short left = bounds.x0 + 7, top = bounds.y0 + 7;

		set_rectangle2d(&bounds, left, top, bounds.x1, top + 9);
		if (glow)
		{
			short right = left + menu_panel_width(label, TRUE, glyph_scale);

			/* (a broad shadow and a darker centre keep the letters clear over bright sky) */
			set_rectangle2d(&shadow, left - 6, top - 7, right + 6, top + 16);
			draw_bitmap_in_rect(glow, &shadow, NULL, NULL, 0xFF000A1EUL, NULL, TRUE);
			set_rectangle2d(&shadow, left - 4, top - 5, right + 4, top + 14);
			draw_bitmap_in_rect(glow, &shadow, NULL, NULL, 0x99000A1EUL, NULL, TRUE);
		}
	}
	menu_panel_text(&bounds, label, TRUE, !thumbnail, glyph_scale, tint | alpha);
}

pixel32 menu_panel_fade(pixel32 color, unsigned long elapsed, unsigned long duration)
{
	real remaining;

	if (elapsed >= duration)
		return color;
	remaining = 1.0f - (real)elapsed / duration;
	return (color & 0xFFFFFF) | ((pixel32)((color >> 24) * (1.0f - remaining * remaining) + 0.5f) << 24);
}

/* vertex colours fade the picture without changing a shared texture */
struct thumbnail_stop
{
	real fraction;
	short alpha;
};

void menu_map_thumbnail(char const *map_name, rectangle2d const *box, short style, short join_top, short join_bottom)
{
	rectangle2d source = { 0 };
	struct bitmap_data *bitmap = menu_map_picture(map_name ? menu_map_display_index(map_name) : NONE, &source);

	menu_panel_picture(bitmap, source, box, style, join_top, join_bottom);
}

void menu_panel_picture(struct bitmap_data *bitmap, rectangle2d source, rectangle2d const *box, short style,
	short join_top, short join_bottom)
{
	/* (intersections of tangents to the frame's inner radius of eight,
	11.25 degrees apart. Read backwards for the other coordinate) */
	static real const arc[] = { 0, 0.3074f, 0.9104f, 1.7859f, 2.9002f, 4.2105f, 5.6664f, 7.2120f };
	static struct thumbnail_stop const preview[] = {
		{.18f,255}, {.35f,255},
		{.43f,238}, {.56f,158}, {.66f,86}, {.76f,36}, {.91f,2}, {1,0}
	};
	static struct thumbnail_stop const tile[] = {
		{.45f,255}, {.66f,187}, {.87f,34}, {1,0}
	};
	static struct thumbnail_stop const list[] = {
		{0,255}, {.18f,255}, {.38f,255}, {.45f,255}, {.61f,204}, {.78f,68}, {1,0}
	};
	static struct thumbnail_stop const across[] = { {0,255}, {1,255} };
	static struct thumbnail_stop const joined[] = {
		{0,255}, {.08f,255}, {.14f,255}, {.20f,255}, {.26f,255}, {.31f,255}, {1,255}
	};
	boolean row = style == MENU_THUMBNAIL_ROW;
	boolean connected = join_bottom > join_top && join_top < box->y1;
	struct thumbnail_stop const *xs = row ? list : connected ? joined : across;
	struct thumbnail_stop const *ys = style == MENU_THUMBNAIL_TILE ? tile : preview;
	short columns = row ? NUMBEROF(list) : connected ? NUMBEROF(joined) : NUMBEROF(across);
	short rows = NUMBEROF(arc) + (row ? NUMBEROF(arc) :
		style == MENU_THUMBNAIL_TILE ? NUMBEROF(tile) : NUMBEROF(preview));
	real width = box->x1 - box->x0, height = box->y1 - box->y0;
	real u, v, du, dv, scale;
	struct rasterizer_dynamic_screen_geometry_parameters parameters;
	struct dynamic_screen_vertex lines[2][MAX(NUMBEROF(list), NUMBEROF(joined))];
	short i, j;

	if (!bitmap || bitmap->width <= 0 || bitmap->height <= 0 || width <= 0 || height <= 0)
		return;
	if (style == MENU_THUMBNAIL_BORDERED)
	{
		thumbnail_bordered(bitmap, &source, box);
		return;
	}
	/* (crop about the centre. Only the atlas's picture, not its padding,
	contributes to the aspect ratio) */
	scale = MIN(MIN(source.x1, bitmap->width) / width, MIN(source.y1, bitmap->height) / height);
	du = scale / bitmap->width;
	dv = scale / bitmap->height;
	u = (MIN(source.x1, bitmap->width) / (real)bitmap->width - width * du) * 0.5f;
	v = (MIN(source.y1, bitmap->height) / (real)bitmap->height - height * dv) * (row ? 0.47f : 0.5f);
	memset(&parameters, 0, sizeof(parameters));
	parameters.map[0] = bitmap;
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	for (j = 0; j < rows; j++)
	{
		real y, corner, opacity;
		struct dynamic_screen_vertex *line = lines[j & 1];
		struct dynamic_screen_vertex *above = lines[1 - (j & 1)];

		if (j < NUMBEROF(arc) || row)
		{
			/* (list pictures also follow the bottom left corner) */
			short point = j < NUMBEROF(arc) ? j : rows - 1 - j;

			y = j < NUMBEROF(arc) ? arc[point] : height - arc[point];
			corner = arc[NUMBEROF(arc) - 1 - point];
			opacity = 1.0f;
		}
		else
		{
			struct thumbnail_stop const *stop = &ys[j - NUMBEROF(arc)];

			y = height * stop->fraction;
			corner = 0.0f;
			opacity = stop->alpha / 255.0f;
		}
		for (i = 0; i < columns; i++)
		{
			real x = width * xs[i].fraction;
			real alpha = xs[i].alpha * opacity;
			struct dynamic_screen_vertex *vertex = &line[i];

			if (!i && (!connected || join_top > box->y0))
				x += corner;
			if (!row && i == columns - 1)
				x -= corner;
			if (connected)
			{
				/* (feather the open edge about the centre of the focused row) */
				real dx = x / (0.31f * width);
				real dy = (box->y0 + y - (join_top + join_bottom) * 0.5f) / 108.8f;
				real distance = sqrtf(dx * dx + dy * dy);

				alpha *= PIN((distance - 0.25f) / 0.75f, 0.0f, 1.0f);
			}
			vertex->position.x = box->x0 + x;
			vertex->position.y = box->y0 + y;
			vertex->texture_coordinates.x = u + x * du;
			vertex->texture_coordinates.y = v + y * dv;
			vertex->color = ((pixel32)(alpha + 0.5f) << 24) | (style == MENU_THUMBNAIL_PREVIEW ? 0xEDEFF2 : 0xFFFFFF);
			if (j && i)
			{
				struct dynamic_screen_vertex quad[4] = { above[i - 1], above[i], line[i], line[i - 1] };

				/* (only the rounded left end of a list picture varies by height) */
				if (row && i > 1)
				{
					if (j != rows - 1)
						continue;
					quad[0].position.y = quad[1].position.y = box->y0;
					quad[0].texture_coordinates.y = quad[1].texture_coordinates.y = v;
				}
				rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, quad);
			}
		}
	}
}

static wchar_t const *vote_label(short votes)
{
	return votes == 1 ? L"vote" : L"votes";
}

static void vote_arrows(rectangle2d const *bounds, rectangle2d const *score, short tally_width)
{
	struct bitmap_data *right = menu_panel_bitmap("pc\\bitmaps\\arrow_sm_right", 0);
	struct bitmap_data *left = menu_panel_bitmap("pc\\bitmaps\\arrow_sm_left", 0);
	rectangle2d box, source;
	short end = (bounds->x1 - bounds->x0 - tally_width) / 2;
	short size = bounds->x1 - bounds->x0 < 100 ? 4 : 6;
	short start = 2 + (end - 2 - 3 * size) / 2;
	short middle = (score->y0 + score->y1) / 2;
	short i;

	if (!right || !left)
		return;
	/* (the frame has empty rows below the arrow) */
	set_rectangle2d(&source, 0, 0, 6, 11);
	for (i = 0; i < 3; i++)
	{
		short inset = start + i * size;

		set_rectangle2d(&box, bounds->x0 + inset, middle - size, bounds->x0 + inset + size, middle + size);
		draw_bitmap_in_rect(right, &box, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
		set_rectangle2d(&box, bounds->x1 - inset - size, middle - size, bounds->x1 - inset, middle + size);
		draw_bitmap_in_rect(left, &box, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
	}
}

static void vote_original_picture(rectangle2d *picture, short count, short x, short y)
{
	if (count == 8)
		set_rectangle2d(picture, x + 9, y + 12, x + 74, y + 65);
	else if (count == 7)
		set_rectangle2d(picture, x + 34, y + 6, x + 81, y + 44);
	else if (count == 6)
		set_rectangle2d(picture, x + 16, y + 9, x + 99, y + 76);
	else if (count == 5)
		set_rectangle2d(picture, x + 39, y + 7, x + 88, y + 47);
	else
		set_rectangle2d(picture, x + 31, y + 8, x + 98, y + 62);
}

static int vote_map_format(struct network_map_vote_status const *status, short choice)
{
	return status->has_level_names ? network_lobby_map_format(status->map_names[choice]) : P2P_MAP_UNKNOWN;
}

/* ---------- Community Maps pictures */

/* The repository allocates the catalogue and pixels with the C library. */
#undef free

struct menu_map_preview
{
	char filename[MAP_CATALOG_FILENAME_SIZE];
	char digest[65];
	struct mod_picture picture;
	boolean checked;
};

static struct
{
	short screen, count;
	boolean finished;
	unsigned long selected_at;
	struct map_catalog *catalog;
	struct menu_map_preview entries[NETWORK_MAP_VOTE_MAXIMUM_CHOICES];
	struct menu_map_preview *pending;
} previews;

void menu_map_previews_dispose(short screen)
{
	short i;

	if (!screen || screen != previews.screen)
		return;
	if (map_repository_previews_active())
		map_repository_close();
	for (i = 0; i < previews.count; i++)
		mods_picture_dispose(&previews.entries[i].picture);
	free(previews.catalog);
	memset(&previews, 0, sizeof(previews));
}

/* a screen behind the ballot or the prejoin lobby can still draw */
static boolean preview_screen(short screen)
{
	if (screen < previews.screen || config_boolean("debug.null_renderer"))
		return FALSE;
	if (screen != previews.screen)
	{
		menu_map_previews_dispose(previews.screen);
		previews.screen = screen;
	}
	return TRUE;
}

/* hosts give a filename but no hash. A shared name cannot identify
a particular revision, even if only one version has a picture */
static struct map_listing const *preview_listing(struct map_catalog const *catalog, char const *filename)
{
	int first = 0, end = catalog->count;

	while (first < end)
	{
		int middle = (first + end) / 2;
		struct map_listing const *map = &catalog->maps[middle];
		int order = map_catalog_compare(filename, map->filename);

		if (!order)
			return !map->shared_name && map->archived && map->halomaps && *map->image ? map : NULL;
		if (order < 0)
			end = middle;
		else
			first = middle + 1;
	}
	return NULL;
}

static void previews_update(void)
{
	struct map_preview result;
	short i;
	int state;

	if (!previews.count || previews.finished)
		return;
	if (!map_repository_previews_active())
	{
		/* (a join prompt can take the repository while a picture is pending) */
		if (previews.pending)
		{
			previews.pending->checked = FALSE;
			previews.pending = NULL;
		}
		free(previews.catalog);
		previews.catalog = NULL;
		map_repository_open_previews(config_boolean("game.community_maps_online"));
		if (!map_repository_previews_active())
			return;
	}
	if (previews.pending)
	{
		struct menu_map_preview *entry = previews.pending;

		if (!map_repository_take_preview(&result))
			return;
		/* (changing servers clears the previous selection's digest) */
		if (result.rgba && *entry->digest && !strcmp(result.digest, entry->digest))
			mods_picture_create(&entry->picture, result.rgba, result.width, result.height);
		free(result.rgba);
		previews.pending = NULL;
	}
	if (!previews.catalog)
	{
		previews.catalog = map_repository_take(&state);
		if (state == REPOSITORY_LOADING)
			return;
		if (!previews.catalog || !previews.catalog->authenticated)
		{
			free(previews.catalog);
			previews.catalog = NULL;
			previews.finished = TRUE;
			map_repository_close();
			return;
		}
	}
	for (i = 0; i < previews.count; i++)
	{
		struct menu_map_preview *entry = &previews.entries[i];
		struct map_listing const *map;

		if (entry->checked)
			continue;
		map = preview_listing(previews.catalog, entry->filename);
		if (map)
		{
			if (map_repository_request(map, FALSE))
			{
				strcpy(entry->digest, map->digest);
				entry->checked = TRUE;
				previews.pending = entry;
			}
			return;
		}
		entry->checked = TRUE;
	}
	/* (keep the listings while scrolling through servers) */
	previews.finished = TRUE;
	if (previews.screen != MENU_PREVIEW_BROWSER)
	{
		free(previews.catalog);
		previews.catalog = NULL;
		map_repository_close();
	}
}

static boolean preview_filename(char *filename, char const *name)
{
	if (!name || !*name || strlen(name) + sizeof(".map") > MAP_CATALOG_FILENAME_SIZE)
		return FALSE;
	strcpy(filename, name);
	strcat(filename, ".map");
	return TRUE;
}

char const *menu_ce_preview_name(char const *level)
{
	return network_lobby_map_format(level) == P2P_MAP_CE ? level + sizeof(CUSTOM_EDITION_LEVEL_NAME_PREFIX) - 1 : NULL;
}

static struct bitmap_data *local_picture(char const *level, rectangle2d *source)
{
	struct bitmap_data *bitmap;
	rectangle2d placeholder;

	if (!level)
		return NULL;
	bitmap = menu_map_picture(menu_map_display_index(level), source);
	return bitmap && bitmap != menu_map_picture(NONE, &placeholder) ? bitmap : NULL;
}

void menu_lobby_thumbnail(short screen, char const *level, char const *name, rectangle2d const *box, short style)
{
	struct menu_map_preview *entry = previews.entries;
	char filename[MAP_CATALOG_FILENAME_SIZE];
	struct bitmap_data *local;
	rectangle2d source;

	if (!preview_screen(screen))
	{
		menu_map_thumbnail(level, box, style, 0, 0);
		return;
	}
	if (!preview_filename(filename, name))
		filename[0] = 0;
	if (map_catalog_compare(filename, entry->filename))
	{
		mods_picture_dispose(&entry->picture);
		memset(entry, 0, sizeof(*entry));
		strcpy(entry->filename, filename);
		previews.selected_at = system_milliseconds();
		previews.finished = FALSE;
	}
	if (!*filename)
	{
		menu_map_thumbnail(level, box, style, 0, 0);
		return;
	}
	local = local_picture(level, &source);
	if (local)
	{
		menu_panel_picture(local, source, box, style, 0, 0);
		return;
	}
	/* (skip servers the player scrolls past) */
	if (screen != MENU_PREVIEW_BROWSER || system_milliseconds() - previews.selected_at >= 200)
	{
		previews.count = 1;
		previews_update();
	}
	if (entry->picture.bitmap)
		mods_picture_draw(&entry->picture, *box, style, NULL);
	else
		menu_map_thumbnail(NULL, box, style, 0, 0);
}

static struct menu_map_preview *preview_for(char const *filename)
{
	short i;

	for (i = 0; i < previews.count; i++)
		if (!map_catalog_compare(filename, previews.entries[i].filename))
			return &previews.entries[i];
	return NULL;
}

void menu_map_vote_previews_update(struct network_map_vote_status const *status)
{
	short i;

	if (!status->has_level_names || status->count > NUMBEROF(previews.entries))
		return;
	if (previews.screen != MENU_PREVIEW_VOTE)
	{
		if (!preview_screen(MENU_PREVIEW_VOTE))
			return;
		for (i = 0; i < status->count; i++)
		{
			char const *level = status->map_names[i];
			char filename[MAP_CATALOG_FILENAME_SIZE];
			rectangle2d source;

			if (!preview_filename(filename, menu_ce_preview_name(level)) || preview_for(filename))
				continue;
			if (!local_picture(level, &source))
				strcpy(previews.entries[previews.count++].filename, filename);
		}
	}
	previews_update();
}

static void vote_thumbnail(char const *level, rectangle2d const *box, short style, rectangle2d const *join)
{
	struct menu_map_preview *entry = NULL;
	char filename[MAP_CATALOG_FILENAME_SIZE];

	if (previews.screen == MENU_PREVIEW_VOTE && preview_filename(filename, menu_ce_preview_name(level)))
		entry = preview_for(filename);
	if (entry && entry->picture.bitmap)
		mods_picture_draw(&entry->picture, *box, style, join);
	else
		menu_map_thumbnail(level, box, style, join ? join->y0 : 0, join ? join->y1 : 0);
}

void menu_map_vote_choice(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short choice, boolean focused)
{
	wchar_t name[64], gametype[NETWORK_MAP_VOTE_GAMETYPE_SIZE], tally[16];
	rectangle2d title, type, score, picture;
	short x = bounds->x0, y = bounds->y0;
	short middle = (bounds->y0 + bounds->y1) / 2;
	short votes = status->votes[choice], tally_width, style;
	boolean grid = status->count >= 6;
	real title_scale, type_scale, score_scale;
	boolean compact = status->count == 5;

	if (!choice)
	{
		rectangle2d first;

		menu_map_vote_bounds(status->count, 0, &first);
		menu_panel_footer(x - first.x0, y - first.y0);
	}
	menu_panel_draw(bounds);
	menus_map_display_name(status->map_names[choice], name, NUMBEROF(name));
	vote_gametype(status->gametypes[choice], grid, gametype);
	usnprintf(tally, NUMBEROF(tally) - 1, L"%s%d %s", status->chosen == choice ? L"*" : L"", votes, vote_label(votes));
	if (menu_original_thumbnails())
	{
		style = MENU_THUMBNAIL_BORDERED;
		vote_original_picture(&picture, status->count, x, y);
	}
	else if (grid)
	{
		/* (the seven-choice ballot has three shorter rows) */
		style = MENU_THUMBNAIL_TILE;
		set_rectangle2d(&picture, x + 2, y + 2, bounds->x1 - 2, y + (status->count == 7 ? 60 : 99));
	}
	else
	{
		style = MENU_THUMBNAIL_ROW;
		set_rectangle2d(&picture, x + 2, y + 2, x + 140, bounds->y1 - 2);
	}
	vote_thumbnail(status->map_names[choice], &picture, style, NULL);
	menu_panel_map_glyph(picture, vote_map_format(status, choice), MENU_BLUE, TRUE);
	if (status->count == 8)
	{
		set_rectangle2d(&title, x + 6, y + 71, x + 77, y + 90);
		set_rectangle2d(&type, x + 5, y + 92, x + 78, y + 110);
		set_rectangle2d(&score, x + 17, y + 114, x + 66, y + 136);
		title_scale = 0.68f;
		type_scale = score_scale = 0.78f;
	}
	else if (status->count == 7)
	{
		set_rectangle2d(&title, x + 7, y + 45, x + 108, y + 62);
		set_rectangle2d(&type, x + 7, y + 62, x + 108, y + 76);
		set_rectangle2d(&score, x + 24, y + 76, x + 91, y + 92);
		title_scale = 0.80f;
		type_scale = score_scale = 0.86f;
	}
	else if (grid)
	{
		title_scale = 0.86f;
		type_scale = 0.95f;
		score_scale = 0.94f;
		set_rectangle2d(&title, x + 7, y + 79, x + 108, y + 99);
		set_rectangle2d(&type, x + 7, y + 100, x + 108, y + 118);
		set_rectangle2d(&score, x + 24, y + 120, x + 91, y + 142);
	}
	else
	{
		title_scale = compact ? 0.87f : 0.98f;
		type_scale = compact ? 0.92f : 0.97f;
		score_scale = 0.98f;
		set_rectangle2d(&title, x + 115, middle - (compact ? 22 : 27), x + 276, middle);
		set_rectangle2d(&type, x + 115, middle, x + 276, middle + (compact ? 20 : 22));
		set_rectangle2d(&score, x + 278, middle - 12, x + 357, middle + 12);
	}
	menu_panel_name(&title, name, grid ? MENU_PANEL_CENTER : MENU_PANEL_LEFT, title_scale, MENU_BLUE, FALSE, focused);
	menu_panel_text(&type, gametype, FALSE, grid, type_scale, MENU_BLUE);
	tally_width = menu_panel_text(&score, tally, FALSE, TRUE, score_scale, MENU_BLUE);
	if (grid && focused)
		vote_arrows(bounds, &score, tally_width);
}

/* the level list's focused row opens onto its preview. Drawing the
join separately leaves both mouse targets in place */
static rectangle2d vote_join_panels(rectangle2d const *panel, short count, short focused)
{
	rectangle2d card = { 0 };

	if (focused != NONE && count < 6)
	{
		menu_map_vote_bounds(count, focused, &card);
		offset_rectangle2d(&card, panel->x0 - 400, panel->y0 - 83);
		menu_panel_join(panel, card);
	}
	return card;
}

void menu_panel_join(rectangle2d const *panel, rectangle2d card)
{
	struct bitmap_data *bitmap = menu_panel_bitmap("pc\\bitmaps\\sel_list_desc_bkd", 0);
	rectangle2d box, source;

	if (!bitmap)
		return;
	/* (only a flush first or last row replaces a corner of the preview) */
	set_rectangle2d(&box, card.x1 - 12, card.y0, panel->x0 + (card.y0 == panel->y0 ? 12 : 2), card.y0 + 12);
	set_rectangle2d(&source, 12, 0, 12 + box.x1 - box.x0, 12);
	ui_widget_port_draw_panel_section(bitmap, &box, &source);
	set_rectangle2d(&box, card.x1 - 12, card.y1 - 12, panel->x0 + (card.y1 == panel->y1 ? 12 : 2), card.y1);
	set_rectangle2d(&source, 12, 323, 12 + box.x1 - box.x0, 335);
	ui_widget_port_draw_panel_section(bitmap, &box, &source);
	/* (only the fill extends past the filtered edge of the preview border) */
	set_rectangle2d(&box, card.x1 - 4, card.y0 + 2, panel->x0 + 3, card.y1 - 2);
	set_rectangle2d(&source, 12, 12, 12 + box.x1 - box.x0, 12 + box.y1 - box.y0);
	ui_widget_port_draw_panel_section(bitmap, &box, &source);
}

static void vote_line(rectangle2d const *panel, short top, wchar_t const *text, pixel32 color)
{
	rectangle2d line;

	set_rectangle2d(&line, panel->x0 + 10, panel->y0 + top, panel->x1 - 10, panel->y0 + top + 20);
	menu_panel_text(&line, text, FALSE, TRUE, 1.0f, color);
}

void menu_map_vote_details(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short choice, boolean focused, short port, unsigned long elapsed)
{
	wchar_t name[64], gametype[NETWORK_MAP_VOTE_GAMETYPE_SIZE], tally[48], timer[32];
	short votes = status->votes[choice];
	rectangle2d prompt, picture, joined, title;
	boolean change = status->chosen != NONE && status->chosen != choice;
	/* (keep the labels visible when stepping through several maps quickly) */
	pixel32 label = 0x33000000UL + menu_panel_fade(0xCC2896FFUL, elapsed, 215);

	menu_panel_draw(bounds);
	joined = vote_join_panels(bounds, status->count, focused ? choice : NONE);
	if (menu_original_thumbnails())
	{
		set_rectangle2d(&picture, bounds->x0 + 40, bounds->y0 + 13, bounds->x0 + 179, bounds->y0 + 126);
		vote_thumbnail(status->map_names[choice], &picture, MENU_THUMBNAIL_BORDERED, NULL);
	}
	else
	{
		set_rectangle2d(&picture, bounds->x0 + 2, bounds->y0 + 2, bounds->x1 - 2, bounds->y0 + 178);
		vote_thumbnail(status->map_names[choice], &picture, MENU_THUMBNAIL_PREVIEW, &joined);
	}
	/* (only the grid has a separate preview) */
	if (status->count >= 6)
		menu_panel_map_glyph(picture, vote_map_format(status, choice), MENU_BLUE, TRUE);
	menus_map_display_name(status->map_names[choice], name, NUMBEROF(name));
	vote_gametype(status->gametypes[choice], FALSE, gametype);
	set_rectangle2d(&title, bounds->x0 + 10, bounds->y0 + 130, bounds->x1 - 10, bounds->y0 + 152);
	menu_panel_text(&title, name, TRUE, TRUE, 0.98f, label);
	vote_line(bounds, 155, gametype, label);
	usnprintf(tally, NUMBEROF(tally) - 1, L"%d %s%s", votes, vote_label(votes),
		status->winner == NONE && status->chosen == choice ? L" \x00B7 Your vote" : L"");
	if (status->winner == NONE)
	{
		usnprintf(timer, NUMBEROF(timer) - 1, L"%d s left", status->seconds_left);
		vote_line(bounds, 184, tally, MENU_BLUE);
		vote_line(bounds, 207, timer, MENU_BLUE);
		set_rectangle2d(&prompt, bounds->x0 + 10, bounds->y0 + 253, bounds->x1 - 10, bounds->y0 + 279);
		if (!menu_xbox_prompts() || !menu_xbox_prompt(prompt, 0, port, change ? L"CHANGE VOTE" : L"VOTE",
			FALSE, 1.0f, MENU_PANEL_CENTER))
			menu_panel_prompt(&prompt, 0, port, L"Press", change ? L"to change vote" : L"to vote", FALSE);
	}
	else
	{
		vote_line(bounds, 184, L"Next game:", MENU_BLUE);
		vote_line(bounds, 207, name, MENU_BLUE);
		vote_line(bounds, 256, tally, MENU_BLUE);
	}
}
