/*
MENU_LOBBY.C

The lobby's two panels. The menu widgets take input and draw the
buttons. Their coordinates and these are in the same 640 by
480 menu, centred on wider displays.
*/

#include "cseries.h"
#include "menu_lobby.h"
#include "cutscene/cinematics.h"
#include "menu_map_vote.h"
#include "menu_button_glyphs.h"
#include "bitmaps/bitmap_group.h"
#include "interface/ui_widget.h"
#include "game/players.h"
#include "networking/network_game_manager.h"
#include "network_preview.h"
#include "text/unicode.h"
#include "game_modes.h"
#include "network_voice.h"
#include "network_lobby.h"

/* d3d8_gl.c */
float halo_screen_line_scale(void);

#define LOBBY_BLUE 0xFF2896FFUL
#define LOBBY_LIGHT 0xFFB5D9FFUL
#define LOBBY_PALE 0xFF75BBFFUL
#define LOBBY_WHITE 0xFFFFFFFFUL
#define LOBBY_RED_TEAM 0xFFFF7F78UL
#define LOBBY_BLUE_TEAM 0xFF51ADFFUL

static rectangle2d lobby_box(rectangle2d const *screen, short left, short top, short right, short bottom)
{
	rectangle2d box;

	set_rectangle2d(&box, left, top, right, bottom);
	offset_rectangle2d(&box, screen->x0, screen->y0);
	return box;
}

static short lobby_text(rectangle2d const *screen, short left, short right, short middle, wchar_t const *text,
	boolean large, boolean centered, real scale, pixel32 color)
{
	rectangle2d line = lobby_box(screen, left, middle - 11, right, middle + 11);

	return menu_panel_text(&line, text, large, centered, scale, color);
}

static void lobby_fill(rectangle2d const *screen, short left, short top, short right, short bottom, pixel32 color)
{
	rectangle2d box = lobby_box(screen, left, top, right, bottom);

	draw_quad(&box, color);
}

static void lobby_arrow(rectangle2d bounds, boolean right, pixel32 color)
{
	struct bitmap_data *arrow = menu_panel_bitmap(right ? "pc\\bitmaps\\arrow_sm_right" : "pc\\bitmaps\\arrow_sm_left", 0);
	rectangle2d source;

	/* (only the top eleven texels contain the chevron) */
	set_rectangle2d(&source, 0, 0, 6, 11);
	if (arrow)
		draw_bitmap_in_rect(arrow, &bounds, &source, NULL, color, NULL, TRUE);
}

/* alternate heights match the hit rectangles in port_settings.py */
static rectangle2d lobby_row_bounds(rectangle2d const *screen, short row, boolean teams)
{
	short left = row < LOBBY_ROWS ? 22 : 204;
	short top = 118 + (61 * (row % LOBBY_ROWS) + 1) / 2;

	return lobby_box(screen, left, top, left + (teams ? 181 : 363), top + 31 - row % 2);
}

static short lobby_cell(rectangle2d const *row, short left, short right, wchar_t const *text,
	boolean large, boolean centered, real scale, pixel32 color)
{
	rectangle2d cell = *row;

	cell.x0 += left;
	cell.x1 = row->x0 + right;
	return menu_panel_text(&cell, text, large, centered, scale, color);
}

static short lobby_ping(rectangle2d const *row, long ping, boolean teams)
{
	short bar, quality;
	wchar_t text[24];
	short width;
	short end = teams ? 158 : 325;
	real scale = teams ? 0.85f : 0.93f;

	if (ping == NONE)
		ustrncpy(text, L"--", NUMBEROF(text));
	else
		usnprintf(text, NUMBEROF(text), L"%ld ms", ping);
	width = menu_panel_width(text, FALSE, scale);
	width = MIN(width, 45);
	lobby_cell(row, end - width, end, text, FALSE, FALSE, scale, LOBBY_LIGHT);
	if (ping == NONE)
		return end - width;
	quality = ping < 60 ? 4 : ping < 120 ? 3 : ping < 200 ? 2 : 1;
	for (bar = 0; bar < 4; bar++)
	{
		short x = teams ? 162 + bar * 3 : 333 + bar * 4;
		short size = teams ? 2 : 3;
		short bottom = (row->y1 - row->y0 + 13) / 2;
		short top = bottom - 4 - bar * 3;

		lobby_fill(row, x + 1, top + 1, x + size + 1, bottom + 1, 0xFF020910);
		lobby_fill(row, x, top, x + size, bottom, bar < quality ? 0xFF60B4FB : 0xFF24486B);
	}
	return end - width;
}

static void lobby_row(rectangle2d const *screen, struct lobby_view const *view, short row, boolean teams)
{
	struct network_preview const *preview = view->preview;
	short column = row / LOBBY_ROWS;
	short index = view->pages.first[column] + row % LOBBY_ROWS + (column ? view->pages.count[0] : 0);
	struct network_player const *player = preview ? &preview->game.players[index] : view->players[index];
	short machine = player->machine_index;
	rectangle2d bounds = lobby_row_bounds(screen, row, teams);
	short height = bounds.y1 - bounds.y0;
	short width = bounds.x1 - bounds.x0;
	boolean local = machine == view->local_machine;
	boolean host = machine == view->host_machine && player->controller_index == 0;
	boolean focused = row == view->focused;
	boolean muted = !preview && network_voice_machine_muted(machine);
	boolean speaking = preview ? preview->speaking[index] : muted || network_voice_machine_speaking(machine);
	short right, x = 10;
	short gap = teams ? 4 : 8;
	short badge = teams ? 24 : 32;
	short role = teams ? 30 : 38;
	short voice = teams ? 17 : 19;
	real scale = teams ? 0.70f : 0.81f;
	wchar_t name[NUMBEROF(player->name) + 1];

	if (focused)
	{
		draw_gradient_quad(&bounds, 0x781C73C6, 0x78105799, TRUE);
		lobby_fill(&bounds, 0, 0, width, 1, 0x5254B6FF);
	}
	else if (teams)
		draw_gradient_quad(&bounds, column ? 0x1B0066C0 : 0x18AD202B, column ? 0x000066C0 : 0x00AD202B, FALSE);
	lobby_fill(&bounds, 0, height - 1, width, height, focused ? 0x4F278AE3 : 0x3B348BD4);
	right = lobby_ping(&bounds, preview ? preview->ping[index] : network_lobby_ping(machine), teams) - gap;
	right -= (host ? role : 0) + (local ? badge : 0) + (speaking ? voice : 0);
	ustrncpy(name, player->name, NUMBEROF(player->name));
	name[NUMBEROF(player->name)] = 0;
	x += lobby_cell(&bounds, x, right, name, TRUE, FALSE, teams ? 0.78f : 0.92f, focused ? LOBBY_WHITE : LOBBY_LIGHT);
	if (speaking)
	{
		rectangle2d icon = lobby_box(&bounds, x + voice - 14, 8, x + voice, height - 8);

		network_voice_draw_icon(&icon, muted, 1.0f);
		x += voice;
	}
	if (local)
	{
		wchar_t label[8];

		if (view->local_players > 1)
			usnprintf(label, NUMBEROF(label), L"P%d", player->controller_index + 1);
		else
			ustrncpy(label, L"YOU", NUMBEROF(label));
		x += gap + lobby_cell(&bounds, x + gap, x + badge, label, FALSE, FALSE, scale, 0xFFFFDF93);
	}
	if (host)
		lobby_cell(&bounds, x + gap, x + role, L"HOST", FALSE, FALSE, scale, 0xFF79CFFB);
}

/* the tint follows the outer corners but stays square at the team divider */
static void lobby_panel_band(rectangle2d const *screen, short left, short top, short right, short bottom,
	pixel32 color, boolean heading)
{
	static short const inset[] = { 6, 4, 3, 2, 1, 1 };
	short i;

	for (i = 0; i <= NUMBEROF(inset); i++)
	{
		short margin = i < NUMBEROF(inset) ? inset[i] : 0;
		rectangle2d band = lobby_box(screen, left == 204 ? left : left + margin, top,
			right == 203 ? right : right - margin, bottom);

		if (heading)
		{
			if (margin)
				band.y1 = band.y0 + 1;
			draw_gradient_quad(&band, color, color & 0xFFFFFF, FALSE);
			top++;
		}
		else
		{
			if (margin)
				band.y0 = band.y1 - 1;
			draw_quad(&band, color);
			bottom--;
		}
	}
}

static void lobby_heading(rectangle2d const *screen)
{
	lobby_panel_band(screen, 22, 85, 385, 118, 0x550C66AC, TRUE);
	lobby_fill(screen, 22, 117, 385, 118, 0x7575BBFF);
}

static void lobby_team_heading(rectangle2d const *screen, short x, short count, boolean blue)
{
	struct bitmap_data *flag = menu_panel_bitmap("pc\\lobby\\flag", 0);
	rectangle2d box;
	wchar_t text[32];

	lobby_panel_band(screen, x, 85, x + 181, 118, blue ? 0x880066C0 : 0x77AD202B, TRUE);
	lobby_fill(screen, x, 117, x + 181, 118, blue ? 0x9965BAFF : 0x99FF8985);
	box = lobby_box(screen, x + 10, 93, x + 27, 109);
	if (flag)
		draw_bitmap_in_rect(flag, &box, NULL, NULL, blue ? 0xFF65BAFF : 0xFFFF8985, NULL, TRUE);
	usnprintf(text, NUMBEROF(text), blue ? L"BLUE TEAM  %d" : L"RED TEAM  %d", count);
	lobby_text(screen, x + 33, x + 138, 101, text, TRUE, FALSE, 0.81f, blue ? 0xFF8ACFFF : 0xFFFFAAA6);
	lobby_text(screen, x + 144, x + 174, 101, L"PING", FALSE, FALSE, 0.83f, LOBBY_LIGHT);
	if (!count)
		lobby_text(screen, x, x + 181, 240, L"No players", FALSE, TRUE, 0.94f, LOBBY_LIGHT);
}

static void lobby_roster(rectangle2d const *screen, struct lobby_view const *view, boolean teams)
{
	boolean paired = view->pages.paired;
	short column;

	if (teams)
		lobby_fill(screen, 203, 85, 204, paired ? 362 : 394, 0xFF2279BC);
	else
	{
		lobby_heading(screen);
		lobby_text(screen, 32, 196, 100, L"PLAYER", TRUE, FALSE, 0.75f, LOBBY_PALE);
		lobby_text(screen, 336, 374, 100, L"PING", TRUE, FALSE, 0.75f, LOBBY_PALE);
	}
	lobby_panel_band(screen, 22, 362, 385, 394, 0x54002952, FALSE);
	lobby_fill(screen, 22, 362, 385, 363, 0xFF1965A9);
	for (column = 0; column <= teams; column++)
	{
		short first = view->pages.first[column];
		short count = view->pages.count[column];
		short shown = (short)PIN(count - first, 0, LOBBY_ROWS);
		short x = 22 + 182 * column;
		short left = teams && !paired ? x + 26 : 119;
		short right = teams && !paired ? x + 147 : 279;
		short row;
		wchar_t text[32];

		if (teams)
			lobby_team_heading(screen, x, count, column);
		for (row = 0; row < shown; row++)
		{
			short slot = first + row + (column ? view->pages.count[0] : 0);

			if (!view->preview || view->preview->loaded[slot / PREVIEW_ROWS])
				lobby_row(screen, view, column * LOBBY_ROWS + row, teams);
		}
		if (paired)
		{
			if (column)
				continue;
			count = MAX(count, view->pages.count[1]);
			usnprintf(text, NUMBEROF(text), L"PAGE %d / %d", first / LOBBY_ROWS + 1,
				MAX(1, (count + LOBBY_ROWS - 1) / LOBBY_ROWS));
		}
		else if (shown == 1)
			usnprintf(text, NUMBEROF(text), L"%d of %d", first + 1, count);
		else if (shown)
			usnprintf(text, NUMBEROF(text), L"%d\x2013%d of %d", first + 1, first + shown, count);
		else
			ustrncpy(text, L"0 players", NUMBEROF(text));
		lobby_text(screen, left + 13, right - 4, 378, text, FALSE, TRUE, teams ? 0.93f : 1.0f,
			teams ? LOBBY_LIGHT : 0xFF88C9FF);
		if (paired || (!teams && menu_controller_navigation(view->port)))
		{
			menu_controller_page_glyph(TRUE, FALSE, view->port, screen->x0 + left + 4, screen->y0 + 378,
				!first ? 0x54FFFFFF : view->page_focus == 0 ? 0xFFFFFFFF : 0xCFFFFFFF);
			menu_controller_page_glyph(TRUE, TRUE, view->port, screen->x0 + right + 5, screen->y0 + 378,
				first + LOBBY_ROWS >= count ? 0x54FFFFFF : view->page_focus == 1 ? 0xFFFFFFFF : 0xCFFFFFFF);
			continue;
		}
		lobby_arrow(lobby_box(screen, left, 372, left + 9, 384), FALSE,
			first ? view->page_focus == column * 2 ? 0xFFFFFFFF : 0xD0FFFFFF : 0xA0FFFFFF);
		lobby_arrow(lobby_box(screen, right, 372, right + 9, 384), TRUE, first + shown < count ?
			view->page_focus == column * 2 + 1 ? 0xFFFFFFFF : 0xD0FFFFFF : 0xA0FFFFFF);
	}
}

/* the two colours need separate draws but share one centred line */
static void lobby_setting(rectangle2d const *screen, short middle, wchar_t const *label,
	wchar_t const *value, real scale, pixel32 color)
{
	short width = menu_panel_width(label, FALSE, scale);
	short value_width = menu_panel_width(value, FALSE, scale);
	short total = MIN(200, width + 3 + value_width);
	short left = 510 - total / 2;

	lobby_text(screen, left, left + width, middle, label, FALSE, FALSE, scale, color);
	lobby_text(screen, left + width + 3, left + total, middle, value, FALSE, FALSE, scale, (color & 0xFF000000) | 0xC4E2FF);
}

static void lobby_summary_draw(rectangle2d const *screen, struct lobby_view const *view)
{
	struct lobby_summary const *summary = view->summary;
	static wchar_t const *const labels[] = { L"Hosting", L"Players", L"Open slots", L"Machines", L"Joining" };
	wchar_t players[32], slots[16], machines[16];
	wchar_t const *values[] = { view->dedicated ? L"Dedicated server" : L"Peer to peer", players, slots, machines,
		view->open ? L"Open" : L"Closed" };
	short row;

	usnprintf(players, NUMBEROF(players), L"%d / %d", view->count, summary->maximum);
	usnprintf(slots, NUMBEROF(slots), L"%d", MAX(0, summary->maximum - view->count));
	usnprintf(machines, NUMBEROF(machines), L"%d", summary->machines);
	lobby_heading(screen);
	lobby_text(screen, 49, 355, 100, L"SESSION DETAILS", TRUE, FALSE, 0.80f, LOBBY_PALE);
	for (row = 0; row < NUMBEROF(labels); row++)
	{
		short y = 141 + 47 * row;
		short width = menu_panel_width(values[row], TRUE, 0.91f);

		lobby_text(screen, 49, 183, y, labels[row], FALSE, FALSE, 1.07f, LOBBY_LIGHT);
		lobby_text(screen, MAX(184, 368 - width), 368, y, values[row], TRUE, FALSE, 0.91f, LOBBY_WHITE);
		lobby_fill(screen, 22, y + 23, 385, y + 24, 0x663079BC);
	}
	lobby_panel_band(screen, 22, 354, 385, 394, 0x2607569D, FALSE);
	lobby_text(screen, 30, 377, 374, L"The player list appears after you join.", FALSE, TRUE, 0.94f, LOBBY_LIGHT);
}

static void lobby_campaign(rectangle2d const *screen, struct lobby_view const *view)
{
	struct game_variant_options const *options = &view->game->variant_options;
	wchar_t line[64];
	short middle = view->mcc ? 310 : 296;
	short height = view->voting ? 38 : 58;
	short crest_width = view->voting ? 36 : 55;
	short settings = view->mcc ? 357 : 355;
	short mode = view->mcc ? (view->voting ? 258 : 265) : 245;
	short percent, multiplier;
	short width = MIN(128, menu_panel_width(view->difficulty, TRUE, 1.0f));
	short left;
	struct bitmap_data *crest = menu_panel_bitmap("ui\\shell\\main_menu\\difficulty_select\\difficulty_options_small",
		(short)PIN(view->game->difficulty, 0, 3));
	rectangle2d box, source;

	if (view->preview)
	{
		mode = view->mcc ? 248 : 241;
		middle = 286;
		crest_width = 48;
		height = 50;
		settings = 325;
	}
	else if (view->voting)
	{
		middle -= 16;
		settings -= 36;
	}
	lobby_text(screen, 407, 613, mode, L"CO-OP CAMPAIGN", TRUE, TRUE, 0.78f,
		menu_panel_fade(LOBBY_BLUE, view->elapsed > 90 ? view->elapsed - 90 : 0, 440));
	left = 510 - (crest_width + 8 + width) / 2;
	box = lobby_box(screen, left, middle - height / 2, left + crest_width, middle + height / 2);
	set_rectangle2d(&source, 0, 0, 44, 48);
	if (crest)
		draw_bitmap_in_rect(crest, &box, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
	lobby_text(screen, left + crest_width + 8, 610, middle, view->difficulty, TRUE, FALSE, 1.0f, 0xFFF1F6FF);
	lobby_setting(screen, settings, L"FRIENDLY FIRE:", options->friendly_fire == _friendly_fire_off ?
		L"OFF" : L"ON", 0.82f, 0xFF46A6FF);
	if (view->preview)
	{
		percent = view->preview->percent;
		multiplier = view->preview->multiplier;
	}
	else if (!network_lobby_enemies(&percent, &multiplier))
		return;
	if (multiplier)
		usnprintf(line, NUMBEROF(line), L"%dX", multiplier);
	else if (percent)
		usnprintf(line, NUMBEROF(line), L"%d%% PER PLAYER", percent);
	else
		ustrncpy(line, L"OFF", NUMBEROF(line));
	/* (leave both margins clear even at 200% per player) */
	lobby_setting(screen, settings + 18, L"EXTRA ENEMIES:", line, 0.75f, 0xFF46A6FF);
}

static void lobby_rules(rectangle2d const *screen, struct lobby_view const *view, boolean teams)
{
	static wchar_t const *const modes[] = { L"", L"CTF", L"SLAYER", L"ODDBALL", L"KING OF THE HILL", L"RACE" };
	static wchar_t const *const stock_units[] = { L"points", L"captures", L"kills", L"points", L"minutes", L"laps" };
	static wchar_t const *const units[] = { L"POINTS", L"CAPTURES", L"KILLS", L"POINTS", L"MINUTES", L"LAPS" };
	struct game_variant const *variant = &view->game->variant;
	struct game_variant_options const *options = &view->game->variant_options;
	short engine = (short)PIN(variant->game_engine_index, 0, game_engine_race);
	wchar_t const *kind = game_modes_variant_kind_name(variant, options);
	boolean expanded = view->mcc && !teams && !view->voting && !view->preview;
	short y = expanded ? 285 : view->mcc ? 262 : 247;
	short first = expanded ? 319 : view->mcc ? 283 : 275;
	short step = view->preview ? 24 : expanded ? 21 : 20;
	real scale = view->mcc ? 0.93f : 1.0f;
	pixel32 color = view->mcc ? 0xFFADD5FF : 0xFFA2D2FF;
	wchar_t text[64];

	if (!kind)
		kind = teams && engine == game_engine_slayer ? L"TEAM SLAYER" : modes[engine];
	lobby_text(screen, 410, 610, y, kind, TRUE, TRUE, view->mcc ? 0.81f : 0.75f,
		menu_panel_fade(LOBBY_BLUE, view->elapsed > 90 ? view->elapsed - 90 : 0, 440));
	if (teams)
	{
		short red = view->pages.count[0], left, gap, width;
		wchar_t blue[24];


		usnprintf(text, NUMBEROF(text), view->mcc ? L"RED %d" : L"Red %d", red);
		usnprintf(blue, NUMBEROF(blue), view->mcc ? L"BLUE %d" : L"Blue %d", view->count - red);
		gap = view->mcc ? 14 : 8;
		width = menu_panel_width(text, FALSE, scale);
		left = 510 - (width + gap + menu_panel_width(blue, FALSE, scale)) / 2;
		lobby_text(screen, left, left + width, first, text, FALSE, FALSE, scale, LOBBY_RED_TEAM);
		lobby_text(screen, left + width + gap, 610, first, blue, FALSE, FALSE, scale, LOBBY_BLUE_TEAM);
	}
	else
		lobby_text(screen, 410, 610, first, view->mcc ? L"FREE-FOR-ALL" : L"Free-for-all", FALSE, TRUE, scale, color);
	switch (game_modes_variant_mode(variant, options))
	{
	case _game_mode_infection:
		kind = L"INFECT ALL HUMANS";
		break;
	case _game_mode_gun_game:
		kind = L"A KILL WITH EACH WEAPON";
		break;
	case _game_mode_headhunter:
	{
		long target = variant->universal_variant.score_to_win;

		if (target <= 0)
			kind = view->mcc ? L"NO SKULL LIMIT" : L"No skull limit";
		else if (target == 1)
			kind = view->mcc ? L"1 SKULL TO WIN" : L"1 skull to win";
		else
		{
			usnprintf(text, NUMBEROF(text), view->mcc ? L"%ld SKULLS TO WIN" : L"%ld skulls to win", target);
			kind = text;
		}
		break;
	}
	default:
		usnprintf(text, NUMBEROF(text), view->mcc ? L"%ld %s TO WIN" : L"%ld %s to win",
			variant->universal_variant.score_to_win, view->mcc ? units[engine] : stock_units[engine]);
		kind = text;
		break;
	}
	lobby_text(screen, 410, 610, first + step, kind, FALSE, TRUE, scale, color);
	usnprintf(text, NUMBEROF(text), view->mcc ? L"%d MINUTES" : L"%d minutes", options->time_limit);
	lobby_text(screen, 410, 610, first + 2 * step, options->time_limit > 0 ? text :
		view->mcc ? L"NO TIME LIMIT" : L"No time limit", FALSE, TRUE, scale, color);
}

short menu_lobby_action_y(boolean mcc, boolean campaign)
{
	return campaign ? 373 : mcc ? 364 : 352;
}

/* long campaign titles have two lines between the thumbnail and publisher */
static boolean lobby_campaign_title(rectangle2d const *screen, wchar_t const *title, short middle, pixel32 color)
{
	wchar_t first[128];
	short i, split = 0, length = (short)ustrlen(title);

	if (length >= NUMBEROF(first) || menu_panel_width(title, TRUE, 0.80f) <= 155)
		return FALSE;
	for (i = 1; i < length - 1; i++)
		if (title[i] == L' ' && (!split || ABS(i - length / 2) < ABS(split - length / 2)))
			split = i;
	if (!split)
		return FALSE;
	ustrncpy(first, title, split);
	first[split] = 0;
	lobby_text(screen, 414, 606, middle - 8, first, TRUE, TRUE, 0.80f, color);
	lobby_text(screen, 414, 606, middle + 8, title + split + 1, TRUE, TRUE, 0.80f, color);
	return TRUE;
}

static void lobby_map(rectangle2d const *screen, struct lobby_view const *view, boolean teams)
{
	char const *level = view->summary ? view->summary->map : view->game->map.name;
	int format = network_lobby_map_format(level);
	short title = 225;
	boolean original = menu_original_thumbnails();
	rectangle2d box = lobby_box(screen, 440, 96, 580, 210);
	pixel32 color = menu_panel_fade(LOBBY_BLUE, view->elapsed, 440);

	if (view->summary)
		title = 229;
	else if (view->preview && view->cooperative)
	{
		box = lobby_box(screen, 456, 94, 564, 181);
		title = 201;
	}
	else if (view->mcc)
	{
		if (view->cooperative)
		{
			box = lobby_box(screen, 452, 95, 568, 189);
			title = 211;
		}
		else if (teams || view->voting || view->preview)
		{
			box = lobby_box(screen, 452, 100, 568, 194);
			title = original ? 208 : 212;
		}
		else
		{
			box = lobby_box(screen, 444, 110, 576, 217);
			title = original ? 233 : 225;
		}
	}
	if (!original)
		box = lobby_box(screen, 402, 85, 618, 261);
	menu_lobby_thumbnail(MENU_PREVIEW_LOBBY, level, menu_ce_preview_name(level), &box,
		original ? MENU_THUMBNAIL_BORDERED : MENU_THUMBNAIL_PREVIEW);
	menu_panel_map_glyph(box, format, LOBBY_BLUE, TRUE);
	if (view->cooperative)
	{
		if ((!view->mcc && !view->preview && !view->summary) || !lobby_campaign_title(screen, view->map_name, title, color))
			lobby_text(screen, 414, 606, title, view->map_name, TRUE, TRUE, 0.85f, color);
	}
	else
		lobby_text(screen, 408, 612, title, view->map_name, TRUE, TRUE, view->mcc ? 0.94f : 1.04f, color);
	if (view->mcc && view->publisher)
		lobby_setting(screen, title + (view->cooperative || view->summary ? 27 : 22),
			L"PUBLISHER:", view->publisher, 0.89f, menu_panel_fade(0xFF86BCF7, view->elapsed, 440));
	if (view->summary)
		lobby_text(screen, 410, 610, view->publisher ? 283 : 256, view->summary->mode, TRUE, TRUE, 0.81f, color);
}

/* a remote Start Now only requests a shorter countdown, so wait for
the host's time before replacing the waiting line */
static void lobby_start_status(rectangle2d const *screen, struct lobby_view const *view)
{
	wchar_t countdown[32];

	if (view->seconds > 0)
	{
		usnprintf(countdown, NUMBEROF(countdown), L"STARTING IN %d", view->seconds);
		if (view->host)
			lobby_text(screen, 281, 408, 52, countdown, FALSE, TRUE, 0.98f, 0xFFFFDF93);
		else
			lobby_text(screen, 242, 638, 458, countdown, FALSE, TRUE, 1.0f, 0xFFFFDF93);
	}
	else if (!view->host && !view->voting)
		lobby_text(screen, 242, 638, 458, view->dedicated ? L"Waiting for players" : L"Waiting for host",
			FALSE, TRUE, 1.0f, 0xFFAAD7FF);
}

void menu_lobby_draw(rectangle2d const *screen, struct lobby_view const *view)
{
	struct network_game const *game = view->game;
	struct lobby_summary const *summary = view->summary;
	boolean teams = game && !view->cooperative && game->variant.universal_variant.teams;
	short maximum;
	rectangle2d box = lobby_box(screen, 20, 83, 387, 396);
	wchar_t title[NUMBEROF(game->name) + 1];
	wchar_t text[48];

	/* (on a wide screen the server name's backdrop extends past the menu) */
	short extra = (short)halo_screen_ui_offset_current();
	rectangle2d backdrop = lobby_box(screen, 333, 0, 499, 70);

	draw_gradient_quad(&backdrop, 0x00000B22, 0x88000B22, FALSE);
	backdrop = lobby_box(screen, 499, 0, 640, 70);
	draw_gradient_quad(&backdrop, 0x88000B22, 0x99000B22, FALSE);
	if (extra)
		lobby_fill(screen, 640, 0, 640 + extra, 70, 0x99000B22);
	/* (the menu's gradient bitmap ends its dark strip after one row) */
	if (view->host)
		lobby_fill(screen, -extra, 444, 640 + extra, 480, 0xB1000000);
	menu_panel_footer(screen->x0, screen->y0);
	menu_panel_draw(&box);
	box = lobby_box(screen, 400, 83, 620, 396);
	menu_panel_draw(&box);
	if (!game && !summary)
		return;
	maximum = summary ? summary->maximum : game->maximum_players;
	ustrncpy(title, summary ? summary->server : game->name, NUMBEROF(game->name));
	title[NUMBEROF(game->name)] = 0;
	box = lobby_box(screen, 410, 25, 620, 47);
	menu_panel_label(&box, title, TRUE, MENU_PANEL_RIGHT, 0.92f, 0xFFF1F6FF);
	if (view->split_screen)
		usnprintf(text, NUMBEROF(text), L"%d / %d LOCAL PLAYERS", view->local_players, MAXIMUM_LOCAL_PLAYERS);
	else
		usnprintf(text, NUMBEROF(text), L"%d / %d PLAYERS", view->count, maximum);
	box = lobby_box(screen, 410, 44, 620, 64);
	menu_panel_server_text(&box, text, FALSE, 0.92f, 0xFFBEDFFF);
	if (summary)
	{
		lobby_summary_draw(screen, view);
		lobby_map(screen, view, FALSE);
	}
	else
	{
		lobby_roster(screen, view, teams);
		lobby_map(screen, view, teams);
		if (view->cooperative)
			lobby_campaign(screen, view);
		else
			lobby_rules(screen, view, teams);
	}
	if (view->preview || summary)
	{
		wchar_t const *status = view->count >= maximum ? L"Game full" :
			view->open ? L"Game in progress" : L"Unavailable";

		lobby_panel_band(screen, 402, 358, 618, 394, 0x24104D82, FALSE);
		lobby_fill(screen, 402, 358, 618, 359, 0x8A2972AD);
		lobby_text(screen, 410, 610, 376, status, TRUE, TRUE, 0.87f, 0xFFF0F8FF);
		lobby_text(screen, 20, 244, 427, view->dedicated ? L"Dedicated server" : L"P2P game",
			TRUE, FALSE, 0.84f, 0xFFC8E3FC);
		lobby_text(screen, 20, 352, 464, view->profiles, FALSE, FALSE, 0.94f, 0xFFC7E1FB);
		return;
	}
	if (view->voting || teams)
	{
		short y = menu_lobby_action_y(view->mcc, view->cooperative);

		box = lobby_box(screen, 410, y - 17, 610, y + 17);
		if (!menu_xbox_prompts() || !menu_xbox_prompt(box, 2, view->port, view->voting ? L"MAP VOTE" : L"SWITCH TEAM",
			view->action_focused, 1.0f, MENU_PANEL_CENTER))
			menu_panel_prompt(&box, 2, 0, L"", view->voting ? L"MAP VOTE" : L"SWITCH TEAM", view->action_focused);
	}
	lobby_start_status(screen, view);
}

/* ---------- internet server browser */

#define BROWSER_GOLD 0xFFFFDA63UL
#define BROWSER_ICE 0xFFBEDFFFUL

/* shared by the column labels and their sort buttons */
short menu_browser_edge(short column, short margin)
{
	static short const percent[] = { 0, 29, 55, 69, 81, 89, 100 };

	return margin + (short)(((640 - 2 * margin) * percent[column] + 50) / 100);
}

static void browser_heading(rectangle2d const *screen, struct browser_view const *view)
{
	short right = 640 - view->margin;
	wchar_t text[32];
	rectangle2d box = lobby_box(screen, 386, 0, right - 22, 49);
	short width;

	draw_gradient_quad(&box, 0x00000919, 0xD0000919, FALSE);
	box = lobby_box(screen, right - 22, 0, right + 60, 49);
	draw_gradient_quad(&box, 0xD0000919, 0x00000919, FALSE);
	box = lobby_box(screen, 396, 14, right, 31);
	usnprintf(text, NUMBEROF(text), view->count == 1 ? L"%d SERVER" : L"%d SERVERS", view->count);
	menu_panel_server_text(&box, text, TRUE, 0.92f, LOBBY_WHITE);
	if (view->count && !view->games_reporting_bots)
		ustrncpy(text, L"\x2014 BOTS", NUMBEROF(text));
	else
		usnprintf(text, NUMBEROF(text), view->bots == 1 ? L"%ld BOT" : L"%ld BOTS", view->bots);
	box.y0 += 18;
	box.y1 += 18;
	menu_panel_server_text(&box, text, FALSE, 0.89f, 0xFF8ECBFF);
	width = menu_panel_width(text, FALSE, 0.89f);
	right -= width + 9;
	lobby_fill(screen, right, 34, right + 1, 46, 0xC97DBCEF);
	box.x1 = screen->x0 + right - 8;
	if (view->games_reporting_bots < view->count)
	{
		rectangle2d marker = box;

		marker.y1 -= 5;
		menu_panel_server_text(&marker, L"*", FALSE, 0.89f, BROWSER_GOLD);
		box.x1 -= menu_panel_width(L"*", FALSE, 0.89f) + 2;
	}
	usnprintf(text, NUMBEROF(text), view->players == 1 ? L"%ld PLAYER" : L"%ld PLAYERS", view->players);
	menu_panel_server_text(&box, text, FALSE, 0.89f, BROWSER_ICE);
}

static void browser_columns(rectangle2d const *screen, struct browser_view const *view)
{
	static wchar_t const *const titles[] = { L"SERVER NAME", L"MAP", L"GAME", L"PLAYERS", L"BOTS", L"PING" };
	short i, margin = view->margin;

	lobby_panel_band(screen, margin, 65, 640 - margin, menu_browser_row_top(0), 0xA1084173, TRUE);
	for (i = 0; i < NUMBEROF(titles); i++)
	{
		boolean sorted = i == view->sorted;
		short left = menu_browser_edge(i, margin) +
			(i == 0 ? 38 : i == 1 ? MENU_MAP_GLYPH_WIDTH + MENU_MAP_GLYPH_GAP : 0);
		short right = menu_browser_edge(i + 1, margin);
		short width = menu_panel_width(titles[i], TRUE, 0.61f);
		short x = i < 3 ? left : (left + right - width - (sorted ? 10 : 0)) / 2;

		lobby_text(screen, x, right, 78, titles[i], TRUE, FALSE, 0.61f,
			i == view->header_focus ? LOBBY_WHITE : BROWSER_ICE);
		if (sorted)
		{
			short j;

			x += width + 3;
			for (j = 0; j < 4; j++)
			{
				short y = view->ascending ? 79 - j : 76 + j;

				lobby_fill(screen, x + j, y, x + 7 - j, y + 1, 0xFF54B9FF);
			}
		}
	}
}

/* the row and its hit rectangle must round to the same pixel */
short menu_browser_row_top(short index)
{
	return 92 + 251 * index / BROWSER_ROWS;
}

/* at 720p one menu unit spans 1.5 pixels. Draw each shared edge
once, after the highlights, with the same whole number of pixels */
static void browser_dividers(rectangle2d const *screen, struct browser_view const *view)
{
	real scale = halo_screen_line_scale();
	long thickness = scale >= 1.0f ? (long)scale : 1;
	real_rectangle2d line;
	short i;

	line.x0 = screen->x0 + view->margin;
	line.x1 = screen->x0 + 640 - view->margin;
	for (i = 0; i <= BROWSER_ROWS; i++)
	{
		long y = (long)((screen->y0 + menu_browser_row_top(i)) * scale + 0.5f);
		pixel32 color;

		if (i == 0)
			color = 0xAC498AC1;
		else if (i == BROWSER_ROWS)
			color = 0xCC3178AE;
		else if (view->first + i > view->count)
			continue;
		else
			color = i == view->selected || i - 1 == view->selected ? 0x994FA7E8 : 0x38348BD4;
		line.y0 = (y - thickness) / scale;
		line.y1 = y / scale;
		draw_screen_quad(&line, color, color, FALSE);
	}
}

static void browser_map_label(rectangle2d bounds, int format, wchar_t const *text, real scale, pixel32 color)
{
	rectangle2d glyph = bounds;

	glyph.x1 = glyph.x0 + MENU_MAP_GLYPH_WIDTH;
	menu_panel_map_glyph(glyph, format, color, FALSE);
	bounds.x0 = glyph.x1 + MENU_MAP_GLYPH_GAP;
	menu_panel_label(&bounds, text, FALSE, MENU_PANEL_LEFT, scale, color);
}

static void browser_row_draw(rectangle2d const *screen, struct browser_view const *view, short index)
{
	struct browser_row const *row = &view->rows[index];
	short margin = view->margin;
	short top = menu_browser_row_top(index);
	short bottom = menu_browser_row_top(index + 1);
	boolean selected = index == view->selected;
	pixel32 ink = row->grey ? 0xFF8896AA : LOBBY_WHITE;
	pixel32 number = row->grey ? ink : row->bots < 0 ? BROWSER_GOLD : BROWSER_ICE;
	rectangle2d band = lobby_box(screen, margin, top, 640 - margin, bottom);
	wchar_t text[24];
	short i;
	short edges[7];

	for (i = 0; i < NUMBEROF(edges); i++)
		edges[i] = menu_browser_edge(i, margin);
	if (selected)
		draw_gradient_quad(&band, 0xDB124574, 0xD00B3968, TRUE);
	else if (index == view->hovered)
		draw_quad(&band, 0x571C73C6);
	if (row->favourite || index == view->focused)
	{
		struct bitmap_data *star = menu_panel_bitmap("pc\\lobby\\star", row->favourite ? 1 : 0);
		short x = margin + BROWSER_STAR_WIDTH / 2;
		rectangle2d dest = lobby_box(screen, x - 6, top + 2, x + 6, bottom - 2);

		if (star)
			draw_bitmap_in_rect(star, &dest, NULL, NULL, row->favourite ? BROWSER_GOLD : LOBBY_BLUE, NULL, TRUE);
	}
	if (row->locked)
	{
		short x = margin + 24;

		lobby_fill(screen, x + 2, top + 3, x + 6, top + 4, BROWSER_GOLD);
		lobby_fill(screen, x + 1, top + 4, x + 2, top + 7, BROWSER_GOLD);
		lobby_fill(screen, x + 6, top + 4, x + 7, top + 7, BROWSER_GOLD);
		lobby_fill(screen, x, top + 7, x + 8, bottom - 3, BROWSER_GOLD);
		lobby_fill(screen, x + 3, top + 9, x + 5, top + 12, 0xFF052140);
	}
	else if (row->dedicated)
	{
		struct bitmap_data *icon = menu_panel_bitmap(
			"pc\\main_menu\\multiplayer_type_select\\join_game\\dedicated_icon", 1);
		rectangle2d dest = lobby_box(screen, margin + 19, top - 1, margin + 36, bottom + 1);

		if (icon)
			draw_bitmap_in_rect(icon, &dest, NULL, NULL, 0xFFFFFFFF, NULL, TRUE);
	}
	/* (odd heights put the row centre halfway between two menu coordinates) */
	band = lobby_box(screen, margin + 38, top + 1, edges[1] - 6, bottom - 1);
	menu_panel_label(&band, row->name, FALSE, MENU_PANEL_LEFT, 0.94f, ink);
	band = lobby_box(screen, edges[1], top + 1, edges[2] - 6, bottom - 1);
	browser_map_label(band, row->map_format, row->map, 0.94f, ink);
	band = lobby_box(screen, edges[2], top + 1, edges[3] - 3, bottom - 1);
	menu_panel_label(&band, row->mode, FALSE, MENU_PANEL_LEFT, 0.94f, ink);
	usnprintf(text, NUMBEROF(text), L"%d / %d%s", row->players, row->maximum, row->bots < 0 ? L"*" : L"");
	band = lobby_box(screen, edges[3], top + 1, edges[4], bottom - 1);
	menu_panel_label(&band, text, FALSE, MENU_PANEL_CENTER, 0.91f, number);
	if (row->bots < 0)
		ustrncpy(text, L"\x2014", NUMBEROF(text));
	else
		usnprintf(text, NUMBEROF(text), L"%d", row->bots);
	band = lobby_box(screen, edges[4], top + 1, edges[5], bottom - 1);
	menu_panel_text(&band, text, FALSE, TRUE, 0.91f,
		row->bots <= 0 || row->grey ? (row->bots == 0 ? 0xFF85A2BF : number) : 0xFF8ECBFF);
	band = lobby_box(screen, edges[5] + 2, top + 1, edges[6] - 2, bottom - 1);
	menu_panel_text(&band, row->ping, FALSE, TRUE, 0.85f,
		row->marked ? BROWSER_GOLD : 0xFF90CDFF);
}

static void browser_navigation(rectangle2d const *screen, struct browser_view const *view, short port)
{
	short left = view->margin, right = 640 - left;
	short page = view->first / BROWSER_ROWS + 1;
	short pages = MAX(1, (view->count + BROWSER_ROWS - 1) / BROWSER_ROWS);
	boolean controller = menu_controller_navigation(port);
	short inset = controller ? 11 : 5;
	short i;
	wchar_t text[32];

	for (i = 0; i < 4; i++)
	{
		short x = i < 2 ? left + 20 + i * 124 : right - 104 + (i - 2) * 84;
		boolean enabled = i < 2 || (i == 2 ? page > 1 : page < pages);
		pixel32 color = !enabled ? 0x54FFFFFF : view->nav_focus == i ? 0xFFFFFFFF : 0xCFFFFFFF;

		if (controller)
			menu_controller_page_glyph(i >= 2, i % 2, port, screen->x0 + x, screen->y0 + 357, color);
		else
			lobby_arrow(lobby_box(screen, x - 4, 351, x + 4, 363), i % 2, color);
	}
	lobby_text(screen, left + 32, left + 132, 357, view->source, TRUE, TRUE, 0.62f,
		view->nav_focus >= 0 && view->nav_focus < 2 ? LOBBY_WHITE : BROWSER_ICE);
	if (view->focused >= 0 && view->focused < BROWSER_ROWS && view->first + view->focused < view->count)
	{
		/* (keep the label centred even when the keycap is wider than the controller glyph) */
		wchar_t const *action = view->rows[view->focused].favourite ? L"REMOVE FAVOURITE" : L"ADD FAVOURITE";
		rectangle2d prompt = lobby_box(screen, 208, 347, 432, 367);

		if (!menu_xbox_prompts() || !menu_xbox_prompt(prompt, 3, port, action, FALSE, 1.0f, MENU_PANEL_CENTER))
		{
			short width = lobby_text(screen, 216, 424, 357, action, FALSE, TRUE, 1.0f, LOBBY_BLUE);
			short end = 320 - (width + 1) / 2 - 5;
			rectangle2d icon = lobby_box(screen, end - 14, 348, end, 366);

			if (!menu_button_glyph_legend(3, port, &icon))
				menu_panel_text(&icon, L"Y", TRUE, TRUE, 1.0f, LOBBY_WHITE);
		}
	}
	usnprintf(text, NUMBEROF(text), L"PAGE %d / %d", page, pages);
	lobby_text(screen, right - 104 + inset, right - 20 - inset, 357, text, FALSE, TRUE, 0.85f,
		view->nav_focus >= 2 ? LOBBY_WHITE : BROWSER_ICE);
}

void menu_browser_draw(rectangle2d const *screen, struct browser_view const *view, short port)
{
	short left = view->margin, right = 640 - left;
	short extra = (short)halo_screen_ui_offset_current();
	rectangle2d box = lobby_box(screen, left - 2, 63, right + 2, 373);
	short i, end;
	struct browser_row const *row;
	wchar_t text[100];

	browser_heading(screen, view);
	lobby_fill(screen, -extra, 447, 640 + extra, 480, 0xF5000912);
	lobby_fill(screen, -extra, 447, 640 + extra, 448, LOBBY_BLUE);
	menu_panel_draw(&box);
	browser_columns(screen, view);
	for (i = 0; i < BROWSER_ROWS && view->first + i < view->count; i++)
		browser_row_draw(screen, view, i);
	browser_dividers(screen, view);
	browser_navigation(screen, view, port);
	box = lobby_box(screen, left - 2, 381, right + 2, 435);
	menu_panel_draw(&box);
	if (*view->notice || view->selected == NONE)
	{
		lobby_text(screen, left + 14, right - 14, *view->reason ? 398 : 408, view->notice,
			TRUE, FALSE, 0.69f, LOBBY_WHITE);
		lobby_text(screen, left + 14, right - 14, 419, view->reason, FALSE, FALSE, 0.88f, BROWSER_ICE);
		return;
	}
	row = &view->rows[view->selected];
	if (menu_original_thumbnails())
	{
		box = lobby_box(screen, left + 9, 385, left + 65, 431);
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, view->map, view->ce_map, &box, MENU_THUMBNAIL_BORDERED);
		left += 75;
	}
	else
	{
		box = lobby_box(screen, left, 383, left + 101, 433);
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, view->map, view->ce_map, &box, MENU_THUMBNAIL_ROW);
		left += 90;
	}
	end = right - (row->bots < 0 ? 308 : 167);
	box = lobby_box(screen, left, 390, end, 408);
	menu_panel_label(&box, row->name, TRUE, MENU_PANEL_LEFT, 0.80f, LOBBY_WHITE);
	usnprintf(text, NUMBEROF(text), L"%s    %s", row->map, view->mode);
	box.y0 += 19;
	box.y1 += 19;
	if (*view->reason)
		menu_panel_label(&box, view->reason, FALSE, MENU_PANEL_LEFT, 0.88f, BROWSER_ICE);
	else
		browser_map_label(box, row->map_format, text, 0.88f, BROWSER_ICE);
	if (row->bots < 0)
		lobby_text(screen, end + 5, right - 162, 408, L"* Bot count not reported", FALSE, TRUE, 0.65f, BROWSER_GOLD);
	box = lobby_box(screen, right - 158, 390, right - 12, 408);
	menu_panel_label(&box, view->status, TRUE, MENU_PANEL_RIGHT, 0.80f, LOBBY_WHITE);
	box.y0 += 19;
	box.y1 += 19;
	menu_panel_label(&box, row->dedicated ? L"Dedicated server" : L"P2P game", FALSE, MENU_PANEL_RIGHT, 0.88f, BROWSER_ICE);
}
