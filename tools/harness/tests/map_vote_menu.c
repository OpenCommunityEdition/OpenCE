/*
MAP_VOTE_MENU.C

Run the menu against a client's successive ballot snapshots.
*/

#include "harness.h"
#include <wchar.h>

#define MAXIMUM_ROWS 16
#define BUTTON_B 1
#define BUTTON_X 2

typedef struct { short x0, y0, x1, y1; } rectangle2d;

#include "vote.h"

struct widget_instance
{
	char const *name;
	struct widget_instance *child, *next, *focused_child;
	boolean visible;
	short horizontal_offset, vertical_offset;
	long definition_tag_index;
	struct { struct { short selected_index; } list; } parameters;
};

static struct network_map_vote_status heard;
static unsigned long now;
static int opens, closes;
static rectangle2d targets[8];

static unsigned long system_milliseconds(void) { return now; }
static boolean network_map_vote_status_get(struct network_map_vote_status *out)
{
	*out = heard;
	return heard.count > 0;
}
static void ui_widget_port_post_button(short controller, short button)
{
	CHECK(!controller, "wrong controller");
	if (button == BUTTON_X) opens++;
	if (button == BUTTON_B) closes++;
}
void pc_menu_widget_set_size(long tag, short width, short height)
{
	CHECK(tag >= 0 && tag < 8, "overwrote the lobby button");
	set_rectangle2d(&targets[tag], 0, 0, width, height);
}

/* the menu scene starts before the previous round finishes resetting */
struct network_game { struct { boolean game_objects_loaded; } local_data; };
static boolean menu, dedicated;
static int stops;
#define csmemset memset
static void main_load_ui_scenario(boolean precache) { menu = TRUE; }
static boolean global_network_game_client_get(void) { return TRUE; }
static boolean global_network_game_server_get(void) { return dedicated; }
static void game_connection_set(int type) {}
static boolean game_time_menu_scene(void) { return menu; }
static boolean halo_server_mode(void) { return dedicated; }
static void game_time_end(void) { stops++; }

/* the same scenario name can belong to different map catalogues */
static char const *const maps[] = { "levels\\test\\one\\one", "levels\\test\\two\\two" };
#define ui_widget_port_multiplayer_maps(out, ignored) (*(out) = maps, 2)
#define xbox_multiplayer_map_count(count) (count)
#define mcc_level_name(path) (!strncmp(path, "mcc_maps\\", 9))
#define mcc_maps_find(path) (!strcmp(path, "mcc_maps\\one") ? 7 : NONE)
#define custom_edition_level_name(path) (!strncmp(path, "custom_maps\\", 12))
#define custom_edition_maps_display_index(path) (!strcmp(path, "custom_maps\\one") ? 0x4001 : \
	!strcmp(path, "campaign") ? 0x3002 : NONE)
#ifndef _WIN32
#define _stricmp strcmp
#endif

static struct bitmap_data { int unused; } panel_bitmap;
static struct bitmap_data *menu_panel_bitmap(char const *name, short frame) { return &panel_bitmap; }
/* only the Xbox atlas has padding around each picture */
static struct bitmap_data picture_bitmap;
static rectangle2d sampled;
#define tag_loaded(group, name) 1
#define mcc_menu_preview_index(tag, frame) ((frame) == MCC_MAPS_FIRST_DISPLAY_INDEX + 7 ? 7 : NONE)
#define mcc_menu_preview_draw(index, box, clip, color, params) FALSE
#define custom_edition_maps_campaign_level(frame) ((frame) == 0x3002 ? 2 : NONE)
#define custom_edition_maps_picture(tag, frame) ((*(frame) == 0x4001 || *(frame) == 0x3002) ? &picture_bitmap : NULL)
#define bitmap_group_get_bitmap_from_sequence(tag, sequence, frame) (&picture_bitmap)

static rectangle2d connection;
static rectangle2d arrows[6];
static int arrow_count;
static void draw_bitmap_in_rect(struct bitmap_data *bitmap, rectangle2d *box, rectangle2d *source,
	void *clip, unsigned long color, void *parameters, boolean no_plasma)
{
	if (bitmap == &picture_bitmap)
	{
		if (source)
			sampled = *source;
		else
			set_rectangle2d(&sampled, 0, 0, 0, 0);
		return;
	}
	CHECK(arrow_count < 6, "too many chevrons");
	arrows[arrow_count++] = *box;
}

static void ui_widget_port_draw_panel_section(struct bitmap_data *bitmap, rectangle2d *box, rectangle2d *source)
{
	CHECK(box->x0 < 387 && box->x1 > 400, "gap in connection");
	CHECK(box->x1 - box->x0 == source->x1 - source->x0, "stretched border");
	if (box->y0 < connection.y0) connection.y0 = box->y0;
	if (box->y1 > connection.y1) connection.y1 = box->y1;
}

#include "handlers.h"

int main(int argc, char **argv)
{
	struct widget_instance list = {0}, rows[9] = {0};
	short row, count;
	wchar_t type[NETWORK_MAP_VOTE_GAMETYPE_SIZE];

	CHECK(argc == 2, "case");
	heard.winner = heard.chosen = NONE;
	heard.count = NETWORK_MAP_VOTE_BALLOT_CHOICES;
	list.child = list.focused_child = rows;
	for (row = 0; row < 8; row++)
	{
		rows[row].name = "list_item_";
		rows[row].next = &rows[row + 1];
		rows[row].definition_tag_index = row;
	}
	rows[8].name = "map_vote_button_lobby";
	rows[8].visible = TRUE;
	if (!strcmp(argv[1], "bounds"))
	{
		for (count = 8; count >= 2; count--)
		{
			heard.count = count;
			map_vote_update(&list);
			for (row = 0; row < 8; row++)
			{
				short left = rows[row].horizontal_offset;
				short top = rows[row].vertical_offset;
				short columns = count == 8 ? 4 : count >= 6 ? 3 : 1;

				CHECK(rows[row].visible == (row < count), "hidden choice took focus");
				if (row >= count) continue;
				CHECK(left >= 20 && left + targets[row].x1 <= 387, "horizontal overflow");
				CHECK(top >= 83 && top + targets[row].y1 <= 396, "vertical overflow");
				if (row >= columns)
					CHECK(top - rows[row - columns].vertical_offset - targets[row - columns].y1 == 11, "vertical gap");
				if (row % columns)
					CHECK(left - rows[row - 1].horizontal_offset - targets[row - 1].x1 == 11, "grid gap");
			}
			CHECK(rows[0].vertical_offset == 479 - rows[count - 1].vertical_offset - targets[count - 1].y1 +
				(count == 3), "list not centred");
			if (count == 7)
				CHECK(rows[6].horizontal_offset == rows[4].horizontal_offset, "last choice not centred");
			CHECK(rows[8].visible, "missing lobby button");
		}
	}
	else if (!strcmp(argv[1], "arrows"))
	{
		rectangle2d card, picture, score;
		short width;

		CHECK(!wcscmp(vote_label(0), L"votes") && !wcscmp(vote_label(1), L"vote") &&
			!wcscmp(vote_label(2), L"votes") && !wcscmp(vote_label(128), L"votes"), "vote label");
		for (count = 2; count <= 5; count++)
		{
			menu_map_vote_bounds(count, 0, &card);
			if (count == 5)
				set_rectangle2d(&picture, card.x0 + 39, card.y0 + 7, card.x0 + 88, card.y0 + 47);
			else
				set_rectangle2d(&picture, card.x0 + 31, card.y0 + 8, card.x0 + 98, card.y0 + 62);
			arrow_count = 0;
			vote_arrows(&card, &picture, NULL, 0, FALSE);
			CHECK(arrow_count == 3, "arrows on the open edge");
			CHECK(arrows[0].y0 + arrows[0].y1 == picture.y0 + picture.y1, "arrows above or below thumbnail centre");
			CHECK(arrows[0].x0 - (card.x0 + 2) == picture.x0 - 1 - arrows[2].x1, "unequal thumbnail gaps");
		}
		for (count = 6; count <= 8; count++)
		{
			short inset = count == 8 ? 17 : 24;
			short middle = count == 7 ? 84 : count == 8 ? 125 : 131;

			menu_map_vote_bounds(count, count - 1, &card);
			set_rectangle2d(&score, card.x0 + inset, card.y0 + middle - 8, card.x1 - inset, card.y0 + middle + 8);
			for (width = 32; width <= score.x1 - score.x0; width++)
			{
				short edge = card.x0 + (card.x1 - card.x0 - width) / 2;

				arrow_count = 0;
				vote_arrows(&card, NULL, &score, width, TRUE);
				CHECK(arrow_count == 6, "missing grid chevrons");
				CHECK(arrows[0].y0 + arrows[1].y1 == score.y0 + score.y1, "grid arrows off the tally row");
				CHECK(arrows[0].x0 - card.x0 == card.x1 - arrows[1].x1, "unequal grid insets");
				CHECK(arrows[4].x1 < edge && abs((arrows[0].x0 - card.x0 - 2) - (edge - arrows[4].x1)) <= 1,
					"chevrons off centre or touching tally");
			}
		}
	}
	else if (!strcmp(argv[1], "connection"))
	{
		rectangle2d preview = {400, 83, 620, 396};

		heard.chosen = 0;
		for (count = 2; count <= 8; count++)
		{
			heard.count = count;
			for (row = 0; row <= count; row++)
			{
				list.focused_child = &rows[row == count ? 8 : row];
				map_vote_update(&list);
				connection.y0 = 480;
				connection.y1 = 0;
				vote_join_panels(&preview, count, map_vote_screen.focused);
				if (count >= 6 || row == count)
					CHECK(!connection.y1, "joined the grid or the lobby button");
				else
					CHECK(connection.y0 == rows[row].vertical_offset &&
						connection.y1 == connection.y0 + targets[row].y1, "connection left on another row");
			}
		}
	}
	else if (!strcmp(argv[1], "focus"))
	{
		for (count = 2; count <= 5; count++)
		{
			CHECK(menu_map_vote_move(count, count - 1, 0, 0, 1) == NONE, "last row to lobby");
			CHECK(menu_map_vote_move(count, NONE, 0, 0, -1) == count - 1, "lobby to last row");
			CHECK(menu_map_vote_move(count, 0, 0, 0, -1) == NONE, "first row to lobby");
		}
		for (row = 0; row < 3; row++)
		{
			CHECK(menu_map_vote_move(6, row, row, 0, 1) == row + 3, "wrong column");
			CHECK(menu_map_vote_move(6, row + 3, row, 0, 1) == NONE, "lobby unreachable");
			CHECK(menu_map_vote_move(6, NONE, row, 0, -1) == row + 3, "lost column");
		}
		CHECK(menu_map_vote_move(6, 3, 0, -1, 0) == 5, "left wrap");
		CHECK(menu_map_vote_move(6, 5, 2, 1, 0) == 3, "right wrap");
		for (row = 0; row < 3; row++)
			CHECK(menu_map_vote_move(7, row + 3, row, 0, 1) == 6, "seventh choice unreachable");
		CHECK(menu_map_vote_move(7, 6, 1, 1, 0) == 6, "moved onto an empty card");
		CHECK(menu_map_vote_move(7, 6, 1, 0, -1) == 4, "lost centre column");
		CHECK(menu_map_vote_move(7, 6, 1, 0, 1) == NONE, "lobby below seventh");
		CHECK(menu_map_vote_move(7, NONE, 0, 0, -1) == 6, "lobby to seventh");
		CHECK(menu_map_vote_move(8, 3, 3, 0, 1) == 7, "eighth choice unreachable");
		CHECK(menu_map_vote_move(8, 7, 3, 1, 0) == 4, "fourth column wrap");
		CHECK(menu_map_vote_move(8, NONE, 3, 0, -1) == 7, "lost fourth column");
	}
	else if (!strcmp(argv[1], "session"))
	{
		map_vote_lobby_check();
		map_vote_lobby_check();
		CHECK(opens == 1 && map_vote_open(), "same ballot opened twice");
		heard.session++;
		map_vote_lobby_check();
		CHECK(opens == 2, "rejoining another server with an identical round");
	}
	else if (!strcmp(argv[1], "winner"))
	{
		heard.count = 8;
		heard.winner = 7;
		map_vote_lobby_check();
		CHECK(!opens && !map_vote_open(), "offered voting after lock");
		map_vote_update(&list);
		CHECK(focused_row(&list) == 7 && !closes, "winner skipped");
		now += 3000;
		map_vote_update(&list);
		heard.count = 0;
		map_vote_update(&list);
		CHECK(closes == 1, "must return exactly once");
	}
	else if (!strcmp(argv[1], "gametypes"))
	{
		vote_gametype("ctf", FALSE, type);
		CHECK(!wcscmp(type, L"CAPTURE THE FLAG"), "detail panel abbreviation");
		vote_gametype("king", TRUE, type);
		CHECK(!wcscmp(type, L"KOTH"), "grid abbreviation");
		vote_gametype("team_slayer", FALSE, type);
		CHECK(!wcscmp(type, L"TEAM SLAYER"), "identifier in place of name");
	}
	else if (!strcmp(argv[1], "pictures"))
	{
		rectangle2d box = {440, 96, 580, 210};

		menu_map_picture("custom_maps\\two", &box);
		CHECK(sampled.x1 == 139 && sampled.y1 == 113, "black padding inside the placeholder border");
		menu_map_picture("campaign", &box);
		CHECK(sampled.x1 == 140 && sampled.y1 == 114, "campaign picture cropped");
		menu_map_picture("custom_maps\\one", &box);
		CHECK(!sampled.x1 && !sampled.y1, "CE picture cropped to the Xbox frame");
		menu_map_picture("mcc_maps\\one", &box);
		CHECK(sampled.x1 == 139 && sampled.y1 == 113, "missing MCC preview has a black edge");
		CHECK(menu_map_display_index("two") == 1, "stock ballot name");
		CHECK(menu_map_display_index("levels\\test\\one\\one") == 0, "full stock path");
		CHECK(menu_map_display_index("campaign") == 0x3002, "campaign picture");
		CHECK(menu_map_display_index("custom_maps\\one") == 0x4001, "custom picture");
		CHECK(menu_map_display_index("custom_maps\\two") == NONE, "missing custom picture");
		CHECK(menu_map_display_index("mcc_maps\\one") == MCC_MAPS_FIRST_DISPLAY_INDEX + 7, "MCC picture");
		CHECK(menu_map_display_index("mcc_maps\\two") == NONE, "missing MCC picture");
	}
	else if (!strcmp(argv[1], "menu-clock"))
	{
		struct network_game game = {0};

		network_game_reset_for_next_round(&game, FALSE);
		CHECK(stops == 1, "left a gameplay clock running");
		game.local_data.game_objects_loaded = TRUE;
		network_game_reset_for_next_round(&game, TRUE);
		CHECK(menu && stops == 1, "stopped the menu scene after loading it");
		dedicated = TRUE;
		network_game_reset_for_next_round(&game, FALSE);
		CHECK(stops == 2, "changed the dedicated server's reset");
	}
	else CHECK(FALSE, "unknown case");
	return 0;
}
