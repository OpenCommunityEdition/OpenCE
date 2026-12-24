/*
LOBBY_LAYOUT.C

Measure the rectangles passed to the menu renderer against the generated
menu's hit targets. A long MCC mission title has to clear the publisher.
*/

#include "harness.h"
#include <wchar.h>

#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define ABS(a) abs(a)
#define ustrlen wcslen
#define ustrncpy wcsncpy
#define usnprintf swprintf
typedef unsigned int pixel32;
typedef struct { short x0, y0, x1, y1; } rectangle2d;

struct network_player { short machine_index, controller_index, team_index; wchar_t name[16]; };
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 128
#define LOBBY_ROWS 8
static boolean navigation;
#define menu_controller_navigation(port) navigation
#define controller_of(widget) 0
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(x,a,b) ((x) < (a) ? (a) : (x) > (b) ? (b) : (x))
struct network_game { struct { char name[128]; } map; struct network_player players[128]; };
struct widget_instance { short row; };
static struct network_player *lobby_players[128];
static short lobby_player_count;
#include "pages.h"
static struct { struct lobby_pages lobby_pages; } multiplayer;
static short network_game_client_get_local_machine_index(void) { return 126; }
static short lobby_focused_row(struct widget_instance *list) { return list->row; }
static void focus_row(struct widget_instance *list, short row) { list->row = row; }
static boolean network_player_is_valid(struct network_player *player) { return player->machine_index != NONE; }
struct bitmap_data { int unused; };

static rectangle2d expected, preview;
static int credit_left, credit_right;
static wchar_t status[64];
static int highlights, speaker, flag, texts, publisher, title, last;

static void set_rectangle2d(rectangle2d *r, short x, short y, short right, short bottom)
{
	r->x0 = x;
	r->y0 = y;
	r->x1 = right;
	r->y1 = bottom;
}

static void offset_rectangle2d(rectangle2d *r, short x, short y)
{
	set_rectangle2d(r, r->x0 + x, r->y0 + y, r->x1 + x, r->y1 + y);
}

static void aligned(rectangle2d const *r)
{
	CHECK(r->y0 + r->y1 == expected.y0 + expected.y1, "not on the row's centre");
	CHECK(r->x0 >= expected.x0 && r->x1 <= expected.x1 && r->x1 > r->x0, "outside row");
}

static short menu_panel_text(rectangle2d const *r, wchar_t const *s, boolean big, boolean center, real scale, pixel32 color)
{
	aligned(r);
	if (big)
		CHECK(r->x0 == expected.x0 + 10, "player name inset");
	texts++;
	return 24;
}

static void draw_gradient_quad(rectangle2d const *r, pixel32 a, pixel32 b, boolean vertical)
{
	CHECK(!memcmp(r, &expected, sizeof(*r)), "highlight differs from hit target");
	if (vertical)
		highlights++;
}

static void network_voice_draw_icon(rectangle2d const *r, boolean muted, real alpha)
{
	aligned(r);
	speaker++;
}

static void draw_bitmap_in_rect(struct bitmap_data *bitmap, rectangle2d *r, void *source, void *clip,
	pixel32 color, void *params, boolean plain)
{
	aligned(r);
	flag++;
}

static struct bitmap_data *menu_panel_bitmap(char const *name, short frame)
{
	static struct bitmap_data bitmap;

	return &bitmap;
}

static boolean network_voice_machine_muted(short machine) { return FALSE; }
static boolean network_voice_machine_speaking(short machine) { return TRUE; }
static long network_lobby_ping(short machine) { return 123; }
static void lobby_fill(rectangle2d const *s, short x, short y, short right, short bottom, pixel32 color) {}
#define MENU_THUMBNAIL_PREVIEW 0
#define MENU_THUMBNAIL_BORDERED 1
static boolean original;
static boolean menu_original_thumbnails(void) { return original; }
#define menu_panel_fade(color, elapsed, duration) (color)
#define MENU_PREVIEW_LOBBY 2
#define menu_ce_preview_name(level) (!strcmp(level, "custom_maps\\two") ? "two" : NULL)
static void menu_lobby_thumbnail(short screen, char const *name, char const *advertised, rectangle2d const *r, short style)
{
	CHECK(screen == MENU_PREVIEW_LOBBY && name, "wrong lobby picture source");
	if (!strcmp(name, "custom_maps\\two"))
		CHECK(advertised && !strcmp(advertised, "two"), "missing CE map bypassed Community Maps");
	preview = *r;
	if (original)
	{
		CHECK(style == MENU_THUMBNAIL_BORDERED && r->x0 >= 440 && r->y0 >= 94, "missing inset");
		last = r->y1;
		return;
	}
	CHECK(style == MENU_THUMBNAIL_PREVIEW, "missing preview fade");
	CHECK(r->x0 == 402 && r->x1 == 618 && r->y0 == 85 && r->y1 == 261, "preview misses panel");
	last = r->y0 + (r->y1 - r->y0) * 35 / 100;
}
static short menu_panel_width(wchar_t const *s, boolean big, real scale) { return (short)(wcslen(s) * 9); }

static void lobby_text(rectangle2d const *s, short left, short right, short middle, wchar_t const *line,
	boolean big, boolean centered, real scale, pixel32 color)
{
	if (middle == 458 || middle == 52)
	{
		CHECK(!status[0] && centered, "duplicate or uncentred status");
		CHECK(middle != 458 || left + right == 880, "off-centre client footer");
		wcsncpy(status, line, NUMBEROF(status) - 1);
		return;
	}
	if (!wcscmp(line, L"Sage"))
	{
		CHECK(!centered && left > credit_right, "publisher overlaps caption");
		CHECK(ABS(credit_left + right - 1020) <= 1, "off-centre publisher");
		CHECK(last == middle + 7, "value on different line");
		publisher++;
		return;
	}
	CHECK(middle - 7 > last, "text overlaps or precedes fade");
	last = middle + 7;
	if (!wcscmp(line, L"PUBLISHER:"))
	{
		credit_left = left;
		credit_right = right;
	}
	else
	{
		CHECK(centered && left + right == 1020, "off-centre match details");
		title++;
	}
}

static int network_lobby_map_format(char const *level) { return 1; }
static int glyphs;
static void menu_panel_map_glyph(rectangle2d box, int format, pixel32 color, boolean thumbnail)
{
	CHECK(thumbnail && !memcmp(&box, &preview, sizeof(box)), "glyph not anchored to lobby thumbnail");
	glyphs++;
}

#include "layout.h"

static void player_order(struct network_game *game)
{
	struct widget_instance list = { 2 };
	short i;

	for (i = 0; i < 128; i++)
	{
		game->players[i].machine_index = i;
		game->players[i].team_index = i % 2;
	}
	lobby_refresh_players(&list, game, TRUE);
	CHECK(lobby_player_count == 128, "missing players");
	for (i = 0; i < 128; i++)
		CHECK(lobby_players[i]->machine_index == 2 * (i % 64) + i / 64, "team or slot order");
	game->players[4].team_index = 1;
	lobby_refresh_players(&list, game, TRUE);
	CHECK(list.row == LOBBY_ROWS + 2, "lost focus when selected player moved to Blue");
	CHECK(lobby_players[65] == &game->players[4], "did not move into blue");
	list.row = NONE;
	game->players[126].team_index = 1;
	lobby_refresh_players(&list, game, TRUE);
	CHECK(multiplayer.lobby_pages.first[1] == 64 && list.row == LOBBY_ROWS, "lost local player after Switch Team");
	navigation = TRUE;
	lobby_refresh_players(&list, game, TRUE);
	CHECK(multiplayer.lobby_pages.first[0] == 64 && multiplayer.lobby_pages.first[1] == 64,
		"controller page lost the selected player");
	game->players[126].team_index = 0;
	lobby_refresh_players(&list, game, TRUE);
	CHECK(multiplayer.lobby_pages.first[0] == 56 && multiplayer.lobby_pages.first[1] == 56 &&
		list.row == 6, "team switch did not move both columns to the selected player");
	game->players[3].machine_index = NONE;
	lobby_refresh_players(&list, game, FALSE);
	CHECK(lobby_player_count == 127, "retained a departed player");
	for (i = 0; i < 127; i++)
		CHECK(lobby_players[i]->machine_index == i + (i >= 3), "changed non-team order");
}

int main(int argc, char **argv)
{
	struct network_player player = { 0, 0, 0, L"Matty" };
	struct network_player *players[128];
	struct network_game game = { 0 };
	struct lobby_view view = { 0 };
	struct network_preview page = { 0 };
	struct lobby_summary summary = { L"Game", "custom_maps\\two", L"CO-OP CAMPAIGN", 16, 3 };
	rectangle2d screen = { 0, 0, 640, 480 };
	short i;

	view.game = &game;
	if (!strcmp(argv[1], "status"))
	{
		view.seconds = NONE;
		lobby_start_status(&screen, &view);
		CHECK(!wcscmp(status, L"Waiting for host"), "player-hosted lobby");
		status[0] = 0;
		view.dedicated = TRUE;
		lobby_start_status(&screen, &view);
		CHECK(!wcscmp(status, L"Waiting for players"), "dedicated lobby");
		status[0] = 0;
		view.seconds = 6;
		lobby_start_status(&screen, &view);
		CHECK(!wcscmp(status, L"STARTING IN 6"), "server countdown");
		status[0] = 0;
		view.seconds = NONE;
		view.voting = TRUE;
		lobby_start_status(&screen, &view);
		CHECK(!status[0], "waiting while voting");
		return 0;
	}
	if (!strcmp(argv[1], "order"))
	{
		player_order(&game);
		return 0;
	}
	if (!strcmp(argv[1], "roster"))
	{
		view.players = players;
		view.pages.first[0] = view.pages.first[1] = 56;
		view.pages.count[0] = view.pages.count[1] = 64;
		for (i = 0; i < NUMBEROF(rows); i++)
		{
			players[56 + i % LOBBY_ROWS + (i / LOBBY_ROWS) * 64] = &player;
			highlights = speaker = texts = flag = 0;
			expected = rows[i];
			view.focused = i;
			lobby_row(&screen, &view, i, TRUE);
			CHECK(highlights == 1 && speaker == 1 && !flag && texts == 4, "missing row content");
		}
		return 0;
	}
	if (!strcmp(argv[1], "page"))
	{
		view.pages.first[0] = 120;
		view.focused = view.local_machine = NONE;
		view.host_machine = 127;
		view.preview = &page;
		page.game.players[127].machine_index = 127;
		expected = rows[7];
		expected.x1 = 385;
		lobby_row(&screen, &view, 7, FALSE);
		CHECK(!highlights && !speaker && !flag && texts == 3, "read-only host row");
		page.speaking[127] = TRUE;
		lobby_row(&screen, &view, 7, FALSE);
		CHECK(speaker == 1, "preview voice");
		return 0;
	}
	if (!strcmp(argv[1], "summary"))
	{
		view.game = NULL;
		view.summary = &summary;
	}
	else if (!strcmp(argv[1], "preview"))
		view.preview = &page;
	view.cooperative = view.summary || view.preview || !strcmp(argv[1], "campaign");
	view.map_name = L"THE SILENT CARTOGRAPHER: EVOLVED";
	view.publisher = L"Sage";
	for (i = 0; i < 4; i++)
	{
		publisher = title = glyphs = 0;
		original = i >= 2;
		view.mcc = i % 2;
		lobby_map(&screen, &view, !strcmp(argv[1], "team"));
		CHECK(preview.x0 + preview.x1 == 1020 && glyphs == 1, "preview off centre or missing glyph");
		if (original && !view.mcc && !view.preview)
			CHECK(preview.x1 - preview.x0 == 140 && preview.y1 - preview.y0 == 114, "wrong original proportions");
		CHECK(publisher == view.mcc && title == 1 + ((view.mcc || view.preview || view.summary) && view.cooperative) +
			(view.summary != NULL), "unexpected publisher or title");
		if (view.summary)
		{
			CHECK(last < 358, "overlaps in-progress status");
			continue;
		}
		/* (the larger free-for-all picture pushes the mode down) */
		CHECK(last < (!view.mcc ? 238 : !strcmp(argv[1], "ffa") ? 289 : 255), "overlaps mode");
	}
	return 0;
}
