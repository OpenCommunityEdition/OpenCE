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
#include "bitmaps/bitmap_group.h"
#include "interface/ui_widget.h"
#include "networking/network_game_manager.h"
#include "text/unicode.h"
#include "game_modes.h"
#include "network_voice.h"
#include "network_lobby.h"

#define LOBBY_BLUE 0xFF2896FFUL
#define LOBBY_LIGHT 0xFFC2E3FFUL
#define LOBBY_WHITE 0xFFFFFFFFUL
#define LOBBY_RED_TEAM 0xFFFF8581UL
#define LOBBY_BLUE_TEAM 0xFF61BAFFUL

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

	/* Only the top eleven texels contain the chevron. */
	set_rectangle2d(&source, 0, 0, 6, 11);
	if (arrow)
		draw_bitmap_in_rect(arrow, &bounds, &source, NULL, color, NULL, TRUE);
}

/* Every label uses the row's full height. Its centre falls on a half
unit in alternate rows, just as the menu's hit rectangles do. */
static rectangle2d lobby_row_bounds(rectangle2d const *screen, short row)
{
	short top = 118 + (61 * row + 1) / 2;

	return lobby_box(screen, 22, top, 385, top + 31 - row % 2);
}

static short lobby_cell(rectangle2d const *row, short left, short right, wchar_t const *text,
	boolean large, boolean centered, real scale, pixel32 color)
{
	rectangle2d cell = *row;

	cell.x0 += left;
	cell.x1 = row->x0 + right;
	return menu_panel_text(&cell, text, large, centered, scale, color);
}

static void lobby_ping(rectangle2d const *row, short machine)
{
	long ping = network_lobby_ping(machine);
	short bar, quality;
	wchar_t text[24];

	if (ping == NONE)
	{
		lobby_cell(row, 288, 325, L"--", FALSE, TRUE, 0.95f, LOBBY_LIGHT);
		return;
	}
	usnprintf(text, NUMBEROF(text), L"%ld ms", ping);
	lobby_cell(row, 288, 325, text, FALSE, TRUE, 0.95f, LOBBY_LIGHT);
	quality = ping < 60 ? 4 : ping < 120 ? 3 : ping < 200 ? 2 : 1;
	for (bar = 0; bar < 4; bar++)
	{
		short x = 333 + bar * 4;
		short bottom = (row->y1 - row->y0 + 13) / 2;

		lobby_fill(row, x, bottom - 4 - bar * 3, x + 3, bottom,
			bar < quality ? LOBBY_BLUE_TEAM : 0xFF21456B);
	}
}

static void lobby_row(rectangle2d const *screen, struct lobby_view const *view, short row, boolean teams)
{
	struct network_player const *player = view->players[view->first + row];
	short machine = player->machine_index;
	rectangle2d bounds = lobby_row_bounds(screen, row);
	short height = bounds.y1 - bounds.y0;
	boolean local = machine == view->local_machine;
	boolean host = machine == view->host_machine && player->controller_index == 0;
	boolean focused = row == view->focused;
	boolean muted = network_voice_machine_muted(machine);
	boolean speaking = muted || network_voice_machine_speaking(machine);
	short right = teams ? 180 : 272;
	short x = 28;
	wchar_t name[NUMBEROF(player->name) + 1];

	if (focused)
	{
		short i;
		short left = (x - 3 * 6) / 2;

		draw_gradient_quad(&bounds, 0x781C73C6, 0x78105799, TRUE);
		lobby_fill(&bounds, 0, 0, 363, 1, 0x5254B6FF);
		for (i = 0; i < 3; i++, left += 6)
			lobby_arrow(lobby_box(&bounds, left, 10, left + 6, height - 10), TRUE, 0xFFFFFFFF);
	}
	lobby_fill(&bounds, 0, height - 1, 363, height, focused ? 0x4F278AE3 : 0x3B348BD4);
	right -= (host ? 38 : 0) + (local ? 32 : 0) + (speaking ? 19 : 0);
	ustrncpy(name, player->name, NUMBEROF(player->name));
	name[NUMBEROF(player->name)] = 0;
	x += lobby_cell(&bounds, x, right, name, TRUE, FALSE, 0.92f, focused ? LOBBY_WHITE : LOBBY_LIGHT);
	if (speaking)
	{
		rectangle2d icon = lobby_box(&bounds, x + 5, 8, x + 19, height - 8);

		network_voice_draw_icon(&icon, muted, 1.0f);
		x += 19;
	}
	if (local)
	{
		wchar_t label[8];

		if (view->local_players > 1)
			usnprintf(label, NUMBEROF(label), L"P%d", player->controller_index + 1);
		else
			ustrncpy(label, L"YOU", NUMBEROF(label));
		x += 8 + lobby_cell(&bounds, x + 8, x + 32, label, FALSE, FALSE, 0.84f, 0xFFFFDF93);
	}
	if (host)
		lobby_cell(&bounds, x + 8, x + 38, L"HOST", FALSE, FALSE, 0.84f, LOBBY_LIGHT);
	if (teams)
	{
		boolean blue = player->team_index != 0;
		pixel32 color = blue ? LOBBY_BLUE_TEAM : LOBBY_RED_TEAM;
		struct bitmap_data *flag = menu_panel_bitmap("pc\\lobby\\flag", 0);
		rectangle2d box = lobby_box(&bounds, 189, 7, 206, height - 7);

		if (flag)
			draw_bitmap_in_rect(flag, &box, NULL, NULL, color, NULL, TRUE);
		lobby_cell(&bounds, 211, 275, blue ? L"Blue" : L"Red", FALSE, FALSE, 1.0f, color);
	}
	lobby_ping(&bounds, machine);
}

static void lobby_roster(rectangle2d const *screen, struct lobby_view const *view, boolean teams)
{
	short row;
	short shown = (short)MIN(LOBBY_ROWS, view->count - view->first);
	wchar_t summary[32];
	rectangle2d header = lobby_box(screen, 22, 85, 385, 118);

	draw_gradient_quad(&header, 0x550C66AC, 0x000C66AC, FALSE);
	lobby_fill(screen, 22, 117, 385, 118, 0x75B5D9FF);
	lobby_text(screen, 50, 196, 100, L"PLAYER", TRUE, FALSE, 0.78f, LOBBY_LIGHT);
	if (teams)
		lobby_text(screen, 211, 296, 100, L"TEAM", TRUE, FALSE, 0.78f, LOBBY_LIGHT);
	lobby_text(screen, 336, 374, 100, L"PING", TRUE, FALSE, 0.78f, LOBBY_LIGHT);
	for (row = 0; row < shown; row++)
		lobby_row(screen, view, row, teams);
	lobby_fill(screen, 22, 362, 385, 363, 0xFF2878BB);
	if (shown)
	{
		usnprintf(summary, NUMBEROF(summary), L"%d-%d of %d", view->first + 1, view->first + shown, view->count);
		lobby_text(screen, 150, 257, 378, summary, FALSE, TRUE, 1.0f, LOBBY_LIGHT);
		lobby_arrow(lobby_box(screen, 119, 373, 128, 385), FALSE,
			view->first ? view->previous_focused ? 0xFFFFFFFF : 0xD0FFFFFF : 0xA0FFFFFF);
		lobby_arrow(lobby_box(screen, 279, 373, 288, 385), TRUE, view->first + shown < view->count ?
			view->next_focused ? 0xFFFFFFFF : 0xD0FFFFFF : 0xA0FFFFFF);
	}
}

static void lobby_campaign(rectangle2d const *screen, struct lobby_view const *view)
{
	struct game_variant_options const *options = &view->game->variant_options;
	wchar_t line[64];
	short middle = view->mcc ? 310 : 296;
	short height = view->voting ? 38 : 58;
	short crest_width = view->voting ? 36 : 55;
	short settings = view->mcc ? 358 : 354;
	short percent, multiplier;
	short width = MIN(128, menu_panel_width(view->difficulty, TRUE, 1.0f));
	short left = 510 - (crest_width + 8 + width) / 2;
	struct bitmap_data *crest = menu_panel_bitmap("ui\\shell\\main_menu\\difficulty_select\\difficulty_options_small",
		(short)PIN(view->game->difficulty, 0, 3));
	rectangle2d box, source;

	if (view->voting)
	{
		middle -= 16;
		settings -= 36;
	}
	lobby_text(screen, 407, 613, view->mcc ? (view->voting ? 258 : 266) : 245, L"CO-OP CAMPAIGN", TRUE, TRUE, 0.78f, LOBBY_BLUE);
	box = lobby_box(screen, left, middle - height / 2, left + crest_width, middle + height / 2);
	set_rectangle2d(&source, 0, 0, 44, 48);
	if (crest)
		draw_bitmap_in_rect(crest, &box, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
	lobby_text(screen, left + crest_width + 8, 610, middle, view->difficulty, TRUE, FALSE, 1.0f, LOBBY_WHITE);
	lobby_text(screen, 408, 612, settings, options->friendly_fire == _friendly_fire_off ?
		L"FRIENDLY FIRE: OFF" : L"FRIENDLY FIRE: ON", FALSE, TRUE, 0.88f, LOBBY_BLUE_TEAM);
	if (!network_lobby_enemies(&percent, &multiplier))
		return;
	if (multiplier)
		usnprintf(line, NUMBEROF(line), L"EXTRA ENEMIES: %dX", multiplier);
	else if (percent)
		usnprintf(line, NUMBEROF(line), L"EXTRA ENEMIES: %d%% PER PLAYER", percent);
	else
		ustrncpy(line, L"EXTRA ENEMIES: OFF", NUMBEROF(line));
	/* Leave both margins clear even at 200% per player. */
	lobby_text(screen, 418, 602, settings + 19, line, FALSE, TRUE, 0.75f, LOBBY_BLUE_TEAM);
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
	boolean expanded = view->mcc && !teams && !view->voting;
	short y = expanded ? 296 : view->mcc ? 262 : 249;
	short first = expanded ? 319 : view->mcc ? 284 : 277;
	short step = expanded ? 21 : view->mcc ? 20 : 19;
	wchar_t text[64];

	if (!kind)
		kind = teams && engine == game_engine_slayer ? L"TEAM SLAYER" : modes[engine];
	lobby_text(screen, 410, 610, y, kind, TRUE, TRUE, view->mcc ? 0.85f : 0.78f, LOBBY_BLUE);
	if (teams)
	{
		short i, red = 0, left, gap, width;
		wchar_t blue[24];

		for (i = 0; i < view->count; i++)
			if (!view->players[i]->team_index)
				red++;
		usnprintf(text, NUMBEROF(text), view->mcc ? L"RED %d" : L"Red %d", red);
		usnprintf(blue, NUMBEROF(blue), view->mcc ? L"BLUE %d" : L"Blue %d", view->count - red);
		gap = view->mcc ? 14 : 8;
		width = menu_panel_width(text, FALSE, 0.95f);
		left = 510 - (width + gap + menu_panel_width(blue, FALSE, 0.95f)) / 2;
		lobby_text(screen, left, left + width, first, text, FALSE, FALSE, 0.95f, LOBBY_RED_TEAM);
		lobby_text(screen, left + width + gap, 610, first, blue, FALSE, FALSE, 0.95f, LOBBY_BLUE_TEAM);
	}
	else
		lobby_text(screen, 410, 610, first, view->mcc ? L"FREE-FOR-ALL" : L"Free-for-all", FALSE, TRUE, 0.95f, LOBBY_LIGHT);
	switch (game_modes_variant_mode(variant, options))
	{
	case _game_mode_infection:
		kind = L"INFECT ALL HUMANS";
		break;
	case _game_mode_gun_game:
		kind = L"A KILL WITH EACH WEAPON";
		break;
	default:
		usnprintf(text, NUMBEROF(text), view->mcc ? L"%ld %s TO WIN" : L"%ld %s to win",
			variant->universal_variant.score_to_win, view->mcc ? units[engine] : stock_units[engine]);
		kind = text;
		break;
	}
	lobby_text(screen, 410, 610, first + step, kind, FALSE, TRUE, 0.95f, LOBBY_LIGHT);
	usnprintf(text, NUMBEROF(text), view->mcc ? L"%d MINUTES" : L"%d minutes", options->time_limit);
	lobby_text(screen, 410, 610, first + 2 * step, options->time_limit > 0 ? text :
		view->mcc ? L"NO TIME LIMIT" : L"No time limit", FALSE, TRUE, 0.95f, LOBBY_LIGHT);
}

short menu_lobby_action_y(boolean mcc, boolean campaign)
{
	return campaign ? 373 : mcc ? 364 : 352;
}

/* Long campaign titles have two lines between the thumbnail and publisher. */
static boolean lobby_campaign_title(rectangle2d const *screen, wchar_t const *title)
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
	lobby_text(screen, 414, 606, 203, first, TRUE, TRUE, 0.80f, LOBBY_BLUE);
	lobby_text(screen, 414, 606, 219, title + split + 1, TRUE, TRUE, 0.80f, LOBBY_BLUE);
	return TRUE;
}

static void lobby_map(rectangle2d const *screen, struct lobby_view const *view, boolean teams)
{
	short title = view->cooperative ? 225 : 227;
	short publisher = 0;
	rectangle2d box = lobby_box(screen, 440, 96, 580, 210);

	/* Only Workshop maps have a publisher line. In a free-for-all the
	picture can be larger because there is no Switch Team prompt. */
	if (view->mcc)
	{
		if (view->cooperative)
		{
			box = lobby_box(screen, 452, 95, 568, 189);
			title = 211;
			publisher = 238;
		}
		else if (teams || view->voting)
		{
			box = lobby_box(screen, 452, 100, 568, 194);
			title = 210;
			publisher = 230;
		}
		else
		{
			box = lobby_box(screen, 444, 110, 576, 217);
			title = 234;
			publisher = 254;
		}
	}
	menu_map_thumbnail(view->game->map.name, &box);
	if (view->cooperative)
	{
		if (!view->mcc || !lobby_campaign_title(screen, view->map_name))
			lobby_text(screen, 414, 606, title, view->map_name, TRUE, TRUE, 0.85f, LOBBY_BLUE);
	}
	else
		lobby_text(screen, 408, 612, title, view->map_name, TRUE, TRUE, view->mcc ? 0.96f : 1.08f, LOBBY_BLUE);
	if (publisher && view->publisher)
		lobby_text(screen, 410, 610, publisher, view->publisher, FALSE, TRUE, 0.9f, LOBBY_LIGHT);
}

void menu_lobby_draw(rectangle2d const *screen, struct lobby_view const *view)
{
	struct network_game const *game = view->game;
	boolean teams = game && !view->cooperative && game->variant.universal_variant.teams;
	rectangle2d box = lobby_box(screen, 20, 83, 387, 396);
	wchar_t title[NUMBEROF(game->name) + 1];
	wchar_t text[48];

	/* The server name has its own backdrop above the blue rule.
	On a wide screen carry the last stop out to the right edge. */
	short extra = (short)halo_screen_ui_offset_current();
	rectangle2d backdrop = lobby_box(screen, 333, 0, 499, 70);

	draw_gradient_quad(&backdrop, 0x00000B22, 0x88000B22, FALSE);
	backdrop = lobby_box(screen, 499, 0, 640, 70);
	draw_gradient_quad(&backdrop, 0x88000B22, 0x99000B22, FALSE);
	if (extra)
		lobby_fill(screen, 640, 0, 640 + extra, 70, 0x99000B22);
	menu_panel_footer(screen->x0, screen->y0);
	menu_panel_draw(&box);
	box = lobby_box(screen, 400, 83, 620, 396);
	menu_panel_draw(&box);
	if (!game)
		return;
	ustrncpy(title, game->name, NUMBEROF(game->name));
	title[NUMBEROF(game->name)] = 0;
	lobby_text(screen, MAX(410, 620 - menu_panel_width(title, TRUE, 0.93f)), 620, 35,
		title, TRUE, FALSE, 0.93f, LOBBY_WHITE);
	usnprintf(text, NUMBEROF(text), L"%d / %d PLAYERS", view->count, game->maximum_players);
	lobby_text(screen, MAX(410, 620 - menu_panel_width(text, FALSE, 0.95f)), 620, 54,
		text, FALSE, FALSE, 0.95f, LOBBY_LIGHT);
	lobby_roster(screen, view, teams);
	lobby_map(screen, view, teams);
	if (view->cooperative)
		lobby_campaign(screen, view);
	else
		lobby_rules(screen, view, teams);
	if (view->voting || teams)
	{
		short y = menu_lobby_action_y(view->mcc, view->cooperative);

		box = lobby_box(screen, 410, y - 17, 610, y + 17);
		if (view->action_focused)
			draw_quad(&box, 0x604187CF);
		menu_panel_prompt(&box, 2, 0, L"", view->voting ? L"MAP VOTE" : L"SWITCH TEAM");
	}
	if (view->seconds > 0)
	{
		usnprintf(text, NUMBEROF(text), L"STARTING IN %d", view->seconds);
		lobby_text(screen, 281, 408, 52, text, FALSE, TRUE, 0.98f, 0xFFFFDF93);
	}
	if (!view->host)
		lobby_text(screen, 376, 638, 458, L"Waiting for host", FALSE, TRUE, 1.0f, LOBBY_LIGHT);
}
