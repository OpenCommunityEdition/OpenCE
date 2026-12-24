"""Compile the production CE adapters against a small, asset-free engine boundary."""
import os
from pathlib import Path
import subprocess

from tools.harness import enum_with, function, read, structure


def compile_run(tmp_path, source):
    c = tmp_path / "check.c"
    exe = tmp_path / ("check.exe" if os.name == "nt" else "check")
    c.write_text(source)
    result = subprocess.run([os.environ.get("CC", "clang"), "-m32", "-std=gnu89",
        "-Werror", "-Wno-unused-function", "-D_CRT_SECURE_NO_WARNINGS", str(c), "-o", str(exe)],
        capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, result.stdout + result.stderr


COMMON = r"""
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define TRUE 1
#define FALSE 0
#define NONE -1
typedef int boolean;
#ifdef _WIN32
#define strcasecmp _stricmp
#else
#include <strings.h>
#define _stricmp strcasecmp
#endif
"""


def test_gamepad_appearance_rows_follow_detection_and_connection(tmp_path):
    source = read("port/linux/game/custom_edition_menu_gamepad.inl")
    constants = "\n".join(line for line in source.splitlines() if line.startswith("#define GP_"))
    buttons = read("port/linux/src/controller_buttons.c")
    options = source[source.index("struct gp_option\n"):source.index("static wchar_t const *const gp_player_names")]
    code = COMMON + read("port/linux/include/controller_buttons.h") + constants + r"""
#include <wchar.h>
static wchar_t const *const settings_off_on_names[] = { L"OFF", L"ON" };
static char const *const settings_off_on_values[] = { "false", "true" };
""" + options + function(buttons, "controller_button_style_index") + function(buttons, "controller_button_style_family") + r"""
#define CONTROLLER_REMAP_ACTIONS 1
static int pad_action_groups[1], connected, style, family;
void controller_device_get(short port, struct controller_device *device) { assert(!port); device->family=family; }
static struct { short page, group, owner, count[2], rows[2][GP_MAXIMUM_ROWS]; } gp;
static int keyboard_prompt_active(short port) { return !port && !connected; }
static int keyboard_prompt_pad_connected(short port) { return !port && connected; }
""" + function(source, "gp_style_option") + r"""
static int dualsense_connected(void) { return connected; }
static int text_is_number(const char *text, double *n) { return 0; }
static int setting_text(const char *key, char *text, int size, int defaults) {
    assert(defaults);
    strcpy(text, strstr(key, "_duke") ? "original" : strstr(key, "_slim") ? "slim" :
        strstr(key, "bumper") ? "modern" : "xbox_360");
    return 1;
}
""" + function(source, "gp_value_find") + function(source, "gp_slider_set") + function(source, "gp_button_style") + function(source, "gp_add") + function(source, "gp_rows_build") + r"""
int main(void) {
    short automatic, i, choice;
    gp.page = 2;
    assert(gp_options[GP_STYLE_FIRST].count == 15 && gp_options[GP_STYLE_FIRST + 1].count == 7);
    {
        static const wchar_t *names[] = {L"PS DEFAULT", L"PS MODERN", L"PS GEMS", L"PS DARK GEMS",
            L"SWITCH DEFAULT", L"SWITCH MODERN", L"SWITCH GEMS"};
        static const char *values[] = {"ps_classic", "ps_modern", "ps_gems", "ps_dark_gems",
            "switch_classic", "switch_modern", "switch_gems"};
        const struct gp_option *manual = &gp_options[GP_STYLE_FIRST];
        for (i = 0; i < 7; i++) {
            const struct gp_option *option = &gp_options[GP_STYLE_FIRST + (i < 4 ? CONTROLLER_PLAYSTATION : CONTROLLER_SWITCH)];
            int index = i < 4 ? i : i - 4;
            assert(gp_value_find(option, values[i]) == index && !wcscmp(option->shown[index], names[i]));
            assert(gp_value_find(manual, values[i]) == i + 7 && !wcscmp(manual->shown[i + 7], names[i]));
        }
    }
    assert(!strcmp(gp_options[GP_BUMPER].key, "display.hud_bumper_style"));
    assert(gp_options[GP_BUMPER].count == 3);
    for (choice = 0; choice < 3; choice++) {
        static const char *bumper[] = {"display.hud_bumper_style_duke", "display.hud_bumper_style_slim", "display.hud_bumper_style_360"};
        static const char *center[] = {"display.hud_start_back_style_duke", "display.hud_start_back_style_slim", "display.hud_start_back_style_360"};
        int row = GP_PRESET_FIRST + choice * 2;
        assert(!strcmp(gp_options[row].key, bumper[choice]) && gp_options[row].count == 3);
        assert(!strcmp(gp_options[row+1].key, center[choice]) && gp_options[row+1].count == 3);
    }
    for (i = GP_STYLE_FIRST; i <= GP_STYLE_FIRST + CONTROLLER_XBOX; i++) {
        short *value = &gp_options[i].value;
        assert(gp_value_find(&gp_options[i], "xbox_modern") == 2);
        assert(!wcscmp(gp_options[i].shown[2], L"XBOX CLASSIC FLAT"));
        for (choice = 0; choice < 3; choice++) {
            int row = GP_PRESET_FIRST + 2 * choice;
            gp_slider_set(i, value, choice + 3);
            assert(gp_options[row].value == choice && gp_options[row+1].value == choice);
            gp_slider_set(row, &gp_options[row].value, (choice + 1) % 3);
            gp_slider_set(row+1, &gp_options[row+1].value, (choice + 2) % 3);
            gp_slider_set(i, value, choice + 3);
            assert(gp_options[row].value == (choice + 1) % 3 && gp_options[row+1].value == (choice + 2) % 3);
            gp_slider_set(i, value, 0);
            gp_slider_set(i, value, choice + 3);
            assert(gp_options[row].value == choice && gp_options[row+1].value == choice);
        }
    }
    assert(!strcmp(gp_options[GP_MENU_GLYPH_STYLE].key, "display.menu_glyph_style"));
    assert(gp_options[GP_MENU_GLYPH_STYLE].count == 5);
    for (automatic = 0; automatic <= 1; automatic++) {
        gp_options[GP_AUTO_DETECT].value = automatic;
        gp_options[GP_MENU_GLYPH_STYLE].value = 3;
        for (family = CONTROLLER_UNKNOWN; family <= CONTROLLER_SWITCH; family++) {
            connected = family != CONTROLLER_UNKNOWN;
            for (choice = 0; choice < 2; choice++) {
                gp_options[GP_MENU_GLYPHS].value = choice;
                gp_rows_build();
                i = 1 + (automatic && !connected);
                assert(gp.rows[0][i] == GP_MENU_GLYPHS);
                assert((gp.rows[0][i+1] == GP_MENU_GLYPH_STYLE) == (choice && (!automatic || family == CONTROLLER_XBOX)));
                assert(gp_options[GP_MENU_GLYPH_STYLE].value == 3);
            }
        }
    }
    family = CONTROLLER_UNKNOWN;
    for (automatic = 0; automatic <= 1; automatic++)
        for (connected = 0; connected <= 1; connected++)
            for (choice = 0; choice < gp_options[GP_STYLE_FIRST].count; choice++) {
                gp_options[GP_AUTO_DETECT].value = automatic;
                gp_options[GP_STYLE_FIRST].value = choice;
                style = gp_button_style(gp_style_option());
                assert((style == CONTROLLER_XBOX_FLAT) == (choice == 2));
                assert((style == CONTROLLER_XBOX_DUKE) == (choice == 3));
                assert((style == CONTROLLER_XBOX_SLIM) == (choice == 4));
                assert((style == CONTROLLER_XBOX_360) == (choice == 5));
                assert((style >= 0 && style < 3) == (choice < 2));
                gp_rows_build();
                i = 0;
                assert(gp.rows[0][i++] == GP_AUTO_DETECT);
                if (automatic && !connected) assert(gp.rows[0][i++] == GP_KEYBOARD_GLYPHS);
                assert(gp.rows[0][i++] == GP_MENU_GLYPHS);
                if (!automatic && choice < 7) assert(gp.rows[0][i++] == GP_MENU_GLYPH_STYLE);
                if (!automatic || connected) assert(gp.rows[0][i++] == GP_NAVIGATION);
                assert(gp.rows[0][i++] == GP_STYLE_FIRST);
                if (style >= 0 && style < 3) assert(gp.rows[0][i++] == GP_BUMPER);
                if (choice >= 3 && choice <= 5) {
                    assert(gp.rows[0][i++] == GP_PRESET_FIRST + 2 * (choice - 3));
                    assert(gp.rows[0][i++] == GP_PRESET_FIRST + 2 * (choice - 3) + 1);
                }
                if (connected) {
                    assert(gp.rows[0][i++] == GP_ADAPTIVE_TRIGGERS);
                    assert(gp.rows[0][i++] == GP_TRIGGER_STRENGTH);
                    assert(gp.rows[0][i++] == GP_LIGHTBAR);
                }
                assert(gp.count[0] == i && gp.count[1] == 0);
            }
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_pause_center_uses_drawn_pieces_and_rows(tmp_path):
    source = read("port/linux/game/custom_edition_menu_tags.inl")
    code = COMMON + r"""
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))
struct reference { long index; };
struct ui_widget_child_reference { struct reference widget_tag; short horizontal_offset, vertical_offset; };
struct ui_widget_definition {
    struct { short x0, y0, x1, y1; } bounds;
    struct { long count; struct ui_widget_child_reference *address; } child_widgets;
    struct reference background_bitmap;
};
static struct ui_widget_definition widgets[8];
#define tag_get(group,index) (&widgets[index])
""" + structure(source, "pause_extent") + "\n" + function(source, "pause_child_extent")
    code += "\n" + function(source, "custom_edition_pause_center") + r"""
int main(void)
{
    struct ui_widget_child_reference parts[] = {{{2},0,0},{{3},16,0},{{2},202,0}};
    struct ui_widget_child_reference rows[] = {{{4},0,0},{{4},0,35},{{4},0,70},{{4},0,105},{{4},0,140}};
    struct ui_widget_child_reference children[] = {{{0},210,164},{{1},218,192},{{5},235,210}};
    struct ui_widget_definition screen = {{0,0,640,480},{2,children}};
    widgets[0].child_widgets.address = parts; widgets[0].child_widgets.count = 3;
    widgets[0].bounds.y1 = 154;
    widgets[1].child_widgets.address = rows; widgets[1].child_widgets.count = 5;
    widgets[2].bounds.x1 = 16; widgets[3].bounds.x1 = 186;
    widgets[2].bounds.y1 = widgets[3].bounds.y1 = 200;
    widgets[4].bounds.x1 = 202; widgets[4].bounds.y1 = 27;
    assert(custom_edition_pause_center(&screen, 1));
    assert(children[0].horizontal_offset == 211 && children[0].vertical_offset == 140);
    assert(children[1].horizontal_offset == 219 && children[1].vertical_offset == 156);
    screen.bounds.y1 = 240; screen.child_widgets.count = 3; widgets[5].bounds.y1 = 20;
    assert(custom_edition_pause_center(&screen, 1));
    assert(children[0].vertical_offset == 20 && children[1].vertical_offset == 24);
    assert(children[2].vertical_offset == 195);
    parts[1].horizontal_offset++;
    assert(!custom_edition_pause_center(&screen, 1));
    assert(children[0].vertical_offset == 20 && children[1].vertical_offset == 24);
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_texture_coordinates_follow_pixels_not_active_map(tmp_path):
    source = read("port/linux/src/xbox_textures.c")
    metadata = source[source.index("struct custom_edition_texels\n"):
        source.index("void halo_custom_edition_texels_forget(")]
    metadata += function(source, "halo_custom_edition_texels_forget")
    code = COMMON + r"""
typedef unsigned long DWORD;
typedef unsigned int GLuint, GLenum;
typedef int BOOL;
#define NUMBER_OF_CUSTOM_EDITION_CHANNEL_ORDERS 4
#define _custom_edition_channels_xbox 0
#define GL_TEXTURE_2D 2
#define _texel_p8 8
#define platform_log(...) ((void)0)
#define text_hires_atlas_texture(...) 0
#define menu_art_texture(...) 0
#define hud_hires_placeholder_texture(...) 0
#define hud_hires_override_texture(...) 0
#define hud_hires_override_coverage(...) 0
#define hud_hires_override_point_threshold(...) 0
#define hud_hires_upscale_at(...) 0
#define hud_hires_upscale_texture(...) 0
#define high_res_hud() 0
#define texture_entry_pixels_valid(...) 0
#define decode_level(...) 0
struct info { int kind; };
static struct info format_information(unsigned long format) { struct info r = {0}; return r; }
"""
    code += structure(read("port/linux/src/xgpu.h"), "xgpu_texture_description")
    code += structure(source, "texture_entry") + metadata + function(source, "texture_entry_result")
    code += r"""
int main(void)
{
    struct texture_entry entry = {0};
    struct xgpu_texture_description shown;
    GLenum target;
    entry.address = 4096;
    entry.override = -1;
    entry.description.linear = TRUE;
    entry.description.pitch = 1280;
    entry.description.width = 320;
    entry.description.height = 240;
    texture_entry_result(&entry, &target, &shown);
    assert(shown.linear); /* Xbox loading picture, before a CE registration. */
    halo_custom_edition_texels_register((void *)8192, 0, TRUE);
    texture_entry_result(&entry, &target, &shown);
    assert(shown.linear); /* A CE map's bitmap does not change engine textures. */
    entry.address = 8192;
    texture_entry_result(&entry, &target, &shown);
    assert(!shown.linear && entry.description.linear && shown.pitch == 1280);
    halo_custom_edition_texels_channels((void *)8192, 1);
    texture_entry_result(&entry, &target, &shown);
    assert(shown.linear && custom_edition_texels_order(8192) == 1);
    halo_custom_edition_texels_register((void *)8192, 1, TRUE);
    halo_custom_edition_texels_channels((void *)8192, 0);
    texture_entry_result(&entry, &target, &shown);
    assert(shown.linear && custom_edition_texels_order(8192) == 0);
    halo_custom_edition_texels_register((void *)8192, 0, TRUE);
    halo_custom_edition_texels_forget();
    texture_entry_result(&entry, &target, &shown);
    assert(shown.linear && custom_edition_texel_count == 0); /* CE -> Xbox/MCC */
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_new_game_is_confirmed_atomic_and_session_owned(tmp_path):
    code = COMMON + r"""
struct widget_instance { long definition_tag_index; };
struct network_game_server { int unused; } servers[2];
struct game_variant { int value; };
struct game_variant_options { int value; };
struct network_game { struct { char name[64]; } map; struct game_variant variant;
    struct game_variant_options variant_options; } games[2] = {{{"custom_maps\\alpha"}, {5}, {3}}};
static struct network_game_server *server = &servers[0];
static int ce = 1, mcc, running = 1, map_allowed = 1, profile_allowed = 1;
static int map_changes, variant_changes, ended, selected, variant_value;
static const char *maps[2] = { "custom_maps\\alpha", "custom_maps\\beta" };
static struct { short chosen; } map_list;
static struct { short gametype_chosen, bank_count, gametype_count, bank[2]; long gametypes[2]; }
    multiplayer = {0, 1, 1, {0, 0}, {0x80000001, 0}};
static int custom_edition_cache_tags_loaded(void) { return ce; }
static int mcc_cache_tags_loaded(void) { return mcc; }
static int pc_menu_tag(long index) { return index == 99; }
static struct network_game_server *global_network_game_server_get(void) { return server; }
static void map_list_update(struct widget_instance *list) {}
static void gametype_list_update(struct widget_instance *list) {}
static short ui_widget_port_multiplayer_maps(const char *const **names, short *last)
{ *names = maps; return 2; }
static int game_engine_running(void) { return running; }
static void game_engine_end_game(void) { ended++; }
static int playlist_profile_get(long index, struct game_variant *variant)
{ variant->value = 42; return profile_allowed; }
static int playlist_profile_get_options(long index, struct game_variant_options *options)
{ options->value = 7; return profile_allowed; }
static int network_game_is_splitscreen_local(void) { return 0; }
static int cache_files_map_plays_multiplayer(const char *map, char *build) { return map_allowed; }
static void cache_files_show_multiplayer_unavailable(const char *map, char *build) {}
static int saved_game_file_get_path_to_enclosing_directory(long profile, char *path) { return 0; }
static void saved_game_file_remember_last_used_multiplayer_variant_directory(const char *path) {}
static struct network_game *network_game_server_get_game(struct network_game_server *s)
{ return &games[s - servers]; }
static char stage_map[64];
static int stage_variant, ui_variant, ui_options;
static void game_engine_override_map_name(const char *name) { strcpy(stage_map, name); }
static void game_engine_override_game_variant(const struct game_variant *v) { stage_variant = v->value; }
static void player_ui_set_game_variant(struct game_variant *v) { ui_variant = v->value; }
static void player_ui_set_game_variant_options(const struct game_variant_options *o) { ui_options = o->value; }
static int ui_widget_port_multiplayer_map_choose(short index)
{ if (!map_allowed) return 0; map_changes++; selected = index; return 1; }
static int ui_widget_port_game_variant_set(struct game_variant *v, struct game_variant_options *o)
{ variant_changes++; variant_value = v->value; assert(o->value == 7); return 1; }
"""
    code += read("port/linux/game/custom_edition_menu_session.inl")
    code += r"""
int main(void)
{
    struct widget_instance list = {1};
    boolean deleted = FALSE;
    assert(pc_menu_map_stash(&list));
    assert(!pc_menu_new_game_apply());
    assert(!map_changes && !variant_changes); /* Abandoned map cannot apply. */
    assert(pc_menu_map_stash(&list));
    custom_edition_menu_cancel_draft();
    assert(!pc_menu_new_game_begin(&list, &deleted));
    assert(!ended);
    assert(pc_menu_map_stash(&list));
    multiplayer.gametype_chosen = -1;
    assert(!pc_menu_new_game_begin(&list, &deleted));
    multiplayer.gametype_chosen = 0;
    profile_allowed = 0;
    assert(!pc_menu_new_game_begin(&list, &deleted));
    assert(!ended);
    profile_allowed = 1;
    assert(pc_menu_new_game_begin(&list, &deleted));
    assert(!deleted); /* Ending a match did not synchronously free a widget. */
    custom_edition_menu_cancel_draft(); /* Deliberate postgame UI closure. */
    map_allowed = 0;
    assert(!pc_menu_new_game_apply());
    assert(!map_changes && !variant_changes); /* Failed map: neither half applied. */
    map_allowed = 1;
    assert(pc_menu_map_stash(&list));
    assert(pc_menu_new_game_begin(&list, &deleted));
    maps[0] = "custom_maps\\beta"; maps[1] = "custom_maps\\alpha";
    profile_allowed = 0; /* Confirmed profile is a snapshot, not a stale file index. */
    assert(pc_menu_new_game_apply());
    assert(selected == 1 && map_changes == 1 && variant_changes == 1 && variant_value == 42);
    assert(!pc_menu_new_game_apply());
    assert(pc_menu_map_stash(&list));
    assert(pc_menu_restart_game(&deleted));
    assert(pc_menu_new_game_apply());
    assert(map_changes == 1 && variant_changes == 1); /* Restart discards draft. */
    /* Restart sets the next round up with this game's map, gametype and options. */
    assert(!strcmp(stage_map, "custom_maps\\alpha") && stage_variant == 5 && ui_variant == 5 && ui_options == 3);
    profile_allowed = 1;
    assert(pc_menu_map_stash(&list));
    assert(pc_menu_new_game_begin(&list, &deleted));
    custom_edition_menu_server_dispose(server);
    assert(!pc_menu_new_game_apply());
    assert(pc_menu_map_stash(&list));
    assert(pc_menu_new_game_begin(&list, &deleted));
    server = &servers[1];
    assert(!pc_menu_new_game_apply());
    ce = 0;
    assert(!pc_menu_map_stash(&list) && !pc_menu_restart_game(&deleted));
    ce = 1; mcc = 1;
    assert(!pc_menu_map_stash(&list) && !pc_menu_restart_game(&deleted));
    mcc = 0; list.definition_tag_index = 99;
    assert(!pc_menu_map_stash(&list));
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_map_caption_identity_survives_missing_stock_maps(tmp_path):
    code = COMMON + r"""
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
static const char *maps[] = {"custom_maps\\my_map", "custom_maps\\infinity", "levels\\test\\bloodgulch\\bloodgulch"};
static short ui_widget_port_multiplayer_maps(const char *const **names, short *last)
{ *names = maps; return 3; }
""" + function(read("port/linux/game/menu_functions.c"), "ce_menu_stock_map")
    code += r"""
int main(void)
{
    assert(ce_menu_stock_map(0) == NONE);
    assert(ce_menu_stock_map(1) == 16);
    assert(ce_menu_stock_map(2) == 9);
    assert(ce_menu_stock_map(-1) == NONE && ce_menu_stock_map(3) == NONE);
    return 0;
}
"""
    compile_run(tmp_path, code)



def test_ce_npot_header_retains_mips_and_rejects_unsupported_layouts(tmp_path):
    source = read("port/linux/game/custom_edition_bitmaps.c")
    renderer = read("port/linux/src/xbox_textures.c")
    defines = "\n".join(line for line in read("port/include/xdk/xdk_d3d8.h").splitlines()
        if line.startswith(("#define D3DFORMAT_", "#define D3DSIZE_", "#define D3DTEXTURE_")))
    code = COMMON + defines + r"""
typedef unsigned long DWORD;
typedef int BOOL;
#define TEST_FLAG(flags, bit) ((flags) & (1 << (bit)))
struct bitmap_data { int type, depth, width, height, flags, format, mipmap_count, pixels_size; };
struct D3DBaseTexture { unsigned long Format, Size; };
static int ce = 1, mcc;
static int custom_edition_cache_tags_loaded(void) { return ce; }
static int mcc_cache_tags_loaded(void) { return mcc; }
static int bitmap_verify(struct bitmap_data *b, int import) { return b->width > 0 && b->height > 0; }
static long bitmap_get_pixel_data_size(struct bitmap_data *b) { return 14728; }
static int bitmap_format_to_d3d_format(int format, int flags) { return format; }
struct format_information { int kind, linear, bytes; };
static struct format_information format_information(unsigned long format)
{ struct format_information info = {1, 0, 8}; return info; }
static int kind_compressed(int kind) { return kind == 1; }
"""
    code += "\n".join(enum_with(source, member) for member in
        ["_bitmap_type_2d", "_bitmap_format_a8,", "_bitmap_has_power_of_two_dimensions_bit"])
    code += "\n".join(function(source, name) for name in ["power_of_two", "bitmap_format_drawable",
        "bitmap_npot_compressed", "bitmap_readable", "custom_edition_bitmap_hardware_format"])
    code += structure(read("port/linux/src/xgpu.h"), "xgpu_texture_description")
    code += "\n".join(function(renderer, name) for name in ["level_dimension", "xgpu_texture_describe",
        "level_bytes", "xgpu_texture_level_offset", "xgpu_texture_face_size"])
    code += r"""
int main(void)
{
    struct bitmap_data bitmap = {0, 1, 200, 112, 2, 14, 2, 14728};
    struct D3DBaseTexture header = {0};
    struct xgpu_texture_description description;
    assert(custom_edition_bitmap_hardware_format(&bitmap, &header));
    xgpu_texture_describe(header.Format, header.Size, &description);
    assert(description.width == 200 && description.height == 112);
    assert(description.levels == 3 && !description.linear && description.compressed);
    assert(xgpu_texture_face_size(&description) == 14728);
    assert(xgpu_texture_level_offset(&description, 2) == 14000);
    ce = 0;
    assert(!custom_edition_bitmap_hardware_format(&bitmap, &header));
    ce = 1; mcc = 1;
    assert(!custom_edition_bitmap_hardware_format(&bitmap, &header));
    mcc = 0;
    bitmap.pixels_size--;
    assert(!bitmap_readable(&bitmap));
    bitmap.pixels_size++;
    bitmap.type = _bitmap_type_3d;
    assert(!bitmap_readable(&bitmap));
    bitmap.type = _bitmap_type_2d;
    bitmap.format = _bitmap_format_a8;
    bitmap.flags = 0;
    assert(!bitmap_readable(&bitmap)); /* Unswizzled NPOT bytes are not Xbox swizzle. */
    bitmap.format = _bitmap_format_dxt1;
    bitmap.flags = 2;
    bitmap.width = 5000;
    assert(!bitmap_readable(&bitmap)); /* Size word cannot hold this width. */
    bitmap.width = 200;
    bitmap.flags |= (1 << _bitmap_swizzled_bit);
    assert(!bitmap_readable(&bitmap));
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_gamepad_footer_and_description_use_the_authored_columns(tmp_path):
    source = read("port/linux/game/custom_edition_menu_gamepad.inl")
    code = COMMON + r"""
typedef struct { short x, y; } point2d;
typedef struct { short y0, x0, y1, x1; } rectangle2d;
struct widget_instance { long definition_tag_index; short horizontal_offset, vertical_offset; };
static struct {
    short left_x, right_x, page;
    boolean active;
    struct widget_instance *footer_help;
    rectangle2d description, hint;
} gp;
static void pc_menu_widget_text_bounds(long tag, rectangle2d *bounds, short *offset)
{
    rectangle2d authored[] = {{0, 0, 240, 280}, {321, 68, 400, 550}};
    *bounds = authored[tag];
    *offset = 0;
}
""" + function(read("source/math/integer_math.c"), "offset_rectangle2d")
    code += function(source, "gp_layout_init") + function(source, "pc_menu_gamepad_help_bounds")
    code += r"""
int main(void)
{
    struct widget_instance available = {0, 20, 110}, used = {0, 340, 110};
    struct widget_instance help = {1, 272, -60}, button = {0, 380, 450};
    point2d offset = {11, 42};
    rectangle2d box;
    boolean center;
    gp.active = TRUE;
    gp_layout_init(&available, &used, &help, &button);
    assert(!pc_menu_gamepad_help_bounds(&help, offset, &box, &center));
    available.horizontal_offset = 340; used.horizontal_offset = 20;
    help.horizontal_offset = 0; help.vertical_offset = 35; button.vertical_offset = 415;
    gp_layout_init(&available, &used, &help, &button);
    assert(pc_menu_gamepad_help_bounds(&help, offset, &box, &center) && center);
    assert(box.x0 == 20 + 11 && box.x1 == 620 + 11);
    assert(box.y0 == 356 + 7 && box.y1 == 409 + 7);
    gp.page = 1;
    assert(pc_menu_gamepad_help_bounds(&help, offset, &box, &center) && !center);
    assert(box.x0 >= 340 + 11 && box.x1 <= 620 + 11);
    assert(box.y0 == 110 + 7 && box.y1 == 350 + 7);
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_gamepad_page_allocation_is_transactional(tmp_path):
    code = COMMON + r"""
#include <wchar.h>
#define MAX(a,b) ((a) > (b) ? (a) : (b))
struct widget_instance {
    struct widget_instance *parent, *child, *focused_child, *next, *previous;
    short horizontal_offset, vertical_offset;
    struct { struct { short selected_index; } list; } parameters;
};
static struct {
    short count[2], built_count[2], rows[2][16], built[2][16];
    struct widget_instance tpl[2];
    struct widget_instance *footer_help;
    short base, pitch, page;
    long spinner_tag;
} gp;
static struct widget_instance lists[2];
static int allocation, fail_at = -1, live;
static struct widget_instance *gp_list(struct widget_instance *screen, short column) { return &lists[column]; }
static struct widget_instance *named(struct widget_instance *row, const char *name, short index)
{ return row->child; }
static struct widget_instance *ui_widget_port_clone_row(struct widget_instance *source)
{
    struct widget_instance *row, *last;
    if (allocation++ == fail_at) return NULL;
    row = calloc(1, sizeof(*row)); live++; row->parent = source->parent;
    last = source->parent->child;
    if (!last) source->parent->child = row;
    else { while (last->next) last = last->next; last->next = row; row->previous = last; }
    return row;
}
static void ui_widget_delete(struct widget_instance *row)
{
    if (row->previous) row->previous->next = row->next;
    else row->parent->child = row->next;
    if (row->next) row->next->previous = row->previous;
    free(row); live--;
}
static int gp_slider(short code, const wchar_t *const **values, short *count, short **value)
{ static short v; static const wchar_t *labels[2] = {L"A",L"B"}; *values=labels;*count=2;*value=&v;return 1; }
static short gp_slider_x(short code) { return 0; }
static struct widget_instance *ui_widget_port_add_spinner(struct widget_instance *row, long tag,
    short x, short y, const wchar_t *const *values, short count)
{ return allocation++ == fail_at ? NULL : row; }
""" + function(read("port/linux/game/custom_edition_menu_gamepad.inl"), "gp_sync_columns")
    code += r"""
int main(void)
{
    struct widget_instance screen = {0};
    struct widget_instance *old[2];
    int failure, column;
    gp.spinner_tag = 1;
    for (column=0; column<2; column++) {
        gp.tpl[column].parent = &lists[column];
        gp.built_count[column] = -1;
        gp.count[column] = 1;
        gp.rows[column][0] = column;
    }
    assert(gp_sync_columns(&screen));
    assert(live == 2);
    old[0] = lists[0].child; old[1] = lists[1].child;
    for (failure=0; failure<8; failure++) {
        for (column=0; column<2; column++) {
            gp.count[column] = 2;
            gp.rows[column][0] = 10 + column;
            gp.rows[column][1] = 20 + column;
        }
        allocation=0; fail_at=failure;
        assert(!gp_sync_columns(&screen));
        assert(live==2 && lists[0].child==old[0] && lists[1].child==old[1]);
        assert(lists[0].focused_child==old[0] && lists[1].focused_child==old[1]);
        assert(gp.count[0]==1 && gp.rows[0][0]==0 && gp.count[1]==1 && gp.rows[1][0]==1);
    }
    fail_at=-1;
    for (column=0; column<2; column++) { gp.count[column]=2;gp.rows[column][0]=30+column; }
    assert(gp_sync_columns(&screen));
    assert(live==4 && gp.built[0][0]==30 && gp.built[1][0]==31);
    for (column=0; column<2; column++) {
        assert(lists[column].child->parent==&lists[column]);
        while(lists[column].child) ui_widget_delete(lists[column].child);
    }
    assert(!live);
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_settings_pages_replace_only_their_own_rows(tmp_path):
    settings = read("port/linux/game/custom_edition_menu_settings.inl")
    code = COMMON + r"""
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
struct widget_instance {
    char const *name;
    struct widget_instance *parent, *child, *previous, *next, *focused_child;
    struct { struct { short selected_index; } list; } parameters;
};
static struct widget_instance list, original, bar, caption, staged[3], *ce_network_list;
static short net_page, allocations, fail_at;
static struct { short page; wchar_t const *label, *help; wchar_t const **shown; short count; }
    net_rows[] = {{0}, {0}, {0}};
static struct widget_instance *named(struct widget_instance *owner, char const *name, int index)
{ return !strcmp(name, "network_button_bar") ? &bar : &original; }
static void net_apply(struct widget_instance *owner) { assert(owner == &list); }
static struct widget_instance *ui_widget_port_inject_row(struct widget_instance *source,
    struct widget_instance *before, short y, wchar_t const *label, wchar_t const *help,
    wchar_t const *const *values, short count)
{
    struct widget_instance *row;
    assert(source->parent == &list && before->parent == &list && before->previous);
    if (allocations == fail_at) return NULL;
    row = &staged[allocations++];
    row->parent = &list;
    row->previous = before->previous;
    row->next = before;
    row->previous->next = row;
    before->previous = row;
    return row;
}
static void ui_widget_delete(struct widget_instance *row)
{
    assert(row != &bar && row->parent == &list);
    if (row->previous) row->previous->next = row->next;
    else list.child = row->next;
    if (row->next) row->next->previous = row->previous;
    row->parent = NULL;
}
""" + "\n".join(function(settings, name) for name in (
        "settings_button_bar", "settings_focus_row", "settings_discard_rows", "settings_replace_rows", "net_build",
    )) + r"""
int main(void)
{
    short failure;
    list.child = list.focused_child = &original;
    original.name = "op_connection_type";
    original.parent = bar.parent = &list;
    original.next = &bar;
    bar.previous = &original;
    for (failure = 0; failure < 3; failure++) {
        allocations = 0;
        fail_at = failure;
        assert(!net_build(&list, 0, 1));
        assert(list.child == &original && list.focused_child == &original);
        assert(original.next == &bar && bar.previous == &original && !ce_network_list);
    }
    /* A recursive name lookup can find a button bar or a donor on another list. */
    bar.parent = &original;
    assert(!net_build(&list, 0, 0));
    bar.parent = &list;
    original.parent = &bar;
    assert(!net_build(&list, 0, 0));
    original.parent = &list;
    list.child = &bar;
    bar.next = &original;
    bar.previous = NULL;
    original.previous = &bar;
    original.next = NULL;
    assert(!net_build(&list, 0, 0));
    list.child = &original;
    original.previous = bar.next = NULL;
    original.next = &bar;
    bar.previous = &original;
    allocations = 0;
    fail_at = -1;
    assert(net_build(&list, 0, 1));
    assert(!original.parent && list.child == staged && bar.previous == staged + 2);
    assert(list.focused_child == staged + 1 && list.parameters.list.selected_index == 1);
    assert(ce_network_list == &list);
    /* Audio keeps the author's caption beside the new rows. */
    list.child = &caption;
    caption.parent = original.parent = &list;
    caption.name = "heading";
    caption.next = &original;
    original.previous = &caption;
    original.next = staged;
    staged[0].previous = &original;
    settings_replace_rows(&list, &original, 1, TRUE);
    assert(list.child == &caption && caption.next == staged && !original.parent);
    assert(list.focused_child == staged && list.parameters.list.selected_index == 1);
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_authored_team_controls_follow_identity(tmp_path):
    source = read("port/linux/game/menu_functions.c")
    code = COMMON + r"""
struct widget_instance { const char *name; struct widget_instance *next; };
struct event_record { int controller; };
static int requested = -1;
static boolean campaign_fail(void) { return FALSE; }
static boolean pc_menu_team_set(struct widget_instance *w, struct event_record *e, char team)
{
    assert(e->controller == 2);
    requested = team;
    return TRUE;
}
""" + function(source, "pc_menu_team_choose") + r"""
int main(void)
{
    struct widget_instance blue = {"blue_team_button", NULL};
    struct widget_instance back = {"back", &blue};
    struct widget_instance red = {"red_team_button", &back};
    struct event_record event = {2};
    assert(pc_menu_team_choose(&red, &event) && requested == 0);
    assert(!pc_menu_team_choose(&back, &event) && requested == 0);
    assert(pc_menu_team_choose(&blue, &event) && requested == 1);
    blue.name = NULL;
    assert(!pc_menu_team_choose(&blue, &event) && requested == 1);
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_team_scores_without_a_player_on_the_team(tmp_path):
    modes = {"ctf": "scores", "slayer": "team_score", "oddball": "team_score",
             "king": "score", "race": "team_laps"}
    code = COMMON + "enum {" + ", ".join(f"game_engine_{mode}" for mode in modes) + "};\n"
    code += r"""
enum { _distributed_infection_role_none, _distributed_infection_role_human, _distributed_infection_role_zombie };
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 4
static struct { struct { struct { int role, score; } players[4]; } state; } infection;
static struct { int type; } engine, *game_engine;
static int infected;
static int infection_enabled(void) { return infected; }
"""
    for mode, field in modes.items():
        code += f"static struct {{ long {field}[2]; }} {mode}_globals;\n"
        code += function(read(f"source/game/game_engine_{mode}.c"), f"{mode}_get_team_score") + "\n"
    source = read("port/linux/game/infection.c")
    code += function(source, "infection_role_score") + "\n" + function(source, "infection_team_score") + "\n"
    code += function(read("source/game/game_engine.c"), "game_engine_get_team_score") + "\n"
    code += "int main(void) {\n    assert(game_engine_get_team_score(0) == 0);\n    game_engine = &engine;\n"
    for index, (mode, field) in enumerate(modes.items(), 1):
        code += f"""
    engine.type = game_engine_{mode};
    {mode}_globals.{field}[0] = {index + 10};
    {mode}_globals.{field}[1] = -{index};
    assert(game_engine_get_team_score(0) == {index + 10});
    assert(game_engine_get_team_score(1) == -{index});
"""
    code += r"""
    engine.type = game_engine_slayer;
    infected = TRUE;
    infection.state.players[1].role = _distributed_infection_role_zombie;
    infection.state.players[1].score = 2;
    infection.state.players[2].role = _distributed_infection_role_zombie;
    infection.state.players[2].score = 3;
    assert(game_engine_get_team_score(0) == 0 && game_engine_get_team_score(1) == 5);
    infection.state.players[2].role = _distributed_infection_role_human;
    assert(game_engine_get_team_score(0) == 3 && game_engine_get_team_score(1) == 2);
    assert(game_engine_get_team_score(-1) == 0 && game_engine_get_team_score(2) == 0);
    return 0;
}
"""
    compile_run(tmp_path, code)


def test_server_setup_scrolls_visible_options_above_help(tmp_path):
    import xml.etree.ElementTree as ET

    base = "main_menu/multiplayer_type_select/server_settings/"
    xml = ET.fromstring(read("port/assets/menus/ce/main_menu.multiplayer_type_select.server_settings.xml"))
    widgets = {w.get("name"): w for w in xml.findall("widget")}
    children = widgets[base + "options_menu"].findall("child")
    rows = [c.get("widget").split("/")[-1] for c in children[:-1]]
    assert children[-1].get("widget") == base + "button_bar"
    row_height = int(widgets[base + rows[0]].get("height"))
    help_top = int(widgets[base + "help"].get("top"))
    assert all(int(widgets[base + r].get("height")) == row_height for r in rows)
    source = read("port/linux/game/menu_functions.c")
    code = COMMON + r"""
#define PIN(x,l,h) ((x)<(l)?(l):((x)>(h)?(h):(x)))
#define MAX(a,b) ((a)>(b)?(a):(b))
struct widget_instance { char *name; short visible, vertical_offset, definition_tag_index;
    struct widget_instance *child, *next, *parent, *focused_child; };
static struct widget_instance screen, list, up, down;
static short server_settings_first_row;
static int pc_menu_tag(long tag) { return tag == 1; }
static struct widget_instance *named(struct widget_instance *w, const char *name, int n)
{
    assert(w == &screen);
    if (!strcmp(name, "options_menu")) return &list;
    return !strcmp(name, "scroll_up_arrow") ? &up : &down;
}
static void visible_set(struct widget_instance *w, int value) { w->visible = value; }
"""
    code += enum_with(source, "SERVER_SETTINGS_VISIBLE_ROWS =") + "\n"
    code += function(source, "server_settings_place_rows") + "\n"
    code += function(source, "pc_menu_setup_scroll_target") + "\n"
    code += "static struct widget_instance rows[] = {" + ", ".join('{"' + r + '"}' for r in rows) + ', {"bar"}};\n'
    code += f"enum {{ row_count = {len(rows)}, row_height = {row_height}, help_top = {help_top} }};\n"
    code += r"""
int main(void) {
    int mode, coop, i, step, index, bottom;
    struct widget_instance *target;
    screen.name = "server_settings_screen";
    list.child = rows; list.parent = up.parent = down.parent = &screen;
    up.name = "scroll_up_arrow"; down.name = "scroll_down_arrow";
    up.definition_tag_index = down.definition_tag_index = 1;
    for (i = 0; i < row_count; i++) rows[i].next = &rows[i + 1];
    rows[row_count].vertical_offset = 414;
    for (mode = 0; mode < 3; mode++) for (coop = 0; coop <= 1; coop++) {
        for (i = 0; i < row_count; i++) {
            const char *name = rows[i].name;
            rows[i].visible = !strcmp(name, "op_listing") ? mode > 0 :
                !strcmp(name, "op_password") ? mode == 2 :
                (!strcmp(name, "op_coop_options") || !strcmp(name, "op_voice_options")) ? coop :
                i > 7 ? !coop : 1;
        }
        server_settings_first_row = 0;
        for (step = 0; step < row_count * 2; step++) {
            index = step < row_count ? step : row_count * 2 - step - 1;
            if (!rows[index].visible) continue;
            list.focused_child = &rows[index];
            server_settings_place_rows(&list);
            assert(rows[index].vertical_offset >= 73);
            bottom = 73;
            for (i = 0; i < row_count; i++) {
                if (!rows[i].visible || rows[i].vertical_offset < 0) continue;
                assert(rows[i].vertical_offset >= bottom);
                bottom = rows[i].vertical_offset + row_height;
            }
            assert(bottom < help_top && rows[row_count].vertical_offset == 414);
            if (down.visible) {
                target = pc_menu_setup_scroll_target(&down);
                assert(target && target->visible && target->vertical_offset < 0);
                list.focused_child = target;
                server_settings_place_rows(&list);
                assert(target->vertical_offset >= 73);
            }
            if (up.visible) {
                target = pc_menu_setup_scroll_target(&up);
                assert(target && target->visible && target->vertical_offset < 0);
            }
        }
    }
    return 0;
}
"""
    compile_run(tmp_path, code)
