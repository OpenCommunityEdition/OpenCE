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
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(x,a,b) ((x) < (a) ? (a) : (x) > (b) ? (b) : (x))
struct network_game { struct { char name[128]; } map; struct network_player players[128]; };
struct widget_instance { short row; };
static struct network_player *lobby_players[128];
static short lobby_player_count;
static struct { short lobby_first; } multiplayer;
static short focused_row(struct widget_instance *list) { return list->row; }
static void focus_row(struct widget_instance *list, short row) { list->row = row; }
static boolean network_player_is_valid(struct network_player *player) { return player->machine_index != NONE; }
struct bitmap_data { int unused; };

static rectangle2d expected, preview;
static int credit_left, credit_right;
static wchar_t status[64];
static int arrows, speaker, flag, texts, publisher, title, last;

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
	texts++;
	return 24;
}

static void draw_gradient_quad(rectangle2d const *r, pixel32 a, pixel32 b, boolean vertical)
{
	CHECK(!memcmp(r, &expected, sizeof(*r)), "highlight differs from hit target");
}

static void lobby_arrow(rectangle2d r, boolean right, pixel32 color)
{
	aligned(&r);
	CHECK(r.x0 == expected.x0 + 5 + arrows * 6, "chevron spacing");
	arrows++;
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
static void menu_map_thumbnail(char const *name, rectangle2d *r) { preview = *r; last = r->y1; }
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
	CHECK(middle - 7 > last, "title, preview or publisher overlap");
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
	CHECK(list.row >= 0 && list.row < LOBBY_ROWS, "lost focus");
	CHECK(lobby_players[multiplayer.lobby_first + list.row] == &game->players[4], "followed the wrong player");
	CHECK(lobby_players[65] == &game->players[4], "did not move into blue");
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
	struct lobby_summary summary = { L"Game", "map", L"CO-OP CAMPAIGN", 16, 3 };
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
		view.first = 128 - NUMBEROF(rows);
		for (i = 0; i < NUMBEROF(rows); i++)
		{
			players[view.first + i] = &player;
			arrows = speaker = texts = flag = 0;
			expected = rows[i];
			view.focused = i;
			lobby_row(&screen, &view, i, TRUE);
			CHECK(arrows == 3 && speaker == 1 && flag == 1 && texts == 5, "missing row content");
		}
		return 0;
	}
	if (!strcmp(argv[1], "page"))
	{
		view.first = 120;
		view.focused = view.local_machine = NONE;
		view.host_machine = 7;
		view.preview = &page;
		page.game.players[7].machine_index = 7;
		expected = rows[7];
		lobby_row(&screen, &view, 7, FALSE);
		CHECK(!arrows && !speaker && !flag && texts == 3, "read-only host row");
		page.speaking[7] = TRUE;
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
	for (i = 0; i < 2; i++)
	{
		publisher = title = 0;
		view.mcc = i;
		lobby_map(&screen, &view, !strcmp(argv[1], "team"));
		CHECK(preview.x0 + preview.x1 == 1020, "preview off centre");
		CHECK(publisher == i && title == 1 + ((i || view.preview || view.summary) && view.cooperative) +
			(view.summary != NULL), "unexpected publisher or title");
		if (view.summary)
		{
			CHECK(last < 358, "overlaps in-progress status");
			continue;
		}
		/* Without a team action the MCC free-for-all panel uses the
		larger thumbnail and its mode sits lower. */
		CHECK(last < (!i ? 238 : !strcmp(argv[1], "ffa") ? 289 : 255), "overlaps mode");
	}
	return 0;
}
