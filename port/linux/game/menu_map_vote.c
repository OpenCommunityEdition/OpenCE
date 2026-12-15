/*
MENU_MAP_VOTE.C

The dedicated server ballot. The list owns focus and click targets
(menu_functions.c), the server owns the order, counts and result.
*/

#include "cseries.h"
#include "menu_map_vote.h"
#include "cutscene/cinematics.h"
#include "menu_button_glyphs.h"
#include "network_map_vote.h"
#include "custom_edition_maps.h"
#include "mcc_menu_preview.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/unicode.h"

#include <string.h>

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

static short panel_text(rectangle2d const *bounds, wchar_t const *text, boolean large, boolean centered,
	real scale, pixel32 color, boolean server)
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
		if (centered)
			x += (width - (ink.x1 - ink.x0) * scale) * 0.5f;
		y = (bounds->y0 + bounds->y1 - (ink.y0 + ink.y1) * scale) * 0.5f;
		if (server)
			x = bounds->x1 - ink.x1 * scale;
		rasterizer_draw_unicode_string_scaled_offset(&measure, line, scale, x, y);
		drawn = (short)((ink.x1 - ink.x0) * scale + 0.5f);
	}
	panel_text_end(&saved);
	return drawn;
}

short menu_panel_text(rectangle2d const *bounds, wchar_t const *text, boolean large, boolean centered,
	real scale, pixel32 color)
{
	return panel_text(bounds, text, large, centered, scale, color, FALSE);
}

void menu_panel_server_text(rectangle2d const *bounds, wchar_t const *text, boolean large, real scale, pixel32 color)
{
	panel_text(bounds, text, large, FALSE, scale, color, TRUE);
}

void menu_panel_prompt(rectangle2d const *bounds, short button, short port, wchar_t const *before,
	wchar_t const *after, boolean highlighted)
{
	struct panel_text_state saved;
	real_rectangle2d prefix, suffix, capitals;
	rectangle2d measure, icon;
	short width, middle;
	real gap, x, y, scale, words;

	if (!panel_text_begin(&saved, FALSE, highlighted ? 0xFFFFFFFFUL : MENU_BLUE))
		return;
	set_rectangle2d(&measure, 0, 0, 2048, 512);
	rasterizer_unicode_string_ink_bounds(&measure, before, &prefix);
	rasterizer_unicode_string_ink_bounds(&measure, after, &suffix);
	rasterizer_unicode_string_ink_bounds(&measure, L"H", &capitals);
	words = prefix.x1 - prefix.x0 + suffix.x1 - suffix.x0;
	width = menu_button_glyph_keyboard_active(port) ? menu_button_glyph_key_width(button) : 26;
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
	if (!menu_button_glyph_legend(button, port, &icon))
		menu_panel_text(&icon, button == 0 ? L"A" : L"X", TRUE, TRUE, 1.0f, 0xFFFFFFFFUL);
	rasterizer_draw_unicode_string_scaled_offset(&measure, after, scale, x - suffix.x0 * scale, y);
	panel_text_end(&saved);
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
static void menu_map_picture(char const *map_name, rectangle2d *bounds)
{
	long tag = tag_loaded(BITMAP_GROUP_TAG, "ui\\shell\\bitmaps\\mp_map_grafix");
	short frame = menu_map_display_index(map_name);
	short mcc = mcc_menu_preview_index(tag, frame);
	struct bitmap_data *bitmap = NULL;
	rectangle2d source;

	if (tag == NONE)
		return;
	if (mcc != NONE)
	{
		if (mcc_menu_preview_draw(mcc, bounds, NULL, 0xFFFFFFFFUL, NULL))
			return;
	}
	else if (frame != NONE)
	{
		short level = custom_edition_maps_campaign_level(frame);

		bitmap = custom_edition_maps_picture(tag, &frame);
		if (bitmap)
		{
			/* (campaign art has a fixed extent. CE pictures fill their bitmap) */
			set_rectangle2d(&source, 0, 0, 140, 114);
			draw_bitmap_in_rect(bitmap, bounds, level == NONE ? NULL : &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
			return;
		}
		bitmap = bitmap_group_get_bitmap_from_sequence(tag, 0, frame);
	}
	if (!bitmap)
		bitmap = bitmap_group_get_bitmap_from_sequence(tag, 0, 13);
	set_rectangle2d(&source, 0, 0, 139, 113);
	draw_bitmap_in_rect(bitmap, bounds, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
}

void menu_map_thumbnail(char const *map_name, rectangle2d const *box)
{
	short x = box->x0, y = box->y0, width = box->x1 - x, height = box->y1 - y;
	rectangle2d bounds = *box;
	pixel32 outline = 0x8556AFF3UL;

	menu_map_picture(map_name, &bounds);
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

static wchar_t const *vote_label(short votes)
{
	return votes == 1 ? L"vote" : L"votes";
}

static void vote_arrows(rectangle2d const *bounds, rectangle2d const *picture, rectangle2d const *score,
	short tally_width, boolean grid)
{
	struct bitmap_data *right = menu_panel_bitmap("pc\\bitmaps\\arrow_sm_right", 0);
	struct bitmap_data *left = grid ? menu_panel_bitmap("pc\\bitmaps\\arrow_sm_left", 0) : NULL;
	rectangle2d box, source;
	/* (the card border takes two units, the picture outline one.
	The grid's centred tally leaves equal space on each side) */
	short end = grid ? (bounds->x1 - bounds->x0 - tally_width) / 2 : picture->x0 - 1 - bounds->x0;
	short size = bounds->x1 - bounds->x0 < 100 ? 4 : 6;
	short start = 2 + (end - 2 - 3 * size) / 2;
	short middle = grid ? (score->y0 + score->y1) / 2 : (picture->y0 + picture->y1) / 2;
	short i;

	/* (the frame has empty rows below the arrow) */
	set_rectangle2d(&source, 0, 0, 6, 11);
	for (i = 0; i < 3; i++)
	{
		short inset = start + i * size;

		set_rectangle2d(&box, bounds->x0 + inset, middle - size, bounds->x0 + inset + size, middle + size);
		draw_bitmap_in_rect(right, &box, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
		if (left)
		{
			set_rectangle2d(&box, bounds->x1 - inset - size, middle - size, bounds->x1 - inset, middle + size);
			draw_bitmap_in_rect(left, &box, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
		}
	}
}

void menu_map_vote_choice(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short choice, boolean focused)
{
	wchar_t name[64], gametype[NETWORK_MAP_VOTE_GAMETYPE_SIZE], tally[16];
	rectangle2d title, type, score, picture;
	short x = bounds->x0, y = bounds->y0;
	short middle = (bounds->y0 + bounds->y1) / 2;
	short votes = status->votes[choice], tally_width;
	boolean grid = status->count >= 6;
	real title_scale = 1.0f, type_scale = 1.0f, score_scale = 1.0f;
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
	if (status->count == 8)
	{
		set_rectangle2d(&picture, x + 9, y + 12, x + 74, y + 65);
		set_rectangle2d(&title, x + 6, y + 71, x + 77, y + 90);
		set_rectangle2d(&type, x + 5, y + 92, x + 78, y + 110);
		set_rectangle2d(&score, x + 17, y + 114, x + 66, y + 136);
		title_scale = 0.68f;
		type_scale = score_scale = 0.78f;
	}
	else if (status->count == 7)
	{
		set_rectangle2d(&picture, x + 34, y + 6, x + 81, y + 44);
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
		set_rectangle2d(&picture, x + 16, y + 9, x + 99, y + 76);
		set_rectangle2d(&title, x + 7, y + 79, x + 108, y + 99);
		set_rectangle2d(&type, x + 7, y + 100, x + 108, y + 118);
		set_rectangle2d(&score, x + 24, y + 120, x + 91, y + 142);
	}
	else
	{
		if (compact)
			set_rectangle2d(&picture, x + 39, y + 7, x + 88, y + 47);
		else
			set_rectangle2d(&picture, x + 31, y + 8, x + 98, y + 62);
		set_rectangle2d(&title, x + 116, middle - (compact ? 22 : 27), x + 276, middle);
		set_rectangle2d(&type, x + 115, middle, x + 276, middle + (compact ? 20 : 22));
		set_rectangle2d(&score, x + 278, middle - 12, x + 357, middle + 12);
	}
	menu_map_thumbnail(status->map_names[choice], &picture);
	menu_panel_text(&title, name, TRUE, grid, title_scale, MENU_BLUE);
	menu_panel_text(&type, gametype, FALSE, grid, type_scale, MENU_BLUE);
	tally_width = menu_panel_text(&score, tally, FALSE, TRUE, score_scale, MENU_BLUE);
	if (focused)
		vote_arrows(bounds, &picture, &score, tally_width, grid);
}

/* the level list's focused row opens onto its preview. Drawing the
join separately leaves both mouse targets in place */
static void vote_join_panels(rectangle2d const *panel, short count, short focused)
{
	struct bitmap_data *bitmap;
	rectangle2d card, box, source;

	if (focused == NONE || count >= 6)
		return;
	bitmap = menu_panel_bitmap("pc\\bitmaps\\sel_list_desc_bkd", 0);
	if (!bitmap)
		return;
	menu_map_vote_bounds(count, focused, &card);
	offset_rectangle2d(&card, panel->x0 - 400, panel->y0 - 83);
	/* (only a flush first or last row replaces a corner of the preview) */
	set_rectangle2d(&box, card.x1 - 12, card.y0, panel->x0 + (card.y0 == panel->y0 ? 12 : 2), card.y0 + 12);
	set_rectangle2d(&source, 12, 0, 12 + box.x1 - box.x0, 12);
	ui_widget_port_draw_panel_section(bitmap, &box, &source);
	set_rectangle2d(&box, card.x1 - 12, card.y1 - 12, panel->x0 + (card.y1 == panel->y1 ? 12 : 2), card.y1);
	set_rectangle2d(&source, 12, 323, 12 + box.x1 - box.x0, 335);
	ui_widget_port_draw_panel_section(bitmap, &box, &source);
	set_rectangle2d(&box, card.x1 - 4, card.y0 + 12, panel->x0 + 2, card.y1 - 12);
	set_rectangle2d(&source, 12, 12, 12 + box.x1 - box.x0, 12 + box.y1 - box.y0);
	ui_widget_port_draw_panel_section(bitmap, &box, &source);
}

static void vote_line(rectangle2d const *panel, short top, wchar_t const *text, boolean large)
{
	rectangle2d line;

	set_rectangle2d(&line, panel->x0 + 10, panel->y0 + top, panel->x1 - 10, panel->y0 + top + (large ? 26 : 20));
	menu_panel_text(&line, text, large, TRUE, large ? 0.98f : 1.0f, MENU_BLUE);
}

void menu_map_vote_details(rectangle2d const *bounds, struct network_map_vote_status const *status,
	short focused, short port)
{
	wchar_t name[64], gametype[NETWORK_MAP_VOTE_GAMETYPE_SIZE], tally[48], timer[32];
	short choice = focused != NONE ? focused : status->chosen != NONE ? status->chosen : 0;
	short votes = status->votes[choice];
	rectangle2d prompt, picture;
	boolean change = status->chosen != NONE && status->chosen != choice;

	menu_panel_draw(bounds);
	vote_join_panels(bounds, status->count, focused);
	set_rectangle2d(&picture, bounds->x0 + 40, bounds->y0 + 13, bounds->x0 + 179, bounds->y0 + 126);
	menu_map_thumbnail(status->map_names[choice], &picture);
	menus_map_display_name(status->map_names[choice], name, NUMBEROF(name));
	vote_gametype(status->gametypes[choice], FALSE, gametype);
	vote_line(bounds, 128, name, TRUE);
	vote_line(bounds, 155, gametype, FALSE);
	usnprintf(tally, NUMBEROF(tally) - 1, L"%d %s%s", votes, vote_label(votes),
		status->winner == NONE && status->chosen == choice ? L" \x00B7 Your vote" : L"");
	if (status->winner == NONE)
	{
		usnprintf(timer, NUMBEROF(timer) - 1, L"%d s left", status->seconds_left);
		vote_line(bounds, 184, tally, FALSE);
		vote_line(bounds, 207, timer, FALSE);
		set_rectangle2d(&prompt, bounds->x0 + 10, bounds->y0 + 253, bounds->x1 - 10, bounds->y0 + 279);
		menu_panel_prompt(&prompt, 0, port, L"Press", change ? L"to change vote" : L"to vote", FALSE);
	}
	else
	{
		vote_line(bounds, 184, L"Next game:", FALSE);
		vote_line(bounds, 207, name, FALSE);
		vote_line(bounds, 256, tally, FALSE);
	}
}
