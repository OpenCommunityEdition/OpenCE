/*
MAP_VOTE_MENU.C

Run the menu against a client's successive ballot snapshots.
*/

#include "harness.h"
#include <wchar.h>
#include <stdlib.h>
#include <math.h>

#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(a,b,c) MIN(MAX(a,b),c)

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

#define pc_menu_tag(tag) ((tag) == 1)
#define ui_play_audio_feedback_sound(sound) ((void)0)
#define named(widget, name, index) ((widget)->child)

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
#define config_boolean(key) (!strcmp(key, "network.map_download"))
#define mcc_level_name(path) (!strncmp(path, "mcc_maps\\", 9))
#define mcc_maps_find(path) (!strcmp(path, "mcc_maps\\one") ? 7 : NONE)
#define custom_edition_level_name(path) (!strncmp(path, "custom_maps\\", 12))
#define custom_edition_maps_find_name(name) (!strcmp(name, "one") ? 0x4001 : NONE)
#define custom_edition_maps_level_name(index) ((index) == 0x4001 ? "custom_maps\\one" : NULL)
#define custom_edition_maps_display_index(path) (!strcmp(path, "custom_maps\\one") ? 0x4001 : \
	!strcmp(path, "campaign") ? 0x3002 : NONE)
#ifndef _WIN32
#define _stricmp strcmp
#endif

static struct bitmap_data { short width, height; } panel_bitmap;
static struct bitmap_data *menu_panel_bitmap(char const *name, short frame) { return &panel_bitmap; }
/* only the Xbox atlas has padding around each picture */
static struct bitmap_data picture_bitmap = {256, 256};
#define tag_loaded(group, name) 1
#define mcc_menu_preview_index(tag, frame) ((frame) == MCC_MAPS_FIRST_DISPLAY_INDEX + 7 ? 7 : NONE)
#define mcc_menu_preview_bitmap(index, source) NULL
#define custom_edition_maps_campaign_level(frame) ((frame) == 0x3002 ? 2 : NONE)
#define custom_edition_maps_picture(tag, frame) ((*(frame) == 0x4001 || *(frame) == 0x3002) ? &picture_bitmap : NULL)
static boolean separate_placeholder;
#define bitmap_group_get_bitmap_from_sequence(tag, sequence, frame) (separate_placeholder ? &panel_bitmap : &picture_bitmap)

static rectangle2d connection;
static rectangle2d arrows[6];
static int arrow_count, shadows, glyphs;
static rectangle2d thumbnail, last_line;
static char const *picture_style = "default";
static rectangle2d borders[4], drawn, crop;
static struct bitmap_data artwork = {512, 256};
static int sides;
static char const *config_string(char const *key)
{
	CHECK(!strcmp(key, "display.map_thumbnail_style"), "wrong setting");
	return picture_style;
}
static void draw_quad(rectangle2d *box, unsigned long color)
{
	CHECK(sides < 4 && color == 0x8556AFF3UL, "wrong outline");
	borders[sides++] = *box;
}
static void draw_bitmap_in_rect(struct bitmap_data *bitmap, rectangle2d *box, rectangle2d *source,
	void *clip, unsigned long color, void *parameters, boolean no_plasma)
{
	if (bitmap == &picture_bitmap)
	{
		CHECK(source->x1 == 139 && source->y1 == 113, "atlas padding");
		drawn = *box;
		return;
	}
	if (!source)
	{
		CHECK(bitmap == &panel_bitmap && (color & 0xFFFFFF) == 0x000A1E && color >> 24, "wrong glyph shadow");
		CHECK(box->x0 >= thumbnail.x0 && box->x1 <= thumbnail.x1 &&
			box->y0 >= thumbnail.y0 && box->y1 <= thumbnail.y1, "shadow outside picture");
		shadows++;
		return;
	}
	CHECK(arrow_count < 6, "too many chevrons");
	arrows[arrow_count++] = *box;
}

static void ui_widget_port_draw_portrait(struct bitmap_data *bitmap, rectangle2d *box, rectangle2d *source)
{
	if (bitmap == &artwork)
	{
		crop = *source;
		drawn = *box;
	}
	else
		draw_bitmap_in_rect(bitmap, box, source, NULL, 0xFFFFFFFF, NULL, TRUE);
}

static void ui_widget_port_draw_panel_section(struct bitmap_data *bitmap, rectangle2d *box, rectangle2d *source)
{
	CHECK(box->x0 < 387 && box->x1 > 400, "gap in connection");
	if (source->y0 == 12)
	{
		CHECK(box->x1 == 403, "filtered preview border visible in connection");
		CHECK(box->y0 == connection.y0 + 2 && box->y1 == connection.y1 - 2, "fill misses end of join");
	}
	else
		CHECK(box->x1 == (box->y0 == 83 || box->y1 == 396 ? 412 : 402), "stroke overshoots preview border");
	CHECK(box->x1 - box->x0 == source->x1 - source->x0, "stretched border");
	if (box->y0 < connection.y0) connection.y0 = box->y0;
	if (box->y1 > connection.y1) connection.y1 = box->y1;
}

#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
typedef unsigned int pixel32;
#define MENU_BLUE 0xFF2896FFUL
#define menus_map_display_name(map, text, length) ((text)[0] = 0)
#define menu_panel_draw(box) ((void)0)
#define menu_panel_footer(x, y) ((void)0)

static pixel32 title_color;
static short thumbnail_style, join_top, join_bottom;

struct dynamic_screen_vertex
{
	struct { real x, y; } position, texture_coordinates;
	pixel32 color;
};
struct rasterizer_dynamic_screen_geometry_parameters
{
	struct bitmap_data *map[1];
	struct { real i, j; } map_scale[1], map_texture_scale[1];
};
static boolean solid, feathered, bottom;
static rectangle2d corner_box;
static int corners;

static void check_corner(real x, real y)
{
	real dx = 8 - x, dy = 8 - y;

	if (x < 8 && y < 8)
	{
		/* (keep the picture within a twentieth of a menu unit of the inner edge) */
		CHECK(dx * dx + dy * dy >= 7.999f * 7.999f, "gap between picture and outline");
		CHECK(dx * dx + dy * dy <= 8.05f * 8.05f, "picture covers the outline");
		corners++;
	}
}

static void rasterizer_psuedo_dynamic_screen_quad_draw(struct rasterizer_dynamic_screen_geometry_parameters *p,
	struct dynamic_screen_vertex *quad)
{
	int i;

	CHECK(p->map[0] == &picture_bitmap, "wrong bitmap");
	if (corner_box.x1)
	{
		real left = (quad[0].position.x + quad[3].position.x) * 0.5f;
		real right = (quad[1].position.x + quad[2].position.x) * 0.5f;
		real y = (quad[0].position.y + quad[3].position.y) * 0.5f;

		check_corner(left - corner_box.x0, y - corner_box.y0);
		if (thumbnail_style == MENU_THUMBNAIL_ROW)
			check_corner(left - corner_box.x0, corner_box.y1 - y);
		else
			check_corner(corner_box.x1 - right, y - corner_box.y0);
	}
	for (i = 0; i < 4; ++i)
	{
		real x = quad[i].position.x, y = quad[i].position.y;
		int alpha = quad[i].color >> 24;

		if (corner_box.x1)
		{
			check_corner(x - corner_box.x0, y - corner_box.y0);
			if (thumbnail_style == MENU_THUMBNAIL_ROW)
				check_corner(x - corner_box.x0, corner_box.y1 - y);
			else
				check_corner(corner_box.x1 - x, y - corner_box.y0);
		}

		if (separate_placeholder)
		{
			CHECK(quad[i].texture_coordinates.x >= -0.0001f && quad[i].texture_coordinates.x <= 1.0001f &&
				quad[i].texture_coordinates.y >= -0.0001f && quad[i].texture_coordinates.y <= 1.0001f,
				"sampled outside the local CE picture");
			continue;
		}
		CHECK(quad[i].texture_coordinates.x >= -0.0001f && quad[i].texture_coordinates.x <= 139.001f / 256 &&
			quad[i].texture_coordinates.y >= -0.0001f && quad[i].texture_coordinates.y <= 113.001f / 256,
			"sampled atlas padding");
		if (y > 146.59f && y < 146.61f && alpha == 255) solid = TRUE;
		if (x == 402 && y > 100 && y < 135 && !alpha) feathered = TRUE;
		if (y == 261 && !alpha) bottom = TRUE;
	}
}

static void record_thumbnail(char const *map, rectangle2d const *box, short style, short top, short bottom)
{
	thumbnail = *box;
	thumbnail_style = style;
	join_top = top;
	join_bottom = bottom;
}

static void usnprintf(wchar_t *out, int size, wchar_t const *format, ...) { out[0] = 0; }
static rectangle2d glyph;
static wchar_t const *glyph_text;
static pixel32 glyph_color;
static short menu_panel_width(wchar_t const *text, boolean large, real scale)
{
	return (short)(wcslen(text) * 10 * scale + 0.5f);
}
#define MENU_PANEL_LEFT 0
#define menu_panel_label(box, text, large, alignment, scale, color) menu_panel_text(box, text, large, FALSE, scale, color)
static short menu_panel_text(rectangle2d const *box, wchar_t const *text, boolean large, boolean centered,
	real scale, pixel32 color)
{
	if (large && scale <= 0.62f)
	{
		glyphs++;
		glyph = *box;
		glyph_text = text;
		glyph_color = color;
	}
	else if (large && box->x0 > 400) title_color = color;
	last_line = *box;
	return 40;
}
static int glowing_names;
static void menu_panel_name(rectangle2d const *box, wchar_t const *text, short alignment,
	real scale, pixel32 color, boolean align_capitals, boolean selected)
{
	if (selected) glowing_names++;
	menu_panel_text(box, text, TRUE, alignment == MENU_PANEL_CENTER, scale, color);
}
static void menu_panel_prompt(rectangle2d const *box, short button, short port, wchar_t const *before,
	wchar_t const *after, boolean highlighted) {}

static boolean xbox_style;
static wchar_t const *vote_prompt;

static boolean menu_xbox_prompts(void)
{
	return xbox_style;
}

static boolean menu_xbox_prompt(rectangle2d bounds, short button, short port, wchar_t const *caption,
	boolean focused, real alpha, short alignment)
{
	CHECK(button == 0 && port == 1 && alignment == MENU_PANEL_CENTER, "wrong vote button or player");
	vote_prompt = caption;
	return TRUE;
}

static struct map_catalog *catalogue;
static int reading, requests, disposed;
static struct map_preview pending;

void map_repository_open_previews(int online)
{
	CHECK(!online, "ignored offline catalogue");
	reading = TRUE;
}
int map_repository_previews_active(void) { return reading; }
void map_repository_close(void) { reading = FALSE; }

struct map_catalog *map_repository_take(int *state)
{
	struct map_catalog *result = catalogue;

	catalogue = NULL;
	*state = REPOSITORY_CACHED;
	return result;
}

int map_repository_request(struct map_listing const *listing, int details)
{
	CHECK(!details && !strcmp(listing->filename, "Two.map"), "wrong ballot image");
	strcpy(pending.digest, listing->digest);
	requests++;
	return TRUE;
}

int map_repository_take_preview(struct map_preview *result)
{
	if (!pending.rgba)
		return FALSE;
	*result = pending;
	pending.rgba = NULL;
	return TRUE;
}

static void mods_picture_create(struct mod_picture *entry, unsigned char const *rgba,
	unsigned long width, unsigned long height)
{
	entry->bitmap = &artwork;
	set_rectangle2d(&entry->source, 0, 0, 512, 256);
}

static void mods_picture_dispose(struct mod_picture *entry)
{
	if (entry->bitmap)
		disposed++;
	entry->bitmap = NULL;
}

/* cseries.h redirects free to the game's tracking heap in debug builds. */
#define free(pointer) CHECK(FALSE, "preview sent %p to debug_free", (void *)(pointer))
#include "handlers.h"
#undef free

static void preview_catalogue(void)
{
	char const *names[] = { "ambiguous.map", "missing.map", "Two.map" };
	short row;

	catalogue = calloc(1, sizeof(*catalogue) + 3 * sizeof(struct map_listing));
	catalogue->authenticated = TRUE;
	catalogue->count = 3;
	for (row = 0; row < 3; row++)
	{
		struct map_listing *map = &catalogue->maps[row];

		strcpy(map->filename, names[row]);
		map->archived = TRUE;
		map->halomaps = row + 1;
		if (row != 1)
			strcpy(map->image, "view.jpg");
		map->digest[0] = 'a' + row;
	}
	catalogue->maps[0].shared_name = TRUE;
}

static void level_thumbnail(short screen, char const *level, rectangle2d const *box, short style)
{
	menu_lobby_thumbnail(screen, level, menu_ce_preview_name(level), box, style);
}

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
	if (!strcmp(argv[1], "servers"))
	{
		rectangle2d card = { 10, 10, 93, 77 };
		char const *name = browser_ce_preview("two", P2P_MAP_CE);
		char clipped[P2P_LISTING_MAP_SIZE + 1];

		memset(clipped, 'a', sizeof(clipped) - 1);
		clipped[sizeof(clipped) - 1] = 0;
		CHECK(name && !browser_ce_preview("two", P2P_MAP_UNKNOWN) &&
			!browser_ce_preview("two", P2P_MAP_MCC) && !browser_ce_preview("two", P2P_MAP_XBOX) &&
			!browser_ce_preview(clipped, P2P_MAP_CE), "guessed a CE filename");
		separate_placeholder = TRUE;
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, NULL, name, &card, MENU_THUMBNAIL_ROW);
		menu_map_previews_dispose(MENU_PREVIEW_BROWSER);
		CHECK(!reading && !previews.screen, "closing while scrolling kept the preview open");
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\one", &card, MENU_THUMBNAIL_PREVIEW);
		CHECK(!reading, "ignored local lobby art");
		menu_map_previews_dispose(MENU_PREVIEW_LOBBY);
		preview_catalogue();
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, NULL, name, &card, MENU_THUMBNAIL_ROW);
		CHECK(!reading, "opened the catalogue while scrolling");
		now += 250;
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, NULL, name, &card, MENU_THUMBNAIL_ROW);
		CHECK(reading && requests == 1, "no preview for the selected internet game");
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, NULL, "missing", &card, MENU_THUMBNAIL_ROW);
		pending.rgba = malloc(4);
		now += 250;
		menu_lobby_thumbnail(MENU_PREVIEW_BROWSER, NULL, "missing", &card, MENU_THUMBNAIL_ROW);
		CHECK(!previews.entries[0].picture.bitmap && !pending.rgba && requests == 1,
			"showed the previous server's picture");
		level_thumbnail(MENU_PREVIEW_BROWSER, "custom_maps\\TWO", &card, MENU_THUMBNAIL_BORDERED);
		now += 250;
		level_thumbnail(MENU_PREVIEW_BROWSER, "custom_maps\\TWO", &card, MENU_THUMBNAIL_BORDERED);
		CHECK(requests == 2 && previews.catalog, "did not reuse the catalogue for system link");
		pending.rgba = malloc(4);
		level_thumbnail(MENU_PREVIEW_BROWSER, "custom_maps\\TWO", &card, MENU_THUMBNAIL_BORDERED);
		CHECK(sides == 4 && lobby_browser_map_state(name, P2P_MAP_CE) == P2P_LOBBY_MAP_DOWNLOADABLE,
			"preview changed installation state or lost its border");
		preview_catalogue();
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\two", &card, MENU_THUMBNAIL_PREVIEW);
		menu_map_previews_dispose(MENU_PREVIEW_BROWSER);
		CHECK(requests == 3 && reading && disposed == 1, "browser closed the lobby's preview");
		pending.rgba = malloc(4);
		sides = 0;
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\two", &card, MENU_THUMBNAIL_BORDERED);
		CHECK(sides == 4, "missing lobby picture");
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\one", &card, MENU_THUMBNAIL_PREVIEW);
		CHECK(disposed == 2 && requests == 3, "rotation retained a stale picture");
		menu_map_previews_dispose(MENU_PREVIEW_LOBBY);
		CHECK(!reading && !previews.catalog, "lobby kept its catalogue");

		preview_catalogue();
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\two", &card, MENU_THUMBNAIL_PREVIEW);
		CHECK(requests == 4 && reading, "no preview before join");
		map_repository_close();
		preview_catalogue();
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\two", &card, MENU_THUMBNAIL_PREVIEW);
		CHECK(requests == 5 && reading, "cancelled join left a preview stuck");
		strcpy(pending.digest, "different");
		pending.rgba = malloc(4);
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\two", &card, MENU_THUMBNAIL_PREVIEW);
		CHECK(!previews.entries[0].picture.bitmap, "accepted another version's picture");
		menu_map_previews_dispose(MENU_PREVIEW_LOBBY);

		preview_catalogue();
		catalogue->authenticated = FALSE;
		level_thumbnail(MENU_PREVIEW_LOBBY, "custom_maps\\two", &card, MENU_THUMBNAIL_PREVIEW);
		CHECK(!reading && requests == 5, "used an unsigned listing for a lobby picture");
		menu_map_previews_dispose(MENU_PREVIEW_LOBBY);
		return 0;
	}
	if (!strcmp(argv[1], "community"))
	{
		rectangle2d card = { 10, 10, 93, 77 };

		separate_placeholder = TRUE;
		heard.count = 6;
		strcpy(heard.map_names[0], "custom_maps\\two");
		strcpy(heard.map_names[1], "custom_maps\\TWO");
		strcpy(heard.map_names[2], "mcc_maps\\two");
		strcpy(heard.map_names[3], "two");
		strcpy(heard.map_names[4], "custom_maps\\ambiguous");
		strcpy(heard.map_names[5], "custom_maps\\missing");
		map_vote_update(&list);
		CHECK(!reading, "a legacy display name opened the repository");
		heard.has_level_names = TRUE;
		preview_catalogue();
		map_vote_update(&list);
		CHECK(reading && requests == 1 && previews.count == 3, "missing or duplicate ballot lookup");
		map_vote_update(&list);
		CHECK(reading && requests == 1, "second request before the worker replied");
		pending.rgba = malloc(4);
		map_vote_update(&list);
		CHECK(!reading && requests == 1 && preview_for("TWO.map")->picture.bitmap == &artwork,
			"no preview for a missing map");
		vote_thumbnail(heard.map_names[0], &card, MENU_THUMBNAIL_BORDERED, NULL);
		CHECK(sides == 4 && drawn.x0 >= card.x0 && drawn.x1 <= card.x1, "ballot did not draw the image");
		heard.round++;
		heard.count = 3;
		strcpy(heard.map_names[0], "two");
		strcpy(heard.map_names[1], "mcc_maps\\two");
		strcpy(heard.map_names[2], "custom_maps\\one");
		map_vote_update(&list);
		CHECK(!reading && disposed == 1 && !previews.count, "stale preview in a new vote");
		return 0;
	}
	if (!strcmp(argv[1], "glyphs"))
	{
		rectangle2d line = { 100, 20, 301, 37 }, panel = {400, 83, 620, 396}, card;
		int format, style;
		wchar_t const *labels[] = { L"?", L"XBX", L"CE", L"MCC" };

		strcpy(heard.map_names[0], "first");
		strcpy(heard.map_names[1], "custom_maps\\first");
		strcpy(heard.map_names[2], "mcc_maps\\123\\first");
		CHECK(vote_map_format(&heard, 0) == P2P_MAP_UNKNOWN, "a short legacy name is ambiguous");
		heard.has_level_names = TRUE;
		CHECK(vote_map_format(&heard, 0) == P2P_MAP_XBOX && vote_map_format(&heard, 1) == P2P_MAP_CE &&
			vote_map_format(&heard, 2) == P2P_MAP_MCC, "same map name in different catalogues");
		for (format = 0; format < 4; format++)
		{
			browser_map_label(line, format, L"First", 0.94f, 0x332896FF);
			CHECK(!wcscmp(glyph_text, labels[format]) && (glyph_color >> 24) == 0x33, "wrong glyph or fade");
			CHECK(glyph.x0 == line.x0 && glyph.x1 == line.x0 + MENU_MAP_GLYPH_WIDTH &&
				glyph.y0 == line.y0 && glyph.y1 == line.y1 && !shadows, "browser glyph moved");
			CHECK(last_line.x0 == glyph.x1 + MENU_MAP_GLYPH_GAP, "map column moved");
		}
		for (style = 0; style < 2; style++)
		{
			picture_style = style ? "original" : "default";
			for (count = 2; count <= 8; count++)
			{
				heard.count = count;
				heard.has_level_names = count <= 6;
				for (row = 0; row < count; row++)
				{
					menu_map_vote_bounds(count, row, &card);
					glyphs = shadows = 0;
					menu_map_vote_choice(&card, &heard, row, FALSE);
					CHECK(glyphs == 1 && shadows && glyph.x0 == thumbnail.x0 + 7 &&
						glyph.y0 == thumbnail.y0 + 7, "choice missing corner glyph or shadow");
					CHECK(!wcscmp(glyph_text, labels[vote_map_format(&heard, row)]), "wrong map format");
					glyphs = shadows = 0;
					menu_map_vote_details(&panel, &heard, row, FALSE, 0, 500);
					CHECK(glyphs == (count >= 6) && !!shadows == (count >= 6), "wrong preview glyph visibility");
					if (count >= 6)
						CHECK(glyph.x0 == thumbnail.x0 + 7 && glyph.y0 == thumbnail.y0 + 7, "preview glyph moved");
				}
			}
		}
	}
	else if (!strcmp(argv[1], "scroll"))
	{
		struct widget_instance screen = {0};

		screen.name = "map_vote_screen";
		screen.child = &list;
		map_vote_update(&list);
		CHECK(!pc_menu_map_vote_scroll(&screen, -1), "took the wheel from a map's own screen");
		CHECK(focused_row(&list) == 0, "moved a custom menu's focus");
		screen.definition_tag_index = 1;
		CHECK(pc_menu_map_vote_scroll(&screen, -1) && focused_row(&list) == 1, "ballot lost wheel focus");
	}
	else if (!strcmp(argv[1], "bounds"))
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
		rectangle2d card, score;
		short width;

		CHECK(!wcscmp(vote_label(0), L"votes") && !wcscmp(vote_label(1), L"vote") &&
			!wcscmp(vote_label(2), L"votes") && !wcscmp(vote_label(128), L"votes"), "vote label");
		for (count = 2; count <= 8; count++)
		{
			heard.count = count;
			menu_map_vote_bounds(count, count - 1, &card);
			arrow_count = 0;
			glowing_names = 0;
			menu_map_vote_choice(&card, &heard, count - 1, FALSE);
			CHECK(!glowing_names, "inactive map name glows");
			CHECK(!arrow_count, "arrows on inactive choice");
			menu_map_vote_choice(&card, &heard, count - 1, TRUE);
			CHECK(glowing_names == 1, "focused map name must glow");
			CHECK(arrow_count == (count >= 6 ? 6 : 0), "arrows belong on grids only");
			if (count < 6)
				continue;
			score = last_line;
			CHECK(score.y0 >= thumbnail.y1 && score.y1 < card.y1, "tally outside card");
			CHECK(score.x1 - score.x0 >= 40 && score.x0 + score.x1 == card.x0 + card.x1, "tally off centre");
			for (width = 32; width <= score.x1 - score.x0; width++)
			{
				short edge = card.x0 + (card.x1 - card.x0 - width) / 2;

				arrow_count = 0;
				vote_arrows(&card, &score, width);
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
				if (row < count)
				{
					rectangle2d card;

					menu_map_vote_bounds(count, row, &card);
					arrow_count = 0;
					menu_map_vote_choice(&card, &heard, row, TRUE);
					CHECK(thumbnail.x0 == card.x0 + 2 && thumbnail.y0 == card.y0 + 2, "inset choice");
					CHECK(thumbnail_style == (count >= 6 ? MENU_THUMBNAIL_TILE : MENU_THUMBNAIL_ROW),
						"wrong fade direction");
					if (count >= 6)
						CHECK(thumbnail.x1 == card.x1 - 2 && thumbnail.y1 < card.y1, "grid image width");
					else
						CHECK(thumbnail.y1 == card.y1 - 2 && thumbnail.x1 == card.x0 + 140, "list image height");
				}
				menu_map_vote_details(&preview, &heard, map_vote_screen.preview, map_vote_screen.choice_focused,
					0, now - map_vote_screen.preview_since);
				CHECK(thumbnail.x0 == 402 && thumbnail.x1 == 618 && thumbnail.y0 == 85 && thumbnail.y1 == 261,
					"preview left an inset or crossed the panel outline");
				CHECK(thumbnail_style == MENU_THUMBNAIL_PREVIEW, "wrong preview fade");
				if (count >= 6 || row == count)
					CHECK(!connection.y1 && !join_top && !join_bottom, "joined the grid or the lobby button");
				else
					CHECK(join_top == connection.y0 && join_bottom == connection.y1 &&
						connection.y0 == rows[row].vertical_offset &&
						connection.y1 == connection.y0 + targets[row].y1, "connection left on another row");
			}
		}
	}
	else if (!strcmp(argv[1], "preview"))
	{
		rectangle2d panel = {400, 83, 620, 396};

		heard.chosen = 2;
		list.focused_child = &rows[2];
		now = 100;
		map_vote_update(&list);
		menu_map_vote_details(&panel, &heard, map_vote_screen.preview, TRUE, 0, now - map_vote_screen.preview_since);
		CHECK(title_color == 0x332896FFUL, "title disappeared on focus");
		now += 215;
		list.focused_child = &rows[8];
		map_vote_update(&list);
		CHECK(!map_vote_screen.choice_focused && map_vote_screen.preview == 2, "lost vote on LOBBY");
		menu_map_vote_details(&panel, &heard, map_vote_screen.preview, FALSE, 0, now - map_vote_screen.preview_since);
		CHECK(title_color == MENU_BLUE, "restarted fade on the same choice");
		list.focused_child = &rows[3];
		map_vote_update(&list);
		CHECK(map_vote_screen.preview_since == now, "did not restart fade after changing focus");
		CHECK(!vote_prompt, "Xbox prompt on the default ballot");
		xbox_style = TRUE;
		menu_map_vote_details(&panel, &heard, 2, TRUE, 1, 500);
		CHECK(vote_prompt && !wcscmp(vote_prompt, L"VOTE"), "wrong prompt for the current vote");
		menu_map_vote_details(&panel, &heard, 3, TRUE, 1, 500);
		CHECK(vote_prompt && !wcscmp(vote_prompt, L"CHANGE VOTE"), "wrong prompt for another choice");
		heard.winner = 3;
		vote_prompt = NULL;
		menu_map_vote_details(&panel, &heard, 3, TRUE, 1, 500);
		CHECK(!vote_prompt, "winner still offers a vote");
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
		CHECK(map_vote_lobby_check() && map_vote_lobby_check(), "open ballot stays available");
		CHECK(opens == 1 && map_vote_open(), "same ballot opened twice");
		heard.session++;
		map_vote_lobby_check();
		CHECK(opens == 2, "rejoining another server with an identical round");
	}
	else if (!strcmp(argv[1], "winner"))
	{
		heard.count = 8;
		heard.winner = 7;
		CHECK(!map_vote_lobby_check(), "winner hides the vote button");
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
	else if (!strcmp(argv[1], "original"))
	{
		rectangle2d card, panel = {400, 83, 620, 396};

		picture_style = "original";
		for (count = 2; count <= 8; count++)
		{
			heard.count = count;
			for (row = 0; row < count; row++)
			{
				arrow_count = 0;
				menu_map_vote_bounds(count, row, &card);
				menu_map_vote_choice(&card, &heard, row, TRUE);
				CHECK(thumbnail_style == MENU_THUMBNAIL_BORDERED, "missing picture border");
				CHECK(thumbnail.x0 > card.x0 + 2 && thumbnail.x1 < card.x1 - 2 &&
					thumbnail.y0 > card.y0 + 2 && thumbnail.y1 < (count < 6 ? card.y1 - 2 : last_line.y0), "card inset");
				CHECK(arrow_count == (count >= 6 ? 6 : 0), "original ballot focus");
			}
			connection.y0 = 480;
			connection.y1 = 0;
			menu_map_vote_details(&panel, &heard, 0, TRUE, 0, 500);
			CHECK(thumbnail_style == MENU_THUMBNAIL_BORDERED && thumbnail.x0 == 440 && thumbnail.y0 == 96 &&
				thumbnail.x1 == 579 && thumbnail.y1 == 209, "wrong preview inset");
		}
		menu_map_thumbnail("bloodgulch", &thumbnail, MENU_THUMBNAIL_BORDERED, 0, 0);
		CHECK(!memcmp(&drawn, &thumbnail, sizeof(drawn)) && sides == 4, "missing bordered picture");
		CHECK(borders[0].y1 == drawn.y0 && borders[1].y0 == drawn.y1 &&
			borders[2].x1 == drawn.x0 && borders[3].x0 == drawn.x1, "border does not wrap picture");
	}
	else if (!strcmp(argv[1], "thumbnail-style"))
	{
		rectangle2d card = { 75, 77, 235, 401 }, strip = { 13, 108, 386, 160 }, box;
		short style;

		for (row = 0; row < 2; row++)
		{
			picture_style = row ? "original" : "default";
			box = mods_preview_bounds(card, &style);
			CHECK(style == (row ? MENU_THUMBNAIL_BORDERED : MENU_THUMBNAIL_PREVIEW), "side preview style");
			box = mods_card_picture_bounds(card, &style);
			CHECK(style == (row ? MENU_THUMBNAIL_BORDERED : MENU_THUMBNAIL_TILE), "card style");
			CHECK(!row || (box.x0 == 85 && box.y0 == 87 && box.x1 == 225 && box.y1 == 201), "card inset");
			mods_picture_number(box, L"#1");
			CHECK(last_line.y0 > box.y0 && last_line.y1 < box.y1 && last_line.x0 > box.x0, "number outside card art");
			for (count = 94; count <= 116; count += 22)
			{
				box = mods_row_picture_bounds(strip, count, &style);
				CHECK(style == (row ? MENU_THUMBNAIL_BORDERED : MENU_THUMBNAIL_ROW), "filmstrip style");
				CHECK(box.y0 > strip.y0 && box.y1 < strip.y1 && box.x0 > strip.x0 &&
					box.x1 <= strip.x0 + count, "picture outside row");
				if (row)
					CHECK(box.y0 == strip.y0 + 7 && box.y1 == strip.y1 - 7, "cramped row border");
				else
				{
					mods_picture_number(box, L"#12");
					CHECK(last_line.y0 > box.y0 && last_line.y1 < box.y1 && last_line.x0 > box.x0, "number outside row art");
				}
			}
		}
	}
	else if (!strcmp(argv[1], "artwork"))
	{
		rectangle2d frame = { 85, 87, 225, 201 };
		struct mod_picture picture = { 0, &artwork, { 0, 0, 454, 256 } };

		mods_picture_draw(&picture, frame, MENU_THUMBNAIL_BORDERED, NULL);
		CHECK(sides == 4 && !memcmp(&drawn, &frame, sizeof(frame)), "letterboxed wide picture");
		CHECK(crop.x0 == 70 && crop.x1 == 384 && !crop.y0 && crop.y1 == 256, "wide crop off centre");
		CHECK(!picture.source.x0 && picture.source.x1 == 454, "changed cached picture");
		sides = 0;
		picture.source.x1 = 128;
		mods_picture_draw(&picture, frame, MENU_THUMBNAIL_BORDERED, NULL);
		CHECK(sides == 4 && !memcmp(&drawn, &frame, sizeof(frame)), "pillarboxed tall picture");
		CHECK(crop.y0 == 76 && crop.y1 == 180 && !crop.x0 && crop.x1 == 128, "tall crop off centre");
	}
	else if (!strcmp(argv[1], "corners"))
	{
		for (count = 2; count <= 8; count++)
		{
			rectangle2d card;

			heard.count = count;
			menu_map_vote_bounds(count, 0, &card);
			menu_map_vote_choice(&card, &heard, 0, FALSE);
			corner_box = thumbnail;
			corners = 0;
			menu_map_thumbnail("bloodgulch", &corner_box, thumbnail_style, 0, 0);
			CHECK(corners >= 2, "missing rounded card corners");
		}
		set_rectangle2d(&corner_box, 402, 85, 618, 261);
		corners = 0;
		menu_map_thumbnail("bloodgulch", &corner_box, MENU_THUMBNAIL_PREVIEW, 0, 0);
		CHECK(corners >= 2, "missing rounded preview corners");
	}
	else if (!strcmp(argv[1], "fade"))
	{
		rectangle2d box = {402, 85, 618, 261};

		menu_map_thumbnail("bloodgulch", &box, MENU_THUMBNAIL_PREVIEW, 0, 0);
		CHECK(solid && bottom && !feathered, "preview must fade from 35 percent down");
		menu_map_thumbnail("bloodgulch", &box, MENU_THUMBNAIL_PREVIEW, 83, 153);
		CHECK(feathered, "hard edge at the selected row");
	}
	else if (!strcmp(argv[1], "pictures"))
	{
		rectangle2d sampled;

		picture_bitmap.width = 512;

		CHECK(menu_map_picture(menu_map_display_index("custom_maps\\two"), &sampled) == &picture_bitmap, "missing picture");
		CHECK(sampled.x1 == 139 && sampled.y1 == 113, "black padding inside the placeholder border");
		CHECK(menu_map_picture(menu_map_display_index("campaign"), &sampled) == &picture_bitmap, "missing picture");
		CHECK(sampled.x1 == 140 && sampled.y1 == 114, "campaign picture cropped");
		CHECK(menu_map_picture(menu_map_display_index("custom_maps\\one"), &sampled) == &picture_bitmap, "missing picture");
		CHECK(sampled.x1 == 512 && sampled.y1 == 256, "CE picture cropped to the Xbox frame");
		CHECK(menu_map_picture(menu_map_display_index("mcc_maps\\one"), &sampled) == &picture_bitmap, "missing picture");
		CHECK(sampled.x1 == 139 && sampled.y1 == 113, "missing MCC preview has a black edge");
		CHECK(menu_map_display_index("two") == 1, "stock ballot name");
		CHECK(menu_map_display_index("levels\\test\\one\\one") == 0, "full stock path");
		CHECK(menu_map_display_index("campaign") == 0x3002, "campaign picture");
		CHECK(menu_map_display_index("custom_maps\\one") == 0x4001, "custom picture");
		CHECK(menu_map_display_index("custom_maps\\two") == NONE, "missing custom picture");
		CHECK(menu_map_display_index("mcc_maps\\one") == MCC_MAPS_FIRST_DISPLAY_INDEX + 7, "MCC picture");
		CHECK(menu_map_display_index("mcc_maps\\two") == NONE, "missing MCC picture");
		CHECK(lobby_browser_map_state("mcc_maps\\one", P2P_MAP_UNKNOWN) == P2P_LOBBY_MAP_INSTALLED, "installed MCC game");
		CHECK(lobby_browser_map_state("mcc_maps\\two", P2P_MAP_UNKNOWN) == P2P_LOBBY_MAP_MISSING, "same name as a stock map");
		CHECK(lobby_browser_map_state("custom_maps\\two", P2P_MAP_UNKNOWN) == P2P_LOBBY_MAP_DOWNLOADABLE, "missing custom game");
		CHECK(!strcmp(browser_map_level("one", P2P_MAP_CE), "custom_maps\\one"), "wrong CE picture");
		CHECK(!browser_map_level("two", P2P_MAP_CE) && !browser_map_level("one", P2P_MAP_MCC), "ambiguous title");
		CHECK(menu_map_picture(NONE, &sampled) == &picture_bitmap && sampled.x1 == 139, "missing browser placeholder");
		CHECK(lobby_browser_map_state("one", P2P_MAP_CE) == P2P_LOBBY_MAP_INSTALLED, "installed CE game");
		CHECK(lobby_browser_map_state("two", P2P_MAP_CE) == P2P_LOBBY_MAP_DOWNLOADABLE, "CE shared a stock name");
		CHECK(lobby_browser_map_state("one", P2P_MAP_MCC) == P2P_LOBBY_MAP_MISSING, "MCC title borrowed a stock map");
		CHECK(lobby_browser_map_state("campaign", P2P_MAP_UNKNOWN) == P2P_LOBBY_MAP_INSTALLED, "stock campaign game");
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
