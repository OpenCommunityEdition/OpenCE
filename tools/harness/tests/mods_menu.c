/*
MODS_MENU.C

The Mods list, its pending edits and the targets of the two tabs.
*/

#include "harness.h"
#include <wchar.h>

#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define PIN(a,b,c) MIN(MAX(a,b),c)
#define MENU_PANEL_CENTER 1
typedef struct { short x, y; } point2d;
typedef struct { short x0, y0, x1, y1; } rectangle2d;
struct widget_instance { char const *name; struct widget_instance *parent; long definition_tag_index; struct widget_instance *focused_child; };
static struct widget_instance list = { "mods_list", NULL, 0, NULL };
static struct widget_instance *active;
static struct { boolean initialized, initialization_thread; long current_system_milliseconds; } widget_globals;
struct port_mod { long position, saved_position; int disabled, saved_disabled, refusal; char const *folder; };
static struct
{
	long mod_count, ordered[32];
	struct port_mod mods[32];
} port_mods, stored;
static short focused, saved, applied, reverted;
static boolean xbox;
static short layout = 10;

#define pc_menu_tag(tag) ((tag) == 1)
#define gametype_selection_screen(screen) FALSE
#define ui_mouse_menu() active
static long incompatible = -1;
#define port_mods_status(index, text, size) ((index) == incompatible ? _port_mod_incompatible : 0)
struct port_mod_info { long map_count; char const *maps[12]; };
static int port_mods_info(long mod, struct port_mod_info *info)
{
	long i;

	for (i = 0; i < 12; i++)
		info->maps[i] = i == 11 ? "last" : "other";
	info->map_count = 12;
	return 1;
}
#define port_mods_revert() (port_mods = stored, reverted++)
#define port_mods_save() (stored = port_mods, saved++)
#define mods_apply() (applied++)
#define focus_row(parent, index) (focused = (index))
static struct widget_instance *named(struct widget_instance *screen, char const *name, short index) { return &list; }
#define ui_play_audio_feedback_sound(...) ((void)0)
#define menu_map_selection_rows() (xbox ? 3 : layout)
static short ui_offset;
#define halo_screen_ui_offset_current() ui_offset
#define mods_pictures_clear() ((void)0)

static boolean menu_xbox_selection(void) { return xbox; }
#define menu_xbox_prompts() menu_xbox_selection()
static boolean controller, bordered, keyboard_glyphs = TRUE;
#define menu_original_thumbnails() bordered
static wchar_t const *captions[16];
static rectangle2d caption_boxes[16];
#define CONTROLLER_START_SLOT 14
#define menu_controller_navigation(port) controller
static boolean caption(rectangle2d box, short slot, wchar_t const *label)
{
	CHECK(slot >= 0 && slot < 16, "invalid controller slot");
	captions[slot] = label;
	caption_boxes[slot] = box;
	return TRUE;
}
#define menu_controller_caption(box, button, port, label, ...) caption(box, button, label)
#define menu_button_glyph_tab(...) ((void)0)
#define menu_panel_name(box, text, align, scale, ...) ((void)(scale))
static short panel_bottom, text_bottom;
static short draw_text(rectangle2d const *box)
{
	text_bottom = box->y1;
	return 1;
}
#define menu_panel_text(box, ...) draw_text(box)
static short highlighted, plasma, highlight_x, highlight_y, caption_y;
#define menu_panel_bitmap(name, frame) (strstr(name, "text_button_background") ? ((frame) ? &artwork : &unknown) : NULL)
#define draw_bitmap_in_rect(bitmap, box, source, clip, color, params, plain) (plasma += !(plain))
#define ui_widget_port_draw_panel_section(bitmap, box, source) do { \
	CHECK((bitmap) == &artwork, "focused frame"); \
	highlighted++; plasma++; highlight_x = (box)->x0; highlight_y = (box)->y0; \
} while (0)
#define draw_gradient_quad(...) ((void)0)
#define menu_xbox_prompt(box, button, port, label, ...) ((void)(label))
#define menu_xbox_action(box, button, port, label, focused, ...) ((void)(focused), caption(box, button, label))
#define menu_panel_label(box, text, large, align, scale, color) do { \
	if (highlighted && (box)->x0 == highlight_x && (box)->y0 == highlight_y && !(large)) \
		caption_y = (box)->y0 + (box)->y1; \
} while (0)
#define menu_panel_action(box, button, port, label, focused) ((void)(focused), caption(*(box), button, label))
#define menu_panel_draw(box) (panel_bottom = (box)->y1)
#define menu_panel_join(...) ((void)0)
#define menu_selection_cards(selected, offset, count, arrows) ((void)(arrows))
#define mods_label(label, ...) ((label)->mod = 0)
#define mods_headings(...) ((void)0)
#define mods_preview(...) ((void)0)
#define mods_card(...) ((void)0)
#define mods_row(...) ((void)0)
struct mod_label { long mod; };
#define mods_lines(...) ((void)0)
#define menu_button_glyph_keyboard_active(port) keyboard_glyphs
#define ustrcat wcscat
#define menu_panel_width(s, large, scale) ((short)(wcslen(s) * 12))
#define mods_search_field(list, query, length) (typed ? typed : (query))

static short targets, row_targets;
static rectangle2d hit_rows[7];
static struct { rectangle2d bounds; short button; } target[16];

static void ui_widget_port_editor_target(struct widget_instance *widget, rectangle2d const *box)
{
	CHECK(widget == &list && row_targets < NUMBEROF(hit_rows), "bad row target");
	hit_rows[row_targets++] = *box;
}

static void ui_widget_port_button_target(struct widget_instance *widget, rectangle2d const *box, short button)
{
	CHECK(widget == &list && targets < NUMBEROF(target), "bad target");
	target[targets].bounds = *box;
	target[targets++].button = button;
}

/* Only the chosen mod's regular preview files may reach a decoder. */
#include "map_jpeg.h"
#include "bmp_files.h"
static char const *extension = "png";
static unsigned char encoded[256];
#define MAXIMUM_PATH_LENGTH 64
#define platform_data_root() "root"
static struct posix_file_information { unsigned long size_low, size_high; } preview;
static int link, short_read, opened;
typedef int SDL_IOStream;

static int posix_plain_entry(char const *path, int directory)
{
	char const *prefix = "root/mods/audio/preview.";

	if (directory)
	{
		CHECK(!strcmp(path, "root/mods/audio"), "mod directory");
		return link != 1;
	}
	CHECK(!strncmp(path, prefix, strlen(prefix)), "preview path");
	return link != 2 && !strcmp(path + strlen(prefix), extension);
}

#define posix_stat(path, file) (*(file) = preview, 0)
#define SDL_IOFromFile(path, mode) (opened++, &opened)
#define SDL_ReadIO(stream, bytes, size) (memcpy(bytes, encoded, size), (size) - short_read)
#define SDL_CloseIO(stream) ((void)0)

static unsigned char *png_decode_rgba(unsigned char const *bytes, unsigned long size, unsigned long maximum,
	unsigned long side, unsigned long decoded, unsigned long *width, unsigned long *height)
{
	CHECK(size == 16 && maximum == 4194304 && side == 2048 && decoded == 16777216, "preview bounds");
	return (unsigned char *)"pixels";
}

/* The CE list includes a stock level and a sidecar, neither a community map. */
#include "community_maps.h"
#include "map_download.h"
#define CUSTOM_EDITION_LEVEL_NAME_PREFIX "custom_maps\\"
#define CUSTOM_EDITION_MAXIMUM_LEVEL_NAME_LENGTH 63
#define csstrcasecmp strcmp
#define tag_name_strip_path(name) (name)
#define map_share_name_safe(name) (1)
#define custom_edition_maps_download_name(name) (strlen(name) <= 51 && strcmp(name, "stock"))
#define map_share_name_base_length(name) strlen(name)
static boolean online_setting;
#define config_boolean(name) (strcmp(name, "debug.null_renderer") && online_setting)
#define config_write_boolean(name, value) (online_setting = (value), 1)
enum { _resource_map_bitmaps = 1, _resource_map_sounds, _resource_map_locale, NUMBER_OF_RESOURCE_MAP_TYPES };
static unsigned long resources;
#define custom_edition_map_resource_maps_needed(name) ((void)(name), resources)
#define custom_edition_resource_map_file_path(type, path) ((void)(path), FALSE)
#define custom_edition_map_file_named(name, path) (strcpy(path, name), TRUE)
struct map_provider const map_repository_provider = { "provider", L"Provider", "", "" };
struct map_provider const map_metadata_sources[2] =
{
	{ "archive", L"Archive", "", "" }, { "second", L"Second", "", "" }
};
static int requests, busy, previews;
static char last_preview[65];
static int last_details;
static struct map_preview reply;
static int pictures_created;
#define mods_picture_dispose(picture) ((void)0)
#define mods_picture_create(...) (pictures_created++)
static struct bitmap_data { int unused; } artwork, unknown;
#define menu_map_picture(frame, source) ((frame) == 2 ? &artwork : &unknown)
int map_repository_request(struct map_listing const *listing, int details)
{
	previews++;
	last_details = details;
	strcpy(last_preview, listing->digest);
	return 1;
}
int map_repository_take_preview(struct map_preview *result)
{
	if (!reply.digest[0])
		return 0;
	*result = reply;
	memset(&reply, 0, sizeof(reply));
	return 1;
}
static char pressed;
static struct map_catalog *pending;
static int state;
static void mods_search_key(char key) { pressed = key; }
void map_repository_open(int online) { requests += online; }
void map_repository_close(void) { free(pending); pending = NULL; }
struct map_catalog *map_repository_take(int *status)
{
	struct map_catalog *next = pending;

	*status = state;
	pending = NULL;
	return next;
}
int map_repository_digest(char const *path, unsigned long bytes, char digest[65])
{
	if (busy)
		return 0;
	strcpy(digest, "first");
	return 1;
}

#define CUSTOM_EDITION_FOLDER_SIZE 64
#define SHORT_MIN (-32768)
#define SHORT_MAX 32767
#define MAP_LIGHT 0
#define MAP_BLUE 0
#define MENU_PANEL_RIGHT 2
static const struct custom_edition_folders
{
	int count;
	struct { char folder[64]; } maps[2];
} test_folders = { 2, { { "Friday" }, { "Friday" } } };
static short scans;
static boolean enabled = TRUE;
#define custom_edition_map_folders() (&test_folders)
#define halo_custom_edition_tag_cache() enabled
#define custom_edition_maps_browse() (scans++)
#define custom_edition_maps_count(campaign) (enabled ? (campaign ? 2 : 12) : 0)
#define custom_edition_maps_display_index_of(campaign, index) ((campaign ? 12 : 0) + index)
static int removed, verified, playing;
#define custom_edition_maps_stock(frame) ((frame) == 10 || (removed && (frame) == 2))
#define custom_edition_maps_sidecar_only(frame) ((frame) == 11)
#define custom_edition_maps_level_name(frame) (&"abcdefghijklmn"[frame])
#define custom_edition_maps_name(frame) ((frame) == 1 ? L"Arena" : L"Map")
#define custom_edition_maps_description(frame) L""

static boolean custom_edition_maps_location(short frame, char *folder, unsigned long *bytes, char const **version)
{
	*bytes = 100 - frame;
	*version = "00abc123";
	if (frame == 2)
		strcpy(folder, "Friday");
	return frame == 1;
}

static char const *typed;
static void mods_search_end(boolean keep);
#define map_row(map, ...) ((void)(map))
#define map_card(...) ((void)0)
#define map_preview(...) ((void)0)
#define CUSTOM_EDITION_MAP_DIRECTORY "custom_maps/"
#define CUSTOM_EDITION_CACHE_FILE_MAXIMUM_BYTES 0x30000000UL
#define system_milliseconds() 1000UL
#define draw_quad(rect, color) ((void)(rect), (void)(color))
static int transfer, started, installed, recorded, conflict, bad_header, full, mark_failed;

#define custom_edition_download_available(name) (!conflict)
#define custom_edition_maps_room(campaign) (!(campaign))
#define custom_edition_download_valid(path, bytes, checksum, campaign) (*(campaign) = full, !bad_header && (checksum) == 0x12345678)
#define downloaded_maps_mark(path) (recorded++, !mark_failed)
#define map_download_recover(root) ((void)0)
int map_download_start(struct map_catalog const *catalog, struct map_listing const *listing,
	char const *root, char const *folder)
{
	started++;
	return transfer = MAP_DOWNLOAD_RECEIVING;
}
int map_download_poll(struct map_download *file)
{
	file->received = 49;
	return transfer;
}
void map_download_cancel(void) { transfer = MAP_DOWNLOAD_IDLE; }
int map_download_install(void)
{
	CHECK(recorded && !mark_failed, "installed before recording");
	installed++;
	return 1;
}
#define custom_edition_cache_loaded_path() NULL
#define map_share_game_map_version(name, version) ((void)(version), playing)
#define map_share_downloading(name) FALSE
int map_download_managed(char const *root, char const *folder, char const *filename, unsigned long bytes)
{
	return installed && !strcmp(folder, "Friday") && !strcmp(filename, "cdefghijklmn.map") && bytes == 98;
}
int map_download_verify(void)
{
	verified++;
	transfer = MAP_DOWNLOAD_CHECKING;
	return 1;
}
int map_download_remove(void)
{
	CHECK(transfer == MAP_DOWNLOAD_VERIFIED, "removed before verification");
	removed++;
	return 1;
}
#define custom_edition_maps_local_description(frame) L""
#define widget_instance_get_topmost_parent(widget) active
#define ui_mouse_label_text_right(label, bounds) NONE
static int presses;
#define ui_mouse_press(button) (presses++, menu_mods_button(button))
#define event_for_this_widget 1
#define MAXIMUM_NUMBER_OF_LOCAL_PLAYERS 4
#define DPAD_EVENT_REPEAT_MILLISECONDS 250
#define _widget_event_dpad_up _gamepad_binary_button_dpad_up
#define _widget_event_dpad_right _gamepad_binary_button_dpad_right
enum { _event_type_button, _event_type_left_stick, _ui_mouse_target_button, _ui_mouse_target_deleted };
static long dpad_event_times[4][4];
static short ui_mouse_pointer_is_touch, ui_mouse_target_count, ui_mouse_dead_count, ui_mouse_dead_after[1];
static rectangle2d ui_mouse_dead_bounds[1];
static struct ui_mouse_target
{
	struct widget_instance *widget, *label;
	rectangle2d icon_bounds, label_bounds, bounds;
	short kind, button_index;
} ui_mouse_targets[16];
struct test_event
{
	short type, controller_index;
	struct { struct { short index, value; } button; point2d stick; } data;
};

/* The lobby uses the same worker as the tab. Supply its results a frame
at a time. A mismatch changes only the last byte of the file hash. */
#include "map_share_community.h"
#define MAP_SHARE_HASH_BYTES 32
#define tag_loaded(type, name) 1
#define ui_widget_load_by_name_or_tag(...) (&list)
#define ui_widget_port_go_back(widget) map_share_community_closed()
#define custom_edition_maps_look_again() (scans++)
#define map_share_map_hash_remember(path, hash) ((void)0)
#define map_share_piece_count(size) 1
#define map_share_pieces_hash(path, owner) ((void)0)
static byte supplied_hash[MAP_SHARE_HASH_BYTES];
#define map_share_file_hash_of_pieces(size, pieces, count, result) memcpy(result, supplied_hash, sizeof(supplied_hash))

static boolean map_share_pieces_hashed(long owner, byte **pieces, long *count, unsigned long *size)
{
	CHECK(owner == 8, "checked another download");
	*pieces = calloc(1, MAP_SHARE_HASH_BYTES);
	*count = 1;
	*size = 4000;
	return TRUE;
}

/* Measure characters in cells so an explicit break and a space can be
checked with the same line width. */
#define csmemcpy memcpy
static void draw_unicode_string_compute_bounds(rectangle2d const *bounds, wchar_t const *line,
	rectangle2d *text, rectangle2d *cursor)
{
	cursor->x0 = (short)(bounds->x0 + wcslen(line));
}

#include "under_test.inc"

static void mods_search_end(boolean keep)
{
	if (keep)
		menu_community_query(typed);
}

static short hit(short x, short y)
{
	point2d offset = { 7, 5 };
	struct mods_view view = { 0 };
	short i, result = NONE;

	view.count = (short)port_mods_count();
	view.focused_button = NONE;
	for (i = 0; i < MOD_ROWS; i++)
		view.rows[i] = &list;
	highlighted = plasma = caption_y = 0;
	memset(captions, 0, sizeof(captions));
	targets = row_targets = 0;
	menu_mods_draw(&list, offset, 0, &view);
	ui_mouse_target_count = targets;
	for (i = 0; i < targets; i++)
	{
		ui_mouse_targets[i].icon_bounds = target[i].bounds;
		ui_mouse_targets[i].kind = _ui_mouse_target_button;
		ui_mouse_targets[i].button_index = target[i].button;
		ui_mouse_targets[i].widget = &list;
	}
	ui_mouse_fit_button_targets();
	if (ui_mouse_pointer_is_touch)
	{
		struct ui_mouse_target *touched = ui_mouse_target_at(x, y);

		return touched ? touched->button_index : NONE;
	}
	for (i = 0; i < targets; i++)
	{
		rectangle2d box = target[i].bounds;

		if (x >= box.x0 && x < box.x1 && y >= box.y0 && y < box.y1)
		{
			CHECK(result == NONE, "overlapping targets");
			result = target[i].button;
		}
	}
	return result;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	struct widget_instance screen = { "mods_screen", NULL, 1, NULL };
	char name[32];
	struct widget_instance row = { name, &list, 1, NULL };
	long i, mod;

	snprintf(name, sizeof(name), "op_mod_%d", MOD_ROWS);
	stored.mod_count = NUMBEROF(stored.mods);
	for (i = 0; i < stored.mod_count; i++)
		stored.ordered[i] = stored.mods[i].position = stored.mods[i].saved_position = i;
	mods_screen_reset();
	mod = mod_at_place(mod_row_place(&row));
	CHECK(pc_menu_mods_active(&screen) && !pc_menu_mods_active(&list) && !pc_menu_mods_active(NULL), "screen");
	screen.definition_tag_index = 0;
	CHECK(!pc_menu_mods_active(&screen), "intercepted another map's widget");
	CHECK(!menu_mods_community() && !menu_mods_button(_gamepad_analog_button_a), "did not open on installed");
	if (!strcmp(case_name, "warning"))
	{
		rectangle2d bounds = { 3, 0, 20, 10 };
		wchar_t name[] = L"Missing map\rWideName.map\rCopy";
		wchar_t words[] = L"Missing map\r\nCopy";

		CHECK(!ui_widget_port_text_wrap(name, &bounds, 11), "missed wide file before break");
		CHECK(ui_widget_port_text_wrap(words, &bounds, 8) && !wcscmp(words, L"Missing\rmap\r\nCopy"),
			"last word before a line break");
		return 0;
	}
	if (!strncmp(case_name, "join-", 5))
	{
		point2d offset = { 0, 0 };
		byte hash[MAP_SHARE_HASH_BYTES] = { 1 };
		unsigned long received = 0;
		struct map_listing *map;
		short result;

		CHECK(map_share_community_update("Arena", 4000, hash, TRUE, 8, &received) == COMMUNITY_JOIN_HOST &&
			!requests, "offline join opened the catalogue");
		online_setting = TRUE;
		pending = calloc(1, sizeof(*pending) + sizeof(*map));
		pending->count = 1;
		map = pending->maps;
		strcpy(map->filename, "Arena.map");
		strcpy(map->version, "12345678");
		map->bytes = 4000;
		memset(map->share, '0', 64);
		map->share[1] = '1';
		CHECK(!offered_map(pending, map->filename, 4000, hash), "unsigned match");
		pending->authenticated = 1;
		hash[31] = 2;
		CHECK(!offered_map(pending, map->filename, 4000, hash), "matched only the short version");
		hash[31] = 0;
		CHECK(!offered_map(pending, "Other.map", 4000, hash) && !offered_map(pending, map->filename, 4001, hash),
			"wrong name or size");
		CHECK(map_share_community_update("Arena", 4000, hash, TRUE, 8, &received) == COMMUNITY_JOIN_WAIT &&
			prompt.view.available && prompt.view.resources && !started, "did not wait for a choice");
		if (!strcmp(case_name, "join-source"))
		{
			screen.name = "community_download";
			screen.definition_tag_index = 1;
			active = &screen;
			CHECK(pc_menu_mods_buttons(&screen) && !pc_menu_mods_active(&screen), "join screen input");
			menu_mods_hover(320, 310);
			menu_community_join_draw(&list, offset, 0);
			CHECK(targets == 3 && target[0].button == _gamepad_analog_button_a &&
				target[1].button == _gamepad_analog_button_x && target[2].button == _gamepad_analog_button_b &&
				target[0].bounds.y1 < target[1].bounds.y0 && target[1].bounds.y1 < target[2].bounds.y0 &&
				highlighted == 1 && highlight_y == target[1].bounds.y0, "join targets or hover");
			CHECK(caption_y == target[1].bounds.y0 + target[1].bounds.y1 - 2,
				"Host caption missed the visible outline");
			CHECK(target[0].bounds.y0 >= text_bottom + 12 && panel_bottom >= target[2].bounds.y1 + 12,
				"join choices crowded the resource notice or panel border");
			CHECK(target[0].bounds.x0 + target[0].bounds.x1 == 640 &&
				target[0].bounds.x1 - target[0].bounds.x0 == 152 &&
				target[1].bounds.x0 == target[2].bounds.x0 && target[1].bounds.x1 == target[2].bounds.x1 &&
				target[2].bounds.x0 == 266 && target[2].bounds.x1 == 374, "join button widths");
			ui_mouse_target_count = 0;
			click_miss();
			CHECK(!presses && !started, "miss accepted");
			controller = TRUE;
			targets = 0;
			prompt.view.resources = FALSE;
			menu_community_join_draw(&list, offset, 0);
			CHECK(targets == 3 && panel_bottom >= target[2].bounds.y1 + 12 &&
				caption_boxes[_gamepad_analog_button_a].y1 < caption_boxes[_gamepad_analog_button_x].y0 &&
				caption_boxes[_gamepad_analog_button_x].y1 < caption_boxes[_gamepad_analog_button_b].y0,
				"join captions without resource maps");
			map_share_community_action(COMMUNITY_JOIN_HOST);
			CHECK(map_share_community_update("Arena", 4000, hash, TRUE, 8, &received) == COMMUNITY_JOIN_HOST &&
				!started, "host choice opened a repository");
			map_share_community_end();
			return 0;
		}
		map_share_community_action(COMMUNITY_JOIN_DOWNLOAD);
		CHECK(map_share_community_update("Arena", 4000, hash, TRUE, 8, &received) == COMMUNITY_JOIN_WAIT &&
			started == 1 && received == 49 && !installed, "download not started");
		if (!strcmp(case_name, "join-cancel"))
		{
			menu_community_join_draw(&list, offset, 0);
			CHECK(targets == 1 && target[0].button == _gamepad_analog_button_b &&
				target[0].bounds.y0 == 300 && panel_bottom == 352, "transfer cancel moved");
			map_share_community_action(COMMUNITY_JOIN_CANCEL);
			CHECK(map_share_community_update("Arena", 4000, hash, TRUE, 8, &received) == COMMUNITY_JOIN_CANCEL,
				"cancel ignored");
			map_share_community_end();
			CHECK(!prompt.screen && !prompt.catalog && !transfer && !installed, "cancel left a transfer");
			return 0;
		}
		memcpy(supplied_hash, hash, sizeof(hash));
		if (!strcmp(case_name, "join-mismatch"))
			supplied_hash[31] = 1;
		transfer = MAP_DOWNLOAD_READY;
		result = map_share_community_update("Arena", 4000, hash, TRUE, 8, &received);
		if (!strcmp(case_name, "join-mismatch"))
		{
			CHECK(result == COMMUNITY_JOIN_WAIT && !installed && !recorded && prompt.view.problem &&
				!prompt.view.available, "another version was installed");
			menu_community_join_draw(&list, offset, 0);
			CHECK(targets == 2 && target[0].button == _gamepad_analog_button_x &&
				target[1].button == _gamepad_analog_button_b && target[0].bounds.y1 < target[1].bounds.y0,
				"host fallback choices");
			map_share_community_action(COMMUNITY_JOIN_HOST);
			CHECK(map_share_community_update("Arena", 4000, hash, TRUE, 8, &received) == COMMUNITY_JOIN_HOST,
				"lost host fallback");
		}
		else
			CHECK(result == COMMUNITY_JOIN_INSTALLED && installed == 1 && recorded == 1, "verified install");
		map_share_community_end();
		return 0;
	}
	CASE("switch")
	{
		CHECK(mods_move(&row, 1) && focused == MOD_ROWS - 1 && mods_screen.first == 1, "scroll");
		CHECK(mods_toggle(&row) && !port_mods_on(mod), "pending toggle on the moved mod");
		CHECK(menu_mods_button(_gamepad_analog_button_black), "right bumper");
		CHECK(menu_mods_community() && menu_mods_button(_gamepad_analog_button_a) &&
			menu_mods_button(_gamepad_analog_button_x) && menu_mods_button(_gamepad_binary_button_start) &&
			menu_mods_button(_gamepad_binary_button_dpad_up), "input fell through to the mod list");
		menu_mods_button(_gamepad_analog_button_right_trigger);
		menu_mods_button(_gamepad_analog_button_white);
		CHECK(!menu_mods_community() && mods_screen.first == 1 && mods_screen.chosen == MOD_ROWS, "lost mod selection");
		CHECK(mod_at_place(MOD_ROWS) == mod && !port_mods_on(mod) && reverted == 1 && !saved && !applied, "changed draft");
		menu_mods_button(_gamepad_analog_button_white);
		CHECK(menu_community_category() == 1, "lost category");
		menu_mods_button(_gamepad_analog_button_b);
		CHECK(mods_save() && saved == 1 && applied == 1, "save");
		mods_screen_reset();
		CHECK(mod_at_place(MOD_ROWS) == mod && !port_mods_on(mod), "lost saved changes");
	}
	else CASE("dispatch")
	{
		struct test_event event = { 0 };
		boolean deleted = FALSE;
		short chosen;

		active = &screen;
		screen.definition_tag_index = 1;
		widget_globals.initialized = ui_mouse_pointer_is_touch = xbox = TRUE;
		CHECK(hit(120, 466) == NONE && hit(500, 466) == NONE && hit(230, 466) == _gamepad_analog_button_right_trigger,
			"touch saved or discarded the draft");
		menu_mods_button(_gamepad_analog_button_black);
		CHECK(hit(210, 465) == _gamepad_analog_button_right_trigger, "touch went to search");
		event.data.button.index = _gamepad_binary_button_dpad_down;
		event.data.button.value = 1;
		widget_globals.current_system_milliseconds = 500;
		dispatch(&screen, &event, &deleted);
		chosen = browser.catalogue.chosen;
		event.data.button.value = 2;
		widget_globals.current_system_milliseconds += 249;
		dispatch(&screen, &event, &deleted);
		CHECK(browser.catalogue.chosen == chosen, "early repeat");
		widget_globals.current_system_milliseconds++;
		dispatch(&screen, &event, &deleted);
		CHECK(browser.catalogue.chosen == chosen + 1, "held direction lost");
		dialog(DOWNLOAD);
		CHECK(menu_community_dialog(), "download did not block shortcuts");
		hit(0, 0);
		click_miss();
		CHECK(!started && browser.dialog == DOWNLOAD, "background confirmed");
		dialog(DOWNLOADING);
		transfer = MAP_DOWNLOAD_RECEIVING;
		hit(0, 0);
		click_miss();
		CHECK(transfer, "background cancelled");
		dialog(REMOVE_MAP);
		browser.removable = browser.option = TRUE;
		click_miss();
		CHECK(!removed && browser.dialog == REMOVE_MAP, "background removed");
		CHECK(menu_community_dialog(), "remove did not block shortcuts");
		dialog(SEARCH);
		browser.keyboard = TRUE;
		CHECK(hit(203, 326) == _gamepad_analog_button_a && hit(309, 326) == _gamepad_analog_button_x &&
			hit(433, 326) == _gamepad_analog_button_y, "keyboard legend hitboxes");
	}
	else CASE("conflict")
	{
		incompatible = mod;
		port_mods_turn(mod, FALSE);
		CHECK(mods_toggle(&row) && menu_mods_details() && !port_mods_on(mod), "conflict enabled");
		menu_mods_button(_gamepad_analog_button_b);
		CHECK(!port_mods_on(mod) && !menu_mods_details(), "conflict back");
		{
			struct mods_view view = { 0 };
			point2d origin = { 0 };

			view.count = 2;
			view.buttons[0] = view.buttons[1] = &list;
			row_targets = 0;
			mods_buttons(&list, &view, origin, 0, NULL);
			CHECK(row_targets == 1 && hit_rows[0].x0 == 125, "disabled Move Up target");
			view.chosen = 1;
			row_targets = 0;
			mods_buttons(&list, &view, origin, 0, NULL);
			CHECK(row_targets == 1 && hit_rows[0].x0 == 0, "disabled Move Down target");
		}
		mods_toggle(&row);
		menu_mods_button(_gamepad_analog_button_x);
		CHECK(port_mods_on(mod) && !menu_mods_details() && !saved, "explicit enable");
		CHECK(mods_toggle(&row) && !port_mods_on(mod), "disable conflict");
		menu_mods_button(hit(320, 431));
		CHECK(menu_mods_details() && hit(540, 370) == _gamepad_binary_button_dpad_right, "map details");
		menu_mods_button(_gamepad_binary_button_dpad_right);
		CHECK(mods_menu.first_map == MOD_MAP_ROWS && hit(540, 370) == NONE, "last page");
	}
	else CASE("targets")
	{
		CHECK(hit(550, 50) == _gamepad_analog_button_black && hit(305, 50) == _gamepad_analog_button_white, "header");
		CHECK(hit(550, 73) == NONE && hit(385, 50) == NONE, "outside or selected tab");
		menu_mods_button(hit(550, 50));
		CHECK(hit(385, 50) != NONE && hit(550, 50) == NONE, "inactive tab");
		menu_mods_button(hit(320, 90));
		CHECK(menu_community_category() == 2, "campaign");
		xbox = TRUE;
		CHECK(hit(210, 90) == NONE && hit(210, 430) == _gamepad_analog_button_y, "category covers the action row");
		menu_mods_button(hit(210, 465));
		CHECK(menu_community_category() == 1, "multiplayer");
		menu_mods_button(hit(550, 430));
		CHECK(!menu_mods_community(), "back");
	}
	else CASE("back")
	{
		CHECK(mods_toggle(&row) && mods_move(&row, 1), "draft");
		menu_mods_button(_gamepad_analog_button_black);
		menu_mods_button(_gamepad_analog_button_left_trigger);
		CHECK(menu_community_category() == 2, "previous category did not wrap");
		CHECK(menu_mods_button(_gamepad_binary_button_back) && !menu_mods_community(), "back left the menu");
		CHECK(!port_mods_on(mod) && mod_at_place(MOD_ROWS) == mod, "back discarded the draft");
		CHECK(!menu_mods_button(_gamepad_analog_button_b), "blocked cancel");
		menu_mods_button(_gamepad_analog_button_white);
		mods_screen_reset();
		CHECK(!menu_mods_community() && !menu_community_category() && reverted == 2 && !saved, "close");
		CHECK(port_mods_on(mod) && mod_at_place(MOD_ROWS - 1) == mod, "cancel kept changes");
	}
	else CASE("empty")
	{
		port_mods.mod_count = 0;
		CHECK(!mods_toggle(&row) && mods_move(NULL, 1) && !mods_screen.chosen, "empty list");
		menu_mods_button(hit(550, 50));
		CHECK(menu_mods_community(), "empty list trapped the player");
		menu_mods_button(hit(385, 50));
		CHECK(!menu_mods_community(), "cannot return");
	}
	else CASE("keyboard")
	{
		active = &screen;
		widget_globals.initialized = TRUE;
		CHECK(!ui_widget_map_selection_active(), "intercepted another map's keys");
		screen.definition_tag_index = 1;
		CHECK(ui_widget_map_selection_active() && !ui_widget_community_maps_active(), "Mods keys");
		menu_mods_button(_gamepad_analog_button_black);
		CHECK(ui_widget_community_maps_active() && !menu_community_dialog(), "browser keys");
		screen.name = "mp_map_select_screen";
		CHECK(ui_widget_map_selection_active() && !ui_widget_community_maps_active(), "map selection keys");
		screen.name = "main_menu";
		CHECK(!ui_widget_map_selection_active(), "intercepted main menu keys");
	}
	else CASE("layouts")
	{
		hit(0, 0);
		CHECK(row_targets == 7 && hit_rows[0].y0 == 118 && hit_rows[6].y1 == 399, "original");
		CHECK(menu_mods_page(340, 460, 8) == -1 && menu_mods_page(370, 460, 7) == 0, "original pages");
		layout = 5;
		hit(0, 0);
		CHECK(row_targets == 5 && hit_rows[0].y0 == 113 && hit_rows[4].y1 == 399, "filmstrip");
		CHECK(menu_mods_page(370, 460, 7) == 1, "filmstrip pages");
		xbox = TRUE;
		CHECK(hit(130, 430) == _gamepad_analog_button_x && hit(240, 430) == _gamepad_analog_button_y &&
			hit(350, 430) == _gamepad_analog_button_a && hit(500, 430) == _gamepad_analog_button_b, "action row");
		CHECK(hit(120, 466) == NONE && hit(230, 466) == _gamepad_analog_button_right_trigger, "first mod");
		CHECK(row_targets == 3 && hit_rows[0].x0 == 82 && hit_rows[2].x1 == 576, "Xbox");
		CHECK(menu_mods_page(50, 200, 7) == -1 && menu_mods_page(581, 200, 7) == 1, "Xbox pages");
		port_mods.mod_count = 1;
		CHECK(hit(230, 466) == NONE && row_targets == 1 && !menu_mods_page(581, 200, 1), "one mod");
	}
	else CASE("cards")
	{
		xbox = TRUE;
		strcpy(name, "op_mod_1");
		list.focused_child = &row;
		CHECK(mods_direction(&screen, _gamepad_binary_button_dpad_right) && mods_screen.chosen == 1, "next card");
		CHECK(mods_scroll(&screen, 1, TRUE, FALSE) && mods_screen.chosen == 3 && !focused, "next group");
		CHECK(menu_mods_button(_gamepad_analog_button_y) && menu_mods_details(), "details");
		CHECK(hit(550, 50) == NONE && !row_targets && !menu_mods_page(581, 200, 7), "target behind details");
		CHECK(menu_mods_button(_gamepad_analog_button_x) && menu_mods_details(), "save through details");
		CHECK(mods_scroll(&screen, 1, FALSE, TRUE) && mods_screen.chosen == 3, "wheel through details");
		CHECK(menu_mods_button(hit(550, 430)) && !menu_mods_details(), "close details");
		CHECK(mods_direction(&screen, _gamepad_analog_button_right_trigger) && mods_screen.chosen == 4, "move right");
		CHECK(mods_scroll(&screen, -8, FALSE, TRUE) && !mods_screen.chosen, "clamp wheel");
		CHECK(mods_direction(&screen, _gamepad_binary_button_dpad_left) && mods_screen.chosen == 31, "wrap");
	}
	else CASE("browser")
	{
		struct community_catalogue *maps = &browser.catalogue;

		menu_mods_button(_gamepad_analog_button_black);
		CHECK(maps->count == 12 && maps->source_count == 5 && maps->entries[10].picture == 12 &&
			maps->entries[10].campaign && maps->entries[10].bytes == 88, "CE list");
		CHECK(!strcmp(maps->entries[1].folder, "Halo Custom Edition") &&
			!strcmp(maps->entries[2].folder, "Friday") && !*maps->entries[0].folder, "winning copy");
		CHECK(hit(180, 425) == _gamepad_analog_button_x && !row_targets, "installed targets");
		CHECK(!menu_community_click(20, 137) && menu_community_click(20, 150) && maps->chosen == 1, "second row");
		CHECK(menu_community_click(20, 150) && browser.dialog == MANAGE, "open selection");
		CHECK(!menu_community_click(20, 120) && hit(305, 50) == NONE, "behind manage");
		menu_mods_button(_gamepad_analog_button_b);
		menu_mods_button(_gamepad_analog_button_b);
		menu_mods_button(_gamepad_analog_button_black);
		CHECK(scans == 1 && maps->chosen == 1 && !saved && !applied, "lost selection or wrote changes");
		mods_screen_reset();
		CHECK(!maps->entries && !maps->results, "close");
	}
	else CASE("dialogs")
	{
		menu_mods_button(_gamepad_analog_button_black);
		menu_mods_button(hit(180, 425));
		CHECK(browser.dialog == FILTERS && hit(305, 50) == NONE && !row_targets, "filters");
		CHECK(menu_community_click(235, 211) && browser.draft.show == COMMUNITY_AVAILABLE, "availability");
		menu_mods_button(_gamepad_analog_button_white);
		menu_mods_button(_gamepad_analog_button_b);
		CHECK(menu_mods_community() && browser.catalogue.matches == 12 && !browser.filter.show, "cancel");
		menu_mods_button(hit(180, 425));
		hit(0, 0);
		CHECK(menu_community_click(235, 211) && menu_community_click(320, 358), "apply");
		CHECK(!browser.catalogue.matches && !menu_community_click(235, 211), "stale target");
		CHECK(hit(430, 425) == _gamepad_analog_button_a && menu_community_click(320, 268), "reset");
		CHECK(browser.catalogue.matches == 12 && !browser.filter.show, "clear filters");
		menu_mods_button(_gamepad_analog_button_x);
		menu_mods_button(_gamepad_binary_button_dpad_up);
		menu_mods_button(_gamepad_binary_button_dpad_left);
		menu_mods_button(_gamepad_binary_button_dpad_down);
		menu_mods_button(_gamepad_analog_button_a);
		CHECK(browser.filter.sort == COMMUNITY_SMALLEST && browser.catalogue.chosen == 11, "local size sort");
	}
	else CASE("search")
	{
		menu_mods_button(_gamepad_analog_button_black);
		typed = "  aRENa  ";
		menu_mods_button(hit(70, 425));
		CHECK(browser.dialog == SEARCH, "open search");
		menu_mods_button(_gamepad_analog_button_b);
		CHECK(!*browser.filter.query, "cancel");
		menu_mods_button(_gamepad_analog_button_y);
		menu_mods_button(_gamepad_analog_button_a);
		CHECK(browser.catalogue.matches == 1 && community_selected(&browser.catalogue)->source == 2, "search");
		menu_mods_button(_gamepad_analog_button_b);
		menu_mods_button(_gamepad_analog_button_white);
		CHECK(!strcmp(browser.filter.query, "aRENa"), "lost search");
		menu_mods_button(_gamepad_analog_button_y);
		CHECK(browser.catalogue.matches == 12 && browser.catalogue.chosen == 0, "restore the selection from before search");
	}
	else CASE("navigation")
	{
		menu_mods_button(_gamepad_analog_button_black);
		hit(0, 0);
		CHECK(menu_community_click(620, 460) && browser.catalogue.chosen == 10, "page");
		layout = 5;
		menu_community_scroll(60);
		hit(0, 0);
		CHECK(menu_community_click(70, 370) && browser.catalogue.chosen == 4, "fifth row");
		xbox = TRUE;
		menu_mods_stick(SHORT_MAX, 0);
		CHECK(browser.catalogue.chosen == 5 && hit(130, 426) == _gamepad_analog_button_x &&
			hit(240, 426) == _gamepad_analog_button_y && hit(394, 426) == _gamepad_analog_button_a &&
			hit(490, 426) == _gamepad_analog_button_b, "Xbox actions");
		CHECK(menu_community_click(580, 225) && browser.catalogue.chosen == 6, "card arrow");
		hit(0, 0);
		CHECK(menu_community_click(310, 257) && browser.catalogue.chosen == 7, "middle card");
		menu_mods_button(hit(510, 465));
		CHECK(browser.dialog == DETAILS && menu_community_scroll(-1) && browser.catalogue.chosen == 7, "details");
		menu_mods_button(hit(530, 425));
		CHECK(!menu_community_dialog(), "return");
	}
	else CASE("previews")
	{
		struct community_catalogue *catalogue = &browser.catalogue;
		int frame;

		enabled = FALSE;
		xbox = TRUE;
		menu_mods_button(_gamepad_analog_button_black);
		pending = calloc(1, sizeof(*pending) + 12 * sizeof(*pending->maps));
		pending->serial = 10;
		pending->count = 12;
		for (i = 0; i < 12; i++)
		{
			struct map_listing *map = &pending->maps[i];

			snprintf(map->digest, sizeof(map->digest), "%ld", i);
			snprintf(map->filename, sizeof(map->filename), "level_%02ld.map", i);
			strcpy(map->version, "12345678");
			strcpy(map->creator, i ? "A" : "Author");
			map->category = MAP_SOLO;
			map->archived = TRUE;
			map->in_halonet = i == 0;
			map->halomaps = i + 1;
			strcpy(map->image, "test.jpg");
		}
		hit(0, 0);
		CHECK(previews == 1 && !strcmp(last_preview, "0") && !last_details, "selected image first");
		strcpy(reply.digest, last_preview);
		reply.rgba = malloc(4);
		hit(0, 0);
		CHECK(pictures_created == 1 && previews == 2 && last_details, "selected picture then description");
		strcpy(reply.digest, last_preview);
		reply.details = TRUE;
		strcpy(reply.description, "Archive description");
		for (frame = 0; frame < 12; frame++)
			hit(0, 0);
		CHECK(pictures_created == 1 && find_preview("0") &&
			!wcscmp(find_preview("0")->description, L"Archive description"), "description without pixels");
		CHECK(previews == 6 && !strcmp(last_preview, "2"), "visible cards only");
		menu_community_query("author");
		CHECK(catalogue->matches == 1 && community_selected(catalogue)->campaign, "creator search");
		menu_community_button(_gamepad_analog_button_y);
		browser.filter.source = browser.halonet;
		refilter();
		CHECK(catalogue->matches == 1, "HaloNet filter");
		browser.filter.source = browser.archive;
		refilter();
		CHECK(catalogue->matches == 12, "archive filter");
		browser.filter.source = 0;
		refilter();
		CHECK(catalogue->matches == 12, "multiple copies for the same file");
		xbox = FALSE;
		layout = 10;
		catalogue->chosen = 6;
		for (frame = 0; frame < 10; frame++)
			hit(0, 0);
		CHECK(previews == 8 && !strcmp(last_preview, "6"), "original fetched hidden pictures");
		layout = 5;
		for (frame = 0; frame < 10; frame++)
			hit(0, 0);
		CHECK(previews == 12, "filmstrip visible rows");
		catalogue->entries[6].picture = 1;
		CHECK(!has_local_picture(catalogue->results[6]), "placeholder hid the online preview");
		catalogue->entries[6].picture = 2;
		CHECK(has_local_picture(catalogue->results[6]), "local art missed after verification");
		previews_clear();
		hit(0, 0);
		CHECK(previews == 13 && last_details, "fetched an image despite local art");
		{
			struct community_map *map = &catalogue->entries[6];
			struct browser_preview *preview = preview_for(map);

			CHECK(preview != NULL, "no preview for selected digest");
			wcscpy(preview->description, L"From the archive");
			map->installed = TRUE;
			CHECK(!wcscmp(map_description(map), L"From the archive"), "generic local fallback hid archive");
			map->description = L"Local description";
			CHECK(!wcscmp(map_description(map), map->description), "overrode local description");
		}
		menu_community_reset();
	}
	else CASE("remove")
	{
		struct community_catalogue *maps = &browser.catalogue;
		short before;

		CHECK(mods_toggle(&row) && !port_mods_on(mod), "mod draft");
		menu_mods_button(_gamepad_analog_button_black);
		before = scans;
		maps->chosen = 2;
		menu_community_button(_gamepad_analog_button_a);
		CHECK(!browser.removable, "manual copy");
		menu_community_button(_gamepad_analog_button_b);
		installed = 1;
		playing = TRUE;
		menu_community_button(_gamepad_analog_button_a);
		CHECK(!browser.removable, "active map");
		menu_community_button(_gamepad_analog_button_b);
		playing = FALSE;
		maps->entries[2].name = L"Requested";
		menu_community_query("Requested");
		CHECK(maps->matches == 1, "filter");
		menu_community_button(_gamepad_analog_button_a);
		menu_mods_hover(390, 330);
		CHECK(browser.removable && hit(390, 330) == _gamepad_analog_button_b, "manage back target");
		CHECK(captions[0] && !wcscmp(captions[0], L"REMOVE") && captions[1] && !wcscmp(captions[1], L"BACK"),
			"missing Manage shortcuts");
		CHECK(menu_community_click(250, 325) && browser.dialog == REMOVE_MAP, "remove target");
		CHECK(hit(390, 360) == _gamepad_analog_button_b && !menu_community_click(250, 325), "double click removed map");
		menu_community_button(_gamepad_analog_button_b);
		CHECK(browser.dialog == BROWSE && !verified && !removed, "cancel confirmation");
		for (i = 0; i < 4; i++)
		{
			controller = i % 2;
			xbox = i >= 2;
			keyboard_glyphs = FALSE;
			menu_community_button(_gamepad_analog_button_a);
			menu_community_button(_gamepad_analog_button_a);
			CHECK(browser.dialog == REMOVE_MAP && !removed, "A should open confirmation");
			menu_community_button(_gamepad_binary_button_dpad_right);
			menu_community_button(_gamepad_binary_button_start);
			menu_mods_hover(390, 360);
			CHECK(hit(390, 360) == _gamepad_analog_button_b && captions[0] && !wcscmp(captions[0], L"REMOVE") &&
				captions[1] && !wcscmp(captions[1], L"CANCEL"), "missing shortcuts while hovering over Cancel");
			if (!i)
				CHECK(menu_community_click(246, 360), "confirmation target");
			else
				menu_community_button(_gamepad_analog_button_a);
			CHECK(browser.dialog == CHECK_REMOVE && !removed, "confirmation");
			if (!i)
			{
				menu_community_button(_gamepad_analog_button_b);
				CHECK(!transfer && !removed && !menu_community_dialog(), "cancel verification");
				continue;
			}
			playing = i == 2;
			transfer = i == 1 ? MAP_DOWNLOAD_MISMATCH : MAP_DOWNLOAD_VERIFIED;
			hit(0, 0);
			playing = FALSE;
			if (i < 3)
			{
				CHECK(!removed && browser.dialog == REMOVE_FAILED, "changed or active map");
				menu_community_button(_gamepad_analog_button_b);
			}
		}
		CHECK(removed == 1 && !menu_community_dialog() && browser.notice == REMOVED_NOTICE &&
			scans == before + 1 && !maps->matches && !strcmp(browser.filter.query, "Requested"),
			"offline rescan and search");
		menu_mods_button(_gamepad_analog_button_white);
		CHECK(!menu_mods_community() && !port_mods_on(mod) && !saved && !applied, "lost pending mod changes");
		menu_community_reset();
	}
	else if (!strcmp(case_name, "download") || !strcmp(case_name, "unlisted"))
	{
		struct community_catalogue *catalogue = &browser.catalogue;
		struct map_listing *listing;
		short before;

		menu_mods_button(_gamepad_analog_button_black);
		before = scans;
		pending = calloc(1, sizeof(*pending) + sizeof(*listing));
		pending->count = pending->authenticated = 1;
		listing = pending->maps;
		strcpy(listing->filename, "cdefghijklmn.map");
		strcpy(listing->version, "12345678");
		strcpy(listing->digest, "download");
		listing->bytes = 98;
		hit(0, 0);
		browser.filter.source = browser.provider;
		refilter();
		menu_community_button(_gamepad_analog_button_a);
		CHECK(browser.problem && hit(250, 330) == NONE, "offline action");
		menu_community_button(_gamepad_analog_button_a);
		CHECK(!started, "offline download");
		browser.online = TRUE;
		menu_community_button(_gamepad_analog_button_a);
		CHECK(!strcmp(browser.destination, "Community Maps"), "default folder");
		CHECK(!started && hit(250, 330) == _gamepad_analog_button_a &&
			hit(390, 330) == _gamepad_analog_button_b, "confirmation targets");
		active = &screen;
		screen.definition_tag_index = widget_globals.initialized = TRUE;
		click_miss();
		CHECK(browser.dialog == DOWNLOAD && !started, "download on background");
		CHECK(menu_community_click(355, 260) && !strcmp(browser.destination, "Friday"), "save to");
		menu_community_button(_gamepad_analog_button_a);
		CHECK(started == 1 && hit(320, 297) == _gamepad_analog_button_b && hit(250, 330) == NONE, "cancel target");
		browser.download.source = MAP_HALONET_MIRROR_1;
		transfer = MAP_DOWNLOAD_EXTRACTING;
		CHECK(hit(320, 297) == _gamepad_analog_button_b && browser.dialog == EXTRACTING &&
			hit(320, 317) == _gamepad_analog_button_b && hit(320, 318) == NONE && !installed, "cancel extraction target");
		menu_community_button(_gamepad_analog_button_b);
		CHECK(!transfer && !installed && !recorded && browser.dialog == BROWSE, "cancel");
		for (i = 0; i < 5; i++)
		{
			menu_community_button(_gamepad_analog_button_a);
			menu_community_button(_gamepad_analog_button_a);
			transfer = MAP_DOWNLOAD_CHECKING;
			hit(0, 0);
			CHECK(browser.dialog == VERIFYING && !installed, "verification");
			bad_header = i == 0;
			conflict = i == 1;
			full = i == 2;
			mark_failed = i == 3;
			transfer = MAP_DOWNLOAD_READY;
			hit(0, 0);
			CHECK(browser.dialog == INSTALLING && !installed, "published before installation");
			if (i == 4 && !strcmp(case_name, "unlisted"))
			{
				enabled = FALSE;
				strcpy(browser.filter.query, "absent");
				CHECK(hit(315, 301) == _gamepad_analog_button_b && browser.dialog == SAVED &&
					installed == 1 && !catalogue->matches, "misreported successful write after rescan");
				menu_community_button(_gamepad_analog_button_b);
				menu_community_reset();
				return 0;
			}
			hit(0, 0);
			conflict = FALSE;
			if (i < 4)
			{
				CHECK(browser.dialog == FAILED && !installed && recorded == (i == 3), "unsafe publication");
				menu_community_button(_gamepad_analog_button_b);
			}
		}
		CHECK(installed == 1 && scans == before + 1 && browser.notice &&
			browser.filter.source == browser.provider && !menu_community_dialog(), "refresh");
		CHECK(community_selected(catalogue)->installed && !strcmp(community_selected(catalogue)->folder, "Friday"),
			"exact installed version");
		menu_community_button(_gamepad_analog_button_a);
		CHECK(browser.dialog == MANAGE && browser.removable && !saved && !applied, "manage after install");
		menu_community_button(_gamepad_analog_button_a);
		menu_community_button(_gamepad_analog_button_a);
		transfer = MAP_DOWNLOAD_VERIFIED;
		hit(0, 0);
		CHECK(removed && catalogue->matches == 1 && !community_selected(catalogue)->installed &&
			browser.filter.source == browser.provider && !strcmp(community_selected(catalogue)->id, "download"),
			"lost provider selection after removal");
		menu_community_reset();
	}
	else CASE("priority")
	{
		layout = 10;
		CHECK(mods_priority_column(), "Default needs a priority column");
		layout = 5;
		CHECK(!mods_priority_column(), "faded row should show priority on its picture");
		bordered = TRUE;
		CHECK(mods_priority_column(), "priority belongs beside a bordered row picture");
	}
	else CASE("footer")
	{
		rectangle2d *a = &caption_boxes[_gamepad_analog_button_a], *b = &caption_boxes[_gamepad_analog_button_b];
		rectangle2d *x = &caption_boxes[_gamepad_analog_button_x], *y = &caption_boxes[_gamepad_analog_button_y];

		strcpy(name, "op_mod_1");
		list.focused_child = &row;
		CHECK(!mods_direction(&screen, _gamepad_binary_button_dpad_up), "keyboard cannot reach buttons");
		CHECK(hit(605, 464) == _gamepad_analog_button_a, "missing keyboard toggle");
		controller = TRUE;
		for (i = 0; i < 3; i++)
		{
			xbox = i == 2;
			layout = i ? 5 : 10;
			CHECK(mods_direction(&screen, _gamepad_binary_button_dpad_up) && mods_screen.chosen == 31 &&
				mods_direction(&screen, _gamepad_binary_button_dpad_down) && !mods_screen.chosen, "left the list");
			CHECK(hit(605, 464) == NONE && hit(500, 430) == _gamepad_analog_button_a &&
				hit(300, 430) == _gamepad_analog_button_y, "controller hit areas");
			CHECK(captions[0] && captions[1] && captions[2] && captions[3] && !wcscmp(captions[0], L"DISABLE"),
				"missing controller action");
			CHECK(captions[6] && captions[7] && caption_boxes[7].x0 - caption_boxes[6].x1 == (xbox ? 8 : 0) &&
				caption_boxes[7].x1 < y->x0 && caption_boxes[6].y0 == y->y0 && caption_boxes[7].y0 == y->y0,
				"expected the triggers together on the left");
			CHECK(y->x1 == x->x0 && x->x1 < a->x0 && a->x1 == b->x0 &&
				y->y0 == x->y0 && x->y0 == a->y0 && a->y0 == b->y0, "expected Details/Save and Disable/Cancel pairs");
			if (xbox)
			{
				short cancel = b->x0, toggle = a->x0;
				short space = y->x0 - caption_boxes[7].x1 - (a->x0 - x->x1);

				CHECK(space >= -4 && space <= 4 && hit(248, 430) == NONE &&
					hit(349, 430) == _gamepad_analog_button_y, "unbalanced 4:3 action groups");

				CHECK(caption_boxes[6].x0 > 7 && hit(165, 430) == _gamepad_analog_button_right_trigger &&
					hit(374, 430) == _gamepad_analog_button_x && hit(596, 430) == _gamepad_analog_button_b &&
					hit(230, 464) == NONE && !wcscmp(captions[6], L"MOVE LEFT") &&
					!wcscmp(captions[7], L"MOVE RIGHT"), "Xbox card actions");
				ui_offset = 106;
				CHECK(hit(90, 430) == _gamepad_analog_button_right_trigger && hit(220, 430) == NONE,
					"widescreen trigger targets");
				CHECK(y->x0 - caption_boxes[7].x1 - (a->x0 - x->x1) == space &&
					a->x0 == toggle && b->x0 == cancel && hit(349, 430) == _gamepad_analog_button_x,
					"keep Details and Save between the two outer groups on widescreen");
				CHECK(y->x0 - caption_boxes[7].x1 >= 48, "Move Right too close to Details");
				ui_offset = 0;
			}
			CHECK(mods_toggle(&row), "disable selected mod");
			CHECK(hit(500, 430) == _gamepad_analog_button_a && captions[0] && !wcscmp(captions[0], L"ENABLE") &&
				a->x1 == b->x0 && a->y0 == b->y0, "Enable moved away from Cancel");
			CHECK(mods_toggle(&row), "enable selected mod");
		}
	}
	else CASE("catalogue-footer")
	{
		rectangle2d *a = &caption_boxes[_gamepad_analog_button_a], *b = &caption_boxes[_gamepad_analog_button_b];
		rectangle2d *x = &caption_boxes[_gamepad_analog_button_x], *y = &caption_boxes[_gamepad_analog_button_y];
		rectangle2d *details = &caption_boxes[CONTROLLER_START_SLOT];

		menu_mods_button(_gamepad_analog_button_black);
		controller = TRUE;
		for (i = 0; i < 3; i++)
		{
			xbox = i == 2;
			layout = i ? 5 : 10;
			CHECK(hit(60, 430) == _gamepad_analog_button_y && hit(155, 430) == _gamepad_analog_button_x &&
				hit(327, 430) == _gamepad_binary_button_start && hit(500, 430) == _gamepad_analog_button_a &&
				hit(600, 430) == _gamepad_analog_button_b && hit(510, 465) == NONE, "catalogue hit areas");
			CHECK(captions[0] && captions[1] && captions[2] && captions[3] && captions[CONTROLLER_START_SLOT] &&
				!wcscmp(captions[0], L"MANAGE") && !wcscmp(captions[3], L"SEARCH") && !wcscmp(captions[2], L"FILTERS"),
				"catalogue actions");
			CHECK(y->x1 == x->x0 && x->x1 < details->x0 && details->x0 + details->x1 == 2 * 327 &&
				details->x1 < a->x0 && a->x1 == b->x0 && y->y0 == x->y0 && x->y0 == details->y0 &&
				details->y0 == a->y0 && a->y0 == b->y0, "expected Search/Filters, Details and Manage/Back");
			browser.catalogue.entries[0].installed = FALSE;
			CHECK(hit(500, 430) == _gamepad_analog_button_a && captions[0] && !wcscmp(captions[0], L"DOWNLOAD") &&
				a->x1 == b->x0 && a->y0 == b->y0, "Download moved away from Back");
			browser.catalogue.entries[0].installed = TRUE;
		}
	}
	else CASE("shortcuts")
	{
		controller = TRUE;
		for (i = 0; i < 3; i++)
		{
			xbox = i == 2;
			layout = i ? 5 : 10;
			hit(0, 0);
			CHECK(!plasma && captions[2] && !wcscmp(captions[2], L"SAVE") && captions[3] &&
				!wcscmp(captions[3], L"DETAILS") && captions[6] && captions[7], "installed shortcuts");
			menu_mods_button(_gamepad_analog_button_y);
			hit(0, 0);
			CHECK(menu_mods_details() && captions[1] && !plasma, "mod details");
			menu_mods_button(_gamepad_analog_button_b);
			menu_mods_button(_gamepad_analog_button_black);
			hit(0, 0);
			CHECK(!plasma && captions[CONTROLLER_START_SLOT] && captions[2] && captions[3], "catalogue shortcuts");
			menu_mods_button(_gamepad_analog_button_x);
			hit(0, 0);
			CHECK(!plasma && captions[3] && !wcscmp(captions[3], L"RESET") && captions[2] &&
				!wcscmp(captions[2], L"OK") && captions[1], "filter shortcuts");
			browser.draft.show = COMMUNITY_AVAILABLE;
			menu_mods_button(_gamepad_analog_button_y);
			CHECK(!browser.draft.show && browser.dialog == FILTERS, "reset did not stay in Filters");
			menu_mods_button(_gamepad_analog_button_x);
			CHECK(browser.dialog == BROWSE, "did not apply filters");
			menu_mods_button(_gamepad_analog_button_y);
			hit(0, 0);
			CHECK(!plasma && captions[0] && captions[1] && captions[2] && captions[3], "search shortcuts");
			menu_mods_button(_gamepad_analog_button_b);
			menu_mods_button(_gamepad_binary_button_start);
			hit(0, 0);
			CHECK(browser.dialog == DETAILS && captions[1] && !plasma, "community details");
			menu_mods_button(_gamepad_analog_button_b);
			menu_mods_button(_gamepad_analog_button_b);
		}
	}
	else CASE("hover")
	{
		menu_mods_hover(9, 425);
		hit(0, 0);
		CHECK(!highlighted && plasma == 4, "disabled Move Up lit up");
		menu_mods_hover(270, 425);
		hit(0, 0);
		CHECK(highlighted == 1 && highlight_x == 269, "Details hover");
		CHECK(caption_y == 420 + 443, "Details caption missed the visible outline");
		menu_mods_button(_gamepad_analog_button_black);
		menu_mods_hover(132, 420);
		CHECK(hit(132, 420) == _gamepad_analog_button_x && plasma == 4 &&
			highlighted == 1 && highlight_x == 132, "Filters hover and target");
		menu_mods_hover(248, 420);
		hit(0, 0);
		CHECK(!highlighted, "hover extended into a gap");
		menu_mods_button(_gamepad_analog_button_x);
		menu_mods_hover(390, 360);
		hit(0, 0);
		CHECK(plasma == 3 && highlighted == 1 && highlight_x == 383, "Cancel in Filters");
		CHECK(caption_y == 352 + 375, "Filters caption missed the visible outline");
		menu_mods_button(_gamepad_binary_button_dpad_left);
		hit(0, 0);
		CHECK(highlighted == 1 && highlight_x == 173, "controller focus after pointer");
	}
	else CASE("default")
	{
		online_setting = ONLINE_DEFAULT;
		CHECK(!requests, "Installed Mods opened the catalogue");
		menu_mods_button(_gamepad_analog_button_black);
		CHECK(browser.online && requests == 1 && !browser.filter.source, "expected all sources on first visit");
		menu_mods_button(_gamepad_analog_button_x);
		filter_option(ONLINE, 1);
		filter_option(APPLY, 1);
		menu_community_reset();
		menu_community_open();
		CHECK(!browser.online && requests == 1, "ignored saved offline preference");
	}
	else CASE("description")
	{
		struct community_map map = { 0 };

		map.description = L"";
		CHECK(!wcscmp(map_description(&map), L"Halo Custom Edition map"), "missing description");
		map.description = L"From the author";
		CHECK(map_description(&map) == map.description, "replaced the author's description");
	}
	else CASE("refresh")
	{
		struct community_catalogue *catalogue = &browser.catalogue;
		struct map_listing *last;

		enabled = FALSE;
		menu_mods_button(_gamepad_analog_button_black);
		menu_mods_button(_gamepad_analog_button_x);
		filter_option(ONLINE, 1);
		filter_option(CANCEL, 1);
		CHECK(!requests && !browser.online, "cancel opened the repository");
		menu_mods_button(_gamepad_analog_button_x);
		filter_option(ONLINE, 1);
		filter_option(APPLY, 1);
		CHECK(requests == 1 && browser.online, "opt in");
		state = REPOSITORY_LOADING;
		hit(0, 0);
		CHECK(!catalogue->matches && browser.state == REPOSITORY_LOADING, "loading");
		pending = calloc(1, sizeof(*pending) + 6103 * sizeof(*last));
		pending->serial = 100;
		pending->count = 6100;
		for (i = 0; i < pending->count; i++)
		{
			last = &pending->maps[i];
			snprintf(last->digest, sizeof(last->digest), "%ld", i);
			snprintf(last->filename, sizeof(last->filename), "map_%04ld.map", i);
			strcpy(last->version, "12345678");
			last->bytes = i + 3000;
		}
		last = &pending->maps[pending->count++];
		strcpy(last->filename, "stock.map");
		strcpy(last->version, "12345678");
		strcpy(last->digest, "excluded");
		last = &pending->maps[pending->count++];
		strcpy(last->filename, "large.map");
		strcpy(last->version, "12345678");
		strcpy(last->digest, "size");
		last->bytes = CUSTOM_EDITION_CACHE_FILE_MAXIMUM_BYTES + 1;
		last = &pending->maps[pending->count++];
		strcpy(last->filename, "ambiguous.map");
		strcpy(last->version, "12345678");
		strcpy(last->digest, "no-link");
		last->shared_name = 1;
		state = REPOSITORY_REFRESHING;
		hit(0, 0);
		CHECK(browser.index->count == 6103 && catalogue->matches == 6100, "unusable listing offered");
		browser.filter.source = browser.provider;
		browser.filter.show = COMMUNITY_AVAILABLE;
		menu_community_query("stock.map");
		CHECK(!catalogue->matches, "search exposed an unsupported name");
		reset_filters();
		menu_community_button(_gamepad_binary_button_dpad_up);
		CHECK(catalogue->matches == 6100 && catalogue->chosen == 6099, "wrap to last");
		menu_community_query("MAP_0035.MAP");
		CHECK(catalogue->matches == 1 && !strcmp(community_selected(catalogue)->id, "35"), "filename");
		menu_community_button(_gamepad_analog_button_y);
		CHECK(catalogue->chosen == 6099, "clear lost selection");
		menu_community_button(_gamepad_analog_button_right_trigger);
		CHECK(!catalogue->matches, "invented multiplayer category");
		menu_community_button(_gamepad_analog_button_left_trigger);
		menu_community_button(_gamepad_binary_button_dpad_down);
		menu_community_button(_gamepad_binary_button_start);
		pending = calloc(1, sizeof(*pending) + 3 * sizeof(*last));
		pending->serial = 11;
		pending->authenticated = 1;
		pending->count = 3;
		memcpy(pending->maps, browser.index->maps + 1, 3 * sizeof(*last));
		state = REPOSITORY_LIVE;
		hit(0, 0);
		CHECK(pending && catalogue->matches == 6100, "changed under details");
		menu_community_button(_gamepad_analog_button_b);
		hit(0, 0);
		CHECK(!pending && catalogue->matches == 3 && !catalogue->chosen &&
			!strcmp(community_selected(catalogue)->id, "1"), "lost choice during refresh");
		browser.filter.format = COMMUNITY_CE;
		refilter();
		CHECK(!catalogue->matches, "unverified maps counted as detected");
		browser.filter.format = COMMUNITY_UNVERIFIED;
		refilter();
		CHECK(catalogue->matches == 3 && community_selected(catalogue)->picture == NONE, "unknown preview");
		enabled = TRUE;
		menu_community_button(_gamepad_analog_button_a);
		CHECK(browser.dialog == DOWNLOAD && strstr(browser.urls.url[MAP_DIRECT], "map_0001.map") &&
			!wcscmp(map_status(community_selected(catalogue)), L"Signed list. File checked before install."), "signed version");
		menu_community_button(_gamepad_analog_button_b);
		browser.index->maps[0].shared_name = 1;
		menu_community_button(_gamepad_analog_button_a);
		CHECK(!*browser.urls.url[MAP_DIRECT] && !wcscmp(map_status(community_selected(catalogue)), L"No unique link for this version."),
			"kept link after selecting a shared name");
		menu_community_button(_gamepad_analog_button_b);
		strcpy(browser.index->maps[0].halonet, "archive.zip");
		menu_community_button(_gamepad_analog_button_a);
		CHECK(!browser.problem && !*browser.urls.url[MAP_DIRECT] && *browser.urls.url[MAP_HALONET_PRIMARY] &&
			hit(250, 330) == _gamepad_analog_button_a, "archive-only version unavailable");
		pending = calloc(1, sizeof(*pending));
		pending->serial = 100;
		menu_community_button(_gamepad_analog_button_b);
		hit(0, 0);
		CHECK(browser.index->authenticated && browser.index->serial == 11, "unsigned downgrade");
		menu_community_reset();
	}
	else CASE("versions")
	{
		struct community_catalogue *catalogue = &browser.catalogue;
		struct community_map const *installed;

		menu_mods_button(_gamepad_analog_button_black);
		pending = calloc(1, sizeof(*pending) + 2 * sizeof(*pending->maps));
		pending->count = 2;
		pending->serial = 10;
		strcpy(pending->maps[0].filename, catalogue->entries[0].filename);
		strcpy(pending->maps[0].digest, "first");
		strcpy(pending->maps[0].version, "00abc123");
		pending->maps[0].bytes = 100;
		pending->maps[1] = pending->maps[0];
		strcpy(pending->maps[1].digest, "second");
		strcpy(pending->maps[0].filename, "stock.map");
		busy = 1;
		hit(0, 0);
		CHECK(catalogue->matches == 13 && !catalogue->entries[12].installed, "exposed unsupported name or trusted size");
		busy = 0;
		hit(0, 0);
		CHECK(catalogue->matches == 13 && !catalogue->chosen && community_selected(catalogue)->installed,
			"moved local choice");
		browser.filter.source = browser.provider;
		refilter();
		installed = community_selected(catalogue);
		CHECK(catalogue->matches == 2 && installed->installed && !installed->picture &&
			!catalogue->results[1]->installed && catalogue->results[1]->other_version, "wrong version");
		browser.filter.source = 0;
		menu_community_query("stock.map");
		CHECK(catalogue->matches == 1 && community_selected(catalogue) == installed, "lost published alias");
		resources = 1UL << _resource_map_sounds;
		menu_community_button(_gamepad_analog_button_a);
		CHECK(browser.dialog == MANAGE && browser.missing == _resource_map_sounds, "missing resource");
		menu_community_reset();
	}
	else CASE("controller")
	{
		menu_mods_button(_gamepad_analog_button_black);
		menu_community_button(_gamepad_analog_button_y);
		menu_community_button(_gamepad_binary_button_dpad_right);
		menu_community_button(_gamepad_analog_button_a);
		CHECK(pressed == 'B' && browser.dialog == SEARCH, "typing");
		menu_community_button(_gamepad_analog_button_x);
		CHECK(!pressed, "backspace");
		typed = "Arena";
		menu_community_button(_gamepad_analog_button_y);
		CHECK(browser.catalogue.matches == 1 && !menu_community_dialog(), "search");
	}
	else CASE("offline")
	{
		enabled = FALSE;
		menu_mods_button(_gamepad_analog_button_black);
		menu_mods_button(_gamepad_analog_button_a);
		CHECK(!browser.catalogue.matches && !menu_community_dialog() && hit(435, 425) == NONE, "empty");
		mods_screen_reset();
		enabled = TRUE;
		menu_mods_button(_gamepad_analog_button_black);
		browser.catalogue.entries[0].installed = FALSE;
		menu_mods_button(_gamepad_analog_button_a);
		CHECK(browser.dialog == DOWNLOAD && !strcmp(browser.destination, "Community Maps"), "default folder");
		menu_mods_button(_gamepad_binary_button_dpad_right);
		CHECK(!strcmp(browser.destination, "Friday"), "known folder");
		menu_mods_button(_gamepad_binary_button_dpad_right);
		CHECK(!*browser.destination, "root");
		menu_mods_button(_gamepad_analog_button_a);
		CHECK(!browser.catalogue.entries[0].installed && !menu_community_dialog() && !saved && !applied, "offline");
	}
	else CASE("pending")
	{
		CHECK(!port_mods_changed(), "new list");
		CHECK(mods_toggle(&row) && port_mods_changed(), "toggle");
		CHECK(mods_toggle(&row) && !port_mods_changed(), "undo toggle");
		CHECK(mods_move(&row, 1) && port_mods_changed(), "reorder");
		CHECK(mods_move(&row, -1) && !port_mods_changed(), "undo reorder");
	}
	else CASE("art")
	{
		unsigned long w, h;
		unsigned char *pixels;

		port_mods.mods[0].folder = "audio";
		CHECK(!port_mods_preview(-1, &w, &h) && !port_mods_preview(32, &w, &h), "invalid index");
		CHECK(!port_mods_preview(0, &w, &h), "empty file");
		preview.size_low = 4194305;
		CHECK(!port_mods_preview(0, &w, &h), "oversize");
		preview.size_low = 16;
		preview.size_high = 1;
		CHECK(!port_mods_preview(0, &w, &h), "truncated size");
		preview.size_high = 0;
		for (link = 1; link <= 2; link++)
			CHECK(!port_mods_preview(0, &w, &h), "linked mod or artwork");
		CHECK(!opened, "opened a rejected preview");
		link = 0;
		short_read = 1;
		CHECK(!port_mods_preview(0, &w, &h), "short read");
		short_read = 0;
		CHECK(port_mods_preview(0, &w, &h) && opened == 2, "valid preview");
		preview.size_low = solid(encoded, 3);
		for (i = 0; i < 2; i++)
		{
			extension = i ? "jpeg" : "jpg";
			pixels = port_mods_preview(0, &w, &h);
			CHECK(pixels && w == 7 && h == 5 && pixels[0] == 128, "JPEG preview");
			free(pixels);
		}
		extension = "bmp";
		memset(encoded, 0, sizeof(encoded));
		encoded[0] = 'B';
		encoded[1] = 'M';
		encoded[10] = 54;
		encoded[14] = 40;
		encoded[18] = encoded[22] = encoded[26] = 1;
		encoded[28] = 24;
		encoded[54] = 33;
		encoded[56] = 77;
		preview.size_low = 58;
		pixels = port_mods_preview(0, &w, &h);
		CHECK(pixels && w == 1 && h == 1 && pixels[0] == 77 && pixels[2] == 33 && pixels[3] == 255, "BMP channels");
		free(pixels);
		preview.size_low--;
		CHECK(!port_mods_preview(0, &w, &h), "short BMP");
	}
	else return 2;
	return 0;
}
