/*
MENU_COMMUNITY_MAPS.C

The Community Maps tab has its own selection and dialogs. Its only source
in the game is the local CE menu. No operation here writes a map or opens
a connection.
*/

#include "cseries.h"
#include "community_maps.h"
#include "menu_community_maps.h"
#include "menu_mods.h"
#include "menu_button_glyphs.h"
#include "menu_map_selection.h"
#include "menu_map_vote.h"
#include "custom_edition_maps.h"
#include "custom_edition_cache.h"
#include "../src/p2p.h"
#include "input/input.h"
#include "interface/ui_widget.h"
#include "cutscene/cinematics.h"
#include "rasterizer/rasterizer.h"
#include "text/unicode.h"
#include <stdio.h>
#include <string.h>

#define MAP_BLUE 0xFF2896FFUL
#define MAP_LIGHT 0xFFBDDFFFUL
#define MAP_GREEN 0xFF90FF70UL

enum { BROWSE, SEARCH, FILTERS, DETAILS, DOWNLOAD, MANAGE };
enum { SOURCE, SHOW, SORT, DEFAULTS, APPLY, CANCEL };
enum { PREVIOUS_PAGE = -1, NEXT_PAGE = -2, RESET_FILTERS = -3 };

static struct
{
	boolean opened, failed;
	struct community_catalogue catalogue;
	struct community_filter filter, draft;
	short dialog, option;
	char destination[CUSTOM_EDITION_FOLDER_SIZE];
	/* Rows and dialog choices are not buttons on the underlying Mods list. */
	short targets;
	struct
	{
		rectangle2d box;
		short action;
	} target[16];
} browser;

/* Use the actual winning copy, including its folder and CE display index.
Never associate a repository entry with that copy by title or filename. */
static boolean local_catalogue(struct community_catalogue *catalogue)
{
	short campaign, index;
	long count;

	custom_edition_maps_browse();
	count = custom_edition_maps_count(FALSE);
	count += custom_edition_maps_count(TRUE);
	if (!community_catalogue_create(catalogue, count))
		return FALSE;
	for (campaign = 0; campaign < 2; campaign++)
	{
		short maps = custom_edition_maps_count(campaign);

		for (index = 0; index < maps; index++)
		{
			short frame = custom_edition_maps_display_index_of(campaign, index);
			struct community_map entry = { 0 };
			boolean install;

			if (frame == NONE || custom_edition_maps_stock(frame) || custom_edition_maps_sidecar_only(frame))
				continue;
			install = custom_edition_maps_location(frame, entry.folder, &entry.bytes);
			entry.source = install ? community_source(catalogue, "ce", L"Halo Custom Edition") :
				community_source(catalogue, "local", L"Local files");
			if (install)
				strcpy(entry.folder, "Halo Custom Edition");
			entry.id = custom_edition_maps_level_name(frame);
			entry.name = custom_edition_maps_name(frame);
			entry.description = custom_edition_maps_description(frame);
			entry.campaign = campaign;
			entry.installed = TRUE;
			entry.picture = frame;
			if (!community_add(catalogue, &entry))
			{
				community_catalogue_free(catalogue);
				return FALSE;
			}
		}
	}
	return TRUE;
}

void menu_community_reset(void)
{
	if (browser.dialog == SEARCH)
		mods_search_end(FALSE);
	community_catalogue_free(&browser.catalogue);
	memset(&browser, 0, sizeof(browser));
}

static void refilter(void)
{
	browser.targets = 0;
	community_filter_apply(&browser.catalogue, &browser.filter);
}

void menu_community_query(char const *text)
{
	char *query = browser.filter.query;
	size_t length;

	while (*text == ' ')
		text++;
	snprintf(query, sizeof(browser.filter.query), "%s", text);
	length = strlen(query);
	while (length && query[length - 1] == ' ')
		query[--length] = 0;
	refilter();
}

void menu_community_open(void)
{
	if (!browser.opened)
	{
		browser.opened = TRUE;
		browser.failed = !local_catalogue(&browser.catalogue);
		strcpy(browser.destination, "Community");
		refilter();
	}
}

boolean menu_community_dialog(void)
{
	return browser.dialog != BROWSE;
}

short menu_community_category(void)
{
	return browser.filter.category;
}

static void dialog(short kind)
{
	browser.dialog = kind;
	browser.option = kind == FILTERS ? APPLY : 0;
	browser.targets = 0;
}

/* Offer only the local root, Community and folders already known to CE.
A catalogue cannot choose a directory on the player's machine. */
static void change_destination(short direction)
{
	const struct custom_edition_folders *folders = custom_edition_map_folders();
	char const *next = NULL, *wrap = NULL;
	int i;

	for (i = -2; i < folders->count; i++)
	{
		char const *name = i == -2 ? "" : i == -1 ? "Community" : folders->maps[i].folder;

		if (!wrap || direction * strcmp(name, wrap) < 0)
			wrap = name;
		if (direction * strcmp(name, browser.destination) > 0 && (!next || direction * strcmp(name, next) < 0))
			next = name;
	}
	strcpy(browser.destination, next ? next : wrap);
}

static void filter_option(short option, short step)
{
	struct community_filter *filter = &browser.draft;
	short count = browser.catalogue.source_count + 1;

	switch (option)
	{
	case SOURCE:
		filter->source = (filter->source + count + step) % count;
		break;
	case SHOW:
		filter->show = (filter->show + 3 + step) % 3;
		break;
	case SORT:
		filter->sort = (filter->sort + 3 + step) % 3;
		break;
	case DEFAULTS:
		filter->source = filter->show = filter->sort = 0;
		break;
	case APPLY:
		browser.filter = *filter;
		refilter();
		dialog(BROWSE);
		break;
	case CANCEL:
		dialog(BROWSE);
		break;
	}
}

static void dialog_button(short button)
{
	boolean confirm = button == _gamepad_analog_button_a || button == _gamepad_binary_button_start;
	boolean back = button == _gamepad_analog_button_b || button == _gamepad_binary_button_back;
	short step = button == _gamepad_binary_button_dpad_left || button == _gamepad_binary_button_dpad_up ? -1 : 1;
	boolean horizontal = button == _gamepad_binary_button_dpad_left || button == _gamepad_binary_button_dpad_right;
	boolean vertical = button == _gamepad_binary_button_dpad_up || button == _gamepad_binary_button_dpad_down;

	if (browser.dialog == SEARCH)
	{
		if (confirm || back)
		{
			mods_search_end(confirm);
			dialog(BROWSE);
		}
	}
	else if (back)
		dialog(BROWSE);
	else if (browser.dialog == FILTERS)
	{
		if (vertical)
		{
			if (browser.option >= DEFAULTS)
				browser.option = step < 0 ? SORT : SOURCE;
			else if (browser.option + step < SOURCE || browser.option + step > SORT)
				browser.option = APPLY;
			else
				browser.option += step;
		}
		else if (horizontal && browser.option >= DEFAULTS)
			browser.option = DEFAULTS + (browser.option - DEFAULTS + step + 3) % 3;
		else if (horizontal || confirm)
			filter_option(browser.option, horizontal ? step : 1);
	}
	else if (browser.dialog == DOWNLOAD && (horizontal || vertical))
		change_destination(step);
	else if (confirm)
		dialog(BROWSE);
}

static void move_selection(long step, boolean page, boolean wrap)
{
	community_move(&browser.catalogue, step, menu_map_selection_rows(), page, wrap);
}

boolean menu_community_scroll(short steps)
{
	if (!menu_community_dialog())
		move_selection(-(long)steps, FALSE, FALSE);
	return TRUE;
}

static void reset_filters(void)
{
	memset(&browser.filter, 0, sizeof(browser.filter));
	refilter();
}

static void choose_map(void)
{
	struct community_map const *entry = community_selected(&browser.catalogue);

	if (entry)
		dialog(entry->installed ? MANAGE : DOWNLOAD);
	else if (browser.catalogue.count)
		reset_filters();
}

/* Only Back and the bumpers may return control to the tab bar. */
boolean menu_community_button(short button)
{
	struct community_filter *filter = &browser.filter;

	if (menu_community_dialog())
	{
		dialog_button(button);
		return TRUE;
	}
	switch (button)
	{
	case _gamepad_analog_button_b:
	case _gamepad_binary_button_back:
	case _gamepad_analog_button_black:
	case _gamepad_analog_button_white:
		return FALSE;
	case _gamepad_analog_button_left_trigger:
	case _gamepad_analog_button_right_trigger:
		filter->category = (filter->category + (button == _gamepad_analog_button_left_trigger ? 2 : 1)) % 3;
		refilter();
		break;
	case _gamepad_binary_button_dpad_up:
	case _gamepad_binary_button_dpad_down:
		move_selection(button == _gamepad_binary_button_dpad_up ? -1 : 1, FALSE, TRUE);
		break;
	case _gamepad_binary_button_dpad_left:
	case _gamepad_binary_button_dpad_right:
		move_selection(button == _gamepad_binary_button_dpad_left ? -1 : 1, !menu_xbox_selection(), TRUE);
		break;
	case _gamepad_analog_button_x:
		browser.draft = *filter;
		dialog(FILTERS);
		break;
	case _gamepad_analog_button_y:
		if (*filter->query)
		{
			filter->query[0] = 0;
			refilter();
		}
		else
			dialog(SEARCH);
		break;
	case _gamepad_analog_button_a:
		choose_map();
		break;
	case _gamepad_binary_button_start:
		if (community_selected(&browser.catalogue))
			dialog(DETAILS);
		break;
	}
	return TRUE;
}

static void note_choice(rectangle2d box, point2d offset, short action)
{
	if (browser.targets < NUMBEROF(browser.target))
	{
		offset_rectangle2d(&box, -offset.x, -offset.y);
		browser.target[browser.targets].box = box;
		browser.target[browser.targets++].action = action;
	}
}

boolean menu_community_click(short x, short y)
{
	short i;

	for (i = 0; i < browser.targets; i++)
	{
		rectangle2d box = browser.target[i].box;
		short action = browser.target[i].action;

		if (x < box.x0 || x >= box.x1 || y < box.y0 || y >= box.y1)
			continue;
		if (browser.dialog == FILTERS)
		{
			browser.option = action;
			filter_option(action, 1);
		}
		else if (browser.dialog == DOWNLOAD)
			change_destination(1);
		else if (action == PREVIOUS_PAGE || action == NEXT_PAGE)
			move_selection(action == PREVIOUS_PAGE ? -1 : 1, TRUE, TRUE);
		else if (action == RESET_FILTERS)
			reset_filters();
		else if (action == browser.catalogue.chosen)
			choose_map();
		else if (action >= 0 && action < browser.catalogue.matches)
			browser.catalogue.chosen = action;
		return TRUE;
	}
	return FALSE;
}

/* ---------- list, cards and details */

static void picture(struct community_map const *map, rectangle2d box, short style, rectangle2d const *join)
{
	rectangle2d source = { 0 };
	struct bitmap_data *bitmap = menu_map_picture(map->picture, &source);

	menu_panel_picture(bitmap, source, &box, style, join ? join->y0 : 0, join ? join->y1 : 0);
	menu_panel_map_glyph(box, P2P_MAP_CE, 0xFFFFFFFF, TRUE);
}

static void size_text(struct community_map const *map, wchar_t *size)
{
	char text[32];
	unsigned long tenths = map->bytes / 100000 + (map->bytes % 100000 >= 50000);

	if (!map->bytes)
		strcpy(text, "Unknown");
	else if (!tenths)
		strcpy(text, "<0.1 MB");
	else
		snprintf(text, sizeof(text), "%lu.%lu MB", tenths / 10, tenths % 10);
	mods_wide_text(text, size, 32);
}

static void state_text(struct community_map const *map, rectangle2d box, boolean card)
{
	wchar_t size[32];
	short alignment = card ? MENU_PANEL_LEFT : MENU_PANEL_RIGHT;

	if (map->installed)
	{
		/* (the menu font has no check mark) */
		short left = card ? box.x0 : box.x1 - menu_panel_width(L"Installed", FALSE, 0.94f) - 17;
		short middle = (box.y0 + box.y1) / 2;
		short i;
		rectangle2d pixel;

		for (i = 0; i < 10; i++)
		{
			short y = middle + (i < 3 ? i : 6 - i);

			set_rectangle2d(&pixel, left + i, y, left + i + 2, y + 2);
			draw_quad(&pixel, MAP_GREEN);
		}
		if (card)
			box.x0 += 17;
		menu_panel_label(&box, L"Installed", FALSE, alignment, 0.94f, MAP_GREEN);
	}
	else
	{
		size_text(map, size);
		menu_panel_label(&box, size, FALSE, alignment, 0.94f, MAP_LIGHT);
	}
}

static void byline(struct community_map const *map, wchar_t *author, short length)
{
	author[0] = 0;
	if (!map->author || !*map->author)
		return;
	ustrcpy(author, L"by ");
	ustrncpy(author + 3, map->author, length - 4);
	author[length - 1] = 0;
}

static void map_facts(struct community_map const *map, rectangle2d panel)
{
	wchar_t last[68];
	wchar_t const *names[] = { L"Category", map->campaign || !map->players ? L"Game" : L"Players",
		L"Source", map->installed ? L"Installed in" : L"Download" };
	wchar_t const *values[] = { map->campaign ? L"Campaign" : L"Multiplayer",
		map->campaign || !map->players ? L"Custom Edition" : map->players,
		browser.catalogue.sources[map->source].name, last };

	if (map->installed)
		mods_wide_text(*map->folder ? map->folder : "custom_maps", last, NUMBEROF(last));
	else
		size_text(map, last);
	mods_panel_facts(panel, names, values);
}

static void map_preview(struct community_map const *map, rectangle2d panel, rectangle2d const *join)
{
	short style;
	wchar_t author[132];
	rectangle2d box = mods_preview_bounds(panel, &style);

	picture(map, box, style, join);
	byline(map, author, NUMBEROF(author));
	mods_preview_text(panel, style, map->name, author, map->description, FALSE);
	map_facts(map, panel);
}

static void map_card(struct community_map const *map, rectangle2d box, boolean selected)
{
	short x = box.x0, y = box.y0;
	wchar_t title[128], author[132];
	wchar_t const *rest;
	boolean paragraph;
	rectangle2d part;

	set_rectangle2d(&part, x + 2, y + 2, box.x1 - 2, y + 140);
	picture(map, part, MENU_THUMBNAIL_TILE, NULL);
	rest = selection_line(map->name, title, TRUE, 138, 0.98f, &paragraph);
	set_rectangle2d(&part, x + 10, y + 126, box.x1 - 9, y + 146);
	menu_panel_name(&part, title, MENU_PANEL_LEFT, 0.98f, MAP_BLUE, TRUE, selected);
	offset_rectangle2d(&part, 0, 19);
	menu_panel_name(&part, rest, MENU_PANEL_LEFT, 0.98f, MAP_BLUE, TRUE, selected);
	offset_rectangle2d(&part, 0, 23);
	byline(map, author, NUMBEROF(author));
	menu_panel_text(&part, author, FALSE, FALSE, 0.88f, MAP_LIGHT);
	part.y0 = y + 195;
	part.y1 = part.y0 + 16;
	mods_lines(part, map->description, 4, selected ? MAP_LIGHT : 0xFF58B8FF, FALSE);
	part.y0 = y + 270;
	part.y1 = part.y0 + 18;
	menu_panel_text(&part, browser.catalogue.sources[map->source].name, FALSE, FALSE, 0.9f, MAP_LIGHT);
	offset_rectangle2d(&part, 0, 19);
	state_text(map, part, TRUE);
}

static void map_row(struct community_map const *map, rectangle2d box, boolean strip, boolean selected)
{
	short x = box.x0, middle = (box.y0 + box.y1) / 2;
	rectangle2d part;

	if (strip)
	{
		boolean author = map->author && *map->author;
		boolean wrap = menu_panel_width(map->name, TRUE, 0.77f) > 189;

		set_rectangle2d(&part, x + 2, box.y0 + 2, x + 94, box.y1 - 2);
		picture(map, part, MENU_THUMBNAIL_ROW, NULL);
		set_rectangle2d(&part, x + 94, middle - 10, x + 283, middle + 10);
		if (author)
			offset_rectangle2d(&part, 0, -9);
		if (wrap)
		{
			boolean paragraph;
			wchar_t title[128];
			wchar_t const *rest = selection_line(map->name, title, TRUE, 189, 0.65f, &paragraph);

			if (*rest)
			{
				offset_rectangle2d(&part, 0, -6);
				menu_panel_name(&part, title, MENU_PANEL_LEFT, 0.65f, 0xFF58B8FF, FALSE, selected);
				offset_rectangle2d(&part, 0, 13);
				menu_panel_name(&part, rest, MENU_PANEL_LEFT, 0.65f, 0xFF58B8FF, FALSE, selected);
			}
			else
				menu_panel_name(&part, map->name, MENU_PANEL_LEFT, 0.73f, 0xFF58B8FF, FALSE, selected);
		}
		else
			menu_panel_name(&part, map->name, MENU_PANEL_LEFT, 0.77f, 0xFF58B8FF, FALSE, selected);
		if (author)
		{
			offset_rectangle2d(&part, 0, wrap ? 15 : 18);
			menu_panel_text(&part, map->author, FALSE, FALSE, 0.84f, MAP_LIGHT);
		}
	}
	else
	{
		set_rectangle2d(&part, x + 6, box.y0, x + 34, box.y1);
		menu_panel_text(&part, L"CE", TRUE, TRUE, 0.56f, 0xFF78BFFF);
		set_rectangle2d(&part, x + 75, box.y0, x + 298, box.y1);
		menu_panel_name(&part, map->name, MENU_PANEL_CENTER, 0.93f, MAP_BLUE, FALSE, selected);
	}
	set_rectangle2d(&part, x + 304, box.y0, x + 364, box.y1);
	state_text(map, part, FALSE);
}

static rectangle2d row_bounds(short row, short rows, point2d offset)
{
	short top, height;
	rectangle2d box;

	if (menu_xbox_selection())
	{
		menu_map_selection_bounds(TRUE, FALSE, row, &box);
		offset_rectangle2d(&box, offset.x, offset.y);
		return box;
	}
	top = rows == 5 ? 108 : 110;
	height = rows == 5 ? 52 : 25;
	top += (row * (394 - top - height) + (rows - 1) / 2) / (rows - 1);
	return mods_box(0, top, 373, top + height, offset);
}

static void map_list(point2d offset)
{
	struct community_catalogue const *catalogue = &browser.catalogue;
	short rows = menu_map_selection_rows();
	short first = community_first(catalogue, rows);
	short count = MIN(rows, catalogue->matches - first);
	rectangle2d panel = mods_box(387, 86, 640, 394, offset);
	rectangle2d arrows[2];
	short i;

	if (catalogue->matches > rows)
	{
		for (i = 0; i < 2; i++)
		{
			rectangle2d box;

			if (menu_xbox_selection())
			{
				menu_selection_arrow_bounds(i, &arrows[i]);
				offset_rectangle2d(&arrows[i], 0, -19);
				box = arrows[i];
				offset_rectangle2d(&box, offset.x, offset.y);
			}
			else
			{
				struct bitmap_data *arrow = menu_panel_bitmap(i ? "pc\\bitmaps\\arrow_sm_right" :
					"pc\\bitmaps\\arrow_sm_left", 0);
				rectangle2d source, glyph;
				short x = 576 + i * 35;

				box = mods_box(x, 448, x + 31, 476, offset);
				glyph = box;
				inset_rectangle2d(&glyph, 11, 8);
				set_rectangle2d(&source, 0, 0, 6, 11);
				if (arrow)
					draw_bitmap_in_rect(arrow, &glyph, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
			}
			note_choice(box, offset, i ? NEXT_PAGE : PREVIOUS_PAGE);
		}
	}
	if (menu_xbox_selection())
		menu_selection_cards(catalogue->chosen - first, offset, count, catalogue->matches > rows ? arrows : NULL);
	else
		menu_panel_draw(&panel);
	for (i = 0; i < count; i++)
	{
		struct community_map const *map = catalogue->results[first + i];
		boolean selected = first + i == catalogue->chosen;
		rectangle2d box = row_bounds(i, rows, offset);

		note_choice(box, offset, first + i);
		if (menu_xbox_selection())
			map_card(map, box, selected);
		else
		{
			if (selected || rows == 5)
				menu_panel_draw(&box);
			if (selected)
			{
				menu_panel_join(&panel, box);
				map_preview(map, panel, &box);
			}
			map_row(map, box, rows == 5, selected);
		}
	}
}

static void action_button(struct widget_instance *list, rectangle2d box, short button, wchar_t const *label,
	boolean focused, boolean enabled)
{
	if (enabled)
		ui_widget_port_button_target(list, &box, button);
	mods_panel_button(box, label, focused, enabled);
}

static void footer(struct widget_instance *list, point2d offset, short port)
{
	static short const left[] = { 0, 125, 399, 524 };
	static short const edges[] = { 74, 196, 315, 469, 566 };
	static short const buttons[] = { _gamepad_analog_button_x, _gamepad_analog_button_y,
		_gamepad_analog_button_a, _gamepad_analog_button_b };
	struct community_map const *map = community_selected(&browser.catalogue);
	struct community_filter const *filter = &browser.filter;
	boolean filtered = filter->source || filter->show || filter->sort;
	boolean cards = menu_xbox_selection();
	wchar_t const *labels[] = { filtered ? L"FILTERS *" : L"FILTERS", *filter->query ? L"CLEAR" : L"SEARCH",
		!map && browser.catalogue.count ? L"RESET" : map && map->installed ? L"MANAGE" : L"DOWNLOAD", L"BACK" };
	rectangle2d box;
	short i;

	if (*filter->query)
	{
		wchar_t text[COMMUNITY_QUERY_LENGTH + 2];

		mods_wide_text(filter->query, text, NUMBEROF(text));
		box = cards ? mods_box(360, 450, 467, 475, offset) : mods_box(0, 449, 520, 475, offset);
		menu_panel_text(&box, text, FALSE, cards, 0.92f, MAP_LIGHT);
	}
	for (i = 0; i < 4; i++)
	{
		boolean enabled = i != 2 || browser.catalogue.count > 0;

		if (cards)
		{
			box = mods_box(edges[i], 412, edges[i + 1], 443, offset);
			if (enabled)
				ui_widget_port_button_target(list, &box, buttons[i]);
			inset_rectangle2d(&box, 3, 0);
			menu_xbox_prompt(box, buttons[i], port, labels[i], FALSE, enabled ? 1.0f : 0.42f, MENU_PANEL_CENTER);
		}
		else
		{
			short x = left[i < 2 ? 1 - i : i];

			box = mods_box(x, 415, x + 116, 440, offset);
			action_button(list, box, buttons[i], labels[i], i == 2, enabled);
		}
	}
	if (cards)
	{
		box = mods_box(471, 450, 580, 475, offset);
		action_button(list, box, _gamepad_binary_button_start, L"DETAILS", FALSE, map != NULL);
	}
}

static void no_maps(point2d offset)
{
	rectangle2d box = mods_box(35, 185, 605, 218, offset);
	boolean empty = !browser.catalogue.count;

	menu_panel_name(&box, browser.failed ? L"Cannot open the map list" : empty ? L"No community maps available" :
		L"No maps found", MENU_PANEL_CENTER, 1.0f, MAP_BLUE, FALSE, FALSE);
	offset_rectangle2d(&box, 0, 30);
	menu_panel_text(&box, !halo_custom_edition_tag_cache() ? L"Enable Custom Edition to browse installed maps." :
		empty ? L"Offline. Only installed Custom Edition maps are shown." :
		L"Try a different name or reset the filters.", FALSE, TRUE, 1.0f, MAP_LIGHT);
	if (!empty)
	{
		box = mods_box(246, 260, 394, 285, offset);
		note_choice(box, offset, RESET_FILTERS);
		mods_panel_button(box, L"RESET FILTERS", TRUE, TRUE);
	}
}

/* ---------- dialogs */

static void option_row(point2d offset, short y, short option, wchar_t const *name, wchar_t const *value)
{
	boolean selected = browser.option == option;
	rectangle2d box = mods_box(166, y, 474, y + 31, offset);

	note_choice(box, offset, option);
	if (selected)
		menu_panel_draw(&box);
	box.x0 += 10;
	box.x1 = box.x0 + 82;
	menu_panel_text(&box, name, FALSE, FALSE, 0.94f, MAP_LIGHT);
	box.x0 = box.x1;
	box.x1 = offset.x + 449;
	menu_panel_name(&box, value, MENU_PANEL_RIGHT, 0.78f, MAP_BLUE, FALSE, selected);
	box.x0 = box.x1;
	box.x1 += 20;
	menu_panel_text(&box, L">", FALSE, TRUE, 1.0f, MAP_LIGHT);
}

static void filters_dialog(point2d offset)
{
	static wchar_t const *const states[] = { L"All maps", L"Available", L"Installed" };
	static wchar_t const *const sorts[] = { L"Featured", L"Name", L"Smallest first" };
	static wchar_t const *const actions[] = { L"RESET", L"OK", L"CANCEL" };
	struct community_filter const *draft = &browser.draft;
	short i;

	option_row(offset, 180, SOURCE, L"Source", draft->source ? browser.catalogue.sources[draft->source].name : L"All sources");
	option_row(offset, 216, SHOW, L"Show", states[draft->show]);
	option_row(offset, 252, SORT, L"Sort by", sorts[draft->sort]);
	for (i = 0; i < 3; i++)
	{
		rectangle2d box = mods_box(166 + i * 105, 313, 264 + i * 105, 338, offset);

		note_choice(box, offset, DEFAULTS + i);
		mods_panel_button(box, actions[i], browser.option == DEFAULTS + i, TRUE);
	}
}

static void search_dialog(struct widget_instance *list, point2d offset)
{
	char const *value = mods_search_field(list, browser.filter.query, COMMUNITY_QUERY_LENGTH);
	wchar_t text[COMMUNITY_QUERY_LENGTH + 3];
	rectangle2d box = mods_box(166, 187, 474, 210, offset);

	menu_panel_text(&box, L"Map name or author", FALSE, TRUE, 1.0f, MAP_LIGHT);
	box = mods_box(166, 222, 474, 263, offset);
	menu_panel_draw(&box);
	mods_wide_text(value, text, NUMBEROF(text));
	ustrcat(text, L"_");
	inset_rectangle2d(&box, 10, 0);
	menu_panel_text(&box, text, FALSE, FALSE, 1.0f, 0xFFFFFFFF);
	box = mods_box(190, 313, 306, 338, offset);
	action_button(list, box, _gamepad_analog_button_a, L"SEARCH", TRUE, TRUE);
	offset_rectangle2d(&box, 144, 0);
	action_button(list, box, _gamepad_analog_button_b, L"CANCEL", FALSE, TRUE);
}

static void map_dialog(struct widget_instance *list, point2d offset, struct community_map const *map)
{
	rectangle2d box = mods_box(166, 167, 474, 194, offset);
	wchar_t size[32];
	wchar_t folder[90];
	char path[88];

	menu_panel_name(&box, map->name, MENU_PANEL_CENTER, 0.96f, MAP_BLUE, FALSE, FALSE);
	offset_rectangle2d(&box, 0, 29);
	menu_panel_text(&box, browser.catalogue.sources[map->source].name, FALSE, TRUE, 0.95f, MAP_LIGHT);
	size_text(map, size);
	offset_rectangle2d(&box, 0, 22);
	if (map->version && *map->version)
	{
		snprintf(path, sizeof(path), "Version %s", map->version);
		mods_wide_text(path, folder, NUMBEROF(folder));
		box.x1 -= 103;
		menu_panel_text(&box, folder, FALSE, FALSE, 0.94f, MAP_LIGHT);
		box.x0 = box.x1;
		box.x1 += 103;
		menu_panel_label(&box, size, FALSE, MENU_PANEL_RIGHT, 0.94f, MAP_LIGHT);
	}
	else
		menu_panel_text(&box, size, FALSE, TRUE, 0.94f, MAP_LIGHT);
	if (map->installed)
	{
		mods_wide_text(*map->folder ? map->folder : "custom_maps", folder, NUMBEROF(folder));
		box = mods_box(166, 245, 474, 276, offset);
		menu_panel_text(&box, L"Installed in", FALSE, FALSE, 0.9f, MAP_LIGHT);
		box.x0 += 90;
		menu_panel_label(&box, folder, FALSE, MENU_PANEL_RIGHT, 0.98f, 0xFFFFFFFF);
	}
	else
	{
		snprintf(path, sizeof(path), "custom_maps%s%s", browser.destination[0] ? " / " : "", browser.destination);
		mods_wide_text(path, folder, NUMBEROF(folder));
		option_row(offset, 245, 0, L"Save to", folder);
	}
	box = mods_box(161, 279, 479, 300, offset);
	menu_panel_text(&box, map->installed ? L"Offline. You can only view installed maps." :
		L"Offline. Downloads are unavailable.", FALSE, TRUE, 0.92f, MAP_LIGHT);
	box = mods_box(262, 313, 378, 338, offset);
	action_button(list, box, _gamepad_analog_button_b, L"BACK", TRUE, TRUE);
}

void menu_community_draw(struct widget_instance *list, point2d offset, short port)
{
	static wchar_t const *const titles[] = { L"", L"SEARCH COMMUNITY MAPS", L"FILTERS", L"DETAILS",
		L"DOWNLOAD MAP", L"MANAGE MAP" };
	struct community_map const *map = community_selected(&browser.catalogue);
	rectangle2d box;

	browser.targets = 0;
	if (!menu_community_dialog())
	{
		if (map)
			map_list(offset);
		else
			no_maps(offset);
		footer(list, offset, port);
		return;
	}
	if (browser.dialog == DETAILS && map)
	{
		box = mods_box(170, 86, 470, 394, offset);
		menu_panel_draw(&box);
		map_preview(map, box, NULL);
		box = mods_box(456, 415, 584, 440, offset);
		action_button(list, box, _gamepad_analog_button_b, L"BACK", TRUE, TRUE);
		return;
	}
	box = mods_box(146, 119, 494, 357, offset);
	menu_panel_draw(&box);
	box = mods_box(158, 134, 482, 162, offset);
	menu_panel_name(&box, titles[browser.dialog], MENU_PANEL_CENTER, 0.95f, MAP_BLUE, FALSE, FALSE);
	if (browser.dialog == FILTERS)
		filters_dialog(offset);
	else if (browser.dialog == SEARCH)
		search_dialog(list, offset);
	else if (map)
		map_dialog(list, offset, map);
}
