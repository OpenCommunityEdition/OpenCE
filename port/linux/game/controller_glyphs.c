/* Optional controller-family artwork. Legacy Xbox renderers remain the fallback;
 * callers identify their own map's controller entries before reaching this code. */
#include "cseries.h"
#include "memory/data.h"
#include "controller_buttons.h"
#include "controller_glyphs.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_group.h"
#include "game/players.h"
#include "game/game.h"
#include "render/render.h"
#include "interface/hud_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.h"
#include "text/draw_string.h"
#include "hud_button_layout.h"
#include <string.h>

char const *config_string(char const *name);
long hud_hires_asset_count(void);
char const *hud_hires_asset_tag(long asset);
void hud_hires_register_placeholder(long asset, unsigned long const *texture);

struct controller_glyph_asset
{
    char const *tag;
    short bounds[4];
};
#include "controller_glyph_assets.h"

/* Key by artwork rather than the current player: mixed-controller split screen
 * never invalidates another viewport's textures. Released at map teardown. */
static struct
{
    struct bitmap_data *bitmap;
    long asset;
    boolean attempted;
    void (*unbind)(unsigned long const *);
} controller_glyph_cache[NUMBEROF(controller_glyph_assets)];

short controller_glyph_style(void)
{
    short port = render.local_player_index;
    long player_index;
    if (port >= 0 && port < 4)
    {
        player_index = local_player_get_player_index(port);
        if (player_index != NONE) port = player_get(player_index)->local_player_index;
    }
    return (short)controller_button_style_for_port(port);
}

void controller_glyphs_dispose(void)
{
    long i;
    for (i = 0; i < NUMBEROF(controller_glyph_cache); i++)
    {
        if (controller_glyph_cache[i].bitmap)
        {
            hud_hires_register_placeholder(controller_glyph_cache[i].asset, NULL);
            if (controller_glyph_cache[i].unbind)
                controller_glyph_cache[i].unbind(controller_glyph_cache[i].bitmap->hardware_format);
            bitmap_delete(controller_glyph_cache[i].bitmap);
        }
    }
    memset(controller_glyph_cache, 0, sizeof(controller_glyph_cache));
}

static short controller_glyph_asset_index(short style, short slot)
{
    static char const *const bumpers[] = {
        "display.hud_bumper_style_duke", "display.hud_bumper_style_slim", "display.hud_bumper_style_360"};
    static char const *const start_back[] = {
        "display.hud_start_back_style_duke", "display.hud_start_back_style_slim", "display.hud_start_back_style_360"};
    short family;
    int preset = controller_xbox_preset(style);
    char const *choice;

    if (style < 0 || style >= CONTROLLER_BUTTON_STYLE_COUNT || slot < 0 || slot > CONTROLLER_BACK_SLOT)
        return NONE;
    if (slot >= CONTROLLER_START_SLOT)
    {
        short offset = slot - CONTROLLER_START_SLOT;
        if (style < CONTROLLER_XBOX_FLAT) return GLYPH_XBOX_ORIGINAL_START_BACK + offset;
        if (style == CONTROLLER_XBOX_FLAT) return GLYPH_XBOX_FLAT_START_BACK + offset;
        if (style == CONTROLLER_XBOX_ONE) return GLYPH_XBOX_ONE_START_BACK + offset;
        if (preset < 0) return NONE;
        choice = config_string(start_back[preset]);
        if (!strcmp(choice, "original")) return GLYPH_XBOX_ORIGINAL_START_BACK + offset;
        if (!strcmp(choice, "slim")) return GLYPH_XBOX_SLIM_START_BACK + offset;
        return GLYPH_XBOX_360_START_BACK + offset;
    }
    if ((slot == 4 || slot == 5) && (style < CONTROLLER_XBOX_FLAT || preset >= 0))
    {
        choice = config_string(preset >= 0 ? bumpers[preset] : "display.hud_bumper_style");
        if (!strcmp(choice, "slim")) return GLYPH_XBOX_SLIM_BUMPERS + slot - 4;
        if (strcmp(choice, "modern")) return NONE;
        style = CONTROLLER_XBOX_FLAT;
    }
    if (style < CONTROLLER_XBOX_FLAT) return NONE;
    if (slot < 4)
    {
        if (style == CONTROLLER_XBOX_DUKE) return GLYPH_XBOX_DUKE_FACES + slot;
        if (style == CONTROLLER_XBOX_SLIM || style == CONTROLLER_XBOX_360) return GLYPH_XBOX_360_FACES + slot;
        if (style == CONTROLLER_XBOX_ONE) return GLYPH_XBOX_ONE_FACES + slot;
        return (short)((style - CONTROLLER_XBOX_FLAT) * 4 + slot);
    }
    family = (short)(controller_button_style_family(style) - CONTROLLER_XBOX);
    return (short)(32 + family * 10 + slot - 4);
}

/* the menu and HUD must share one placeholder per asset */
static struct bitmap_data *controller_glyph_asset_bitmap(short key)
{
    struct bitmap_data *bitmap;
    long asset;
    if (!controller_glyph_cache[key].attempted)
    {
        controller_glyph_cache[key].attempted = TRUE;
        for (asset = 0; asset < hud_hires_asset_count(); asset++)
        {
            if (strcmp(hud_hires_asset_tag(asset), controller_glyph_assets[key].tag)) continue;
            bitmap = bitmap_2d_new(64, 64, 0, 11);
            if (!bitmap) break;
            if (!rasterizer_bitmap_new(bitmap)) {bitmap_delete(bitmap); break;}
            hud_hires_register_placeholder(asset, bitmap->hardware_format);
            controller_glyph_cache[key].asset = asset;
            controller_glyph_cache[key].bitmap = bitmap;
            break;
        }
    }
    return controller_glyph_cache[key].bitmap;
}

struct bitmap_data *controller_glyph_bitmap(short style, short slot, real_rectangle2d *uv)
{
    short key = controller_glyph_asset_index(style, slot);
    struct controller_glyph_asset const *entry;
    if (key == NONE) return NULL;
    entry = &controller_glyph_assets[key];
    uv->x0 = entry->bounds[0] / 512.0f;
    uv->y0 = entry->bounds[1] / 512.0f;
    uv->x1 = entry->bounds[2] / 512.0f;
    uv->y1 = entry->bounds[3] / 512.0f;
    return controller_glyph_asset_bitmap(key);
}

boolean controller_glyph_draw_with_release(short style, short index,
    struct icon_hud_element_definition const *icon, rectangle2d *cursor, pixel32 color,
    void (*unbind)(unsigned long const *))
{
    struct rasterizer_dynamic_screen_geometry_parameters parameters;
    struct dynamic_screen_vertex vertices[4];
    struct controller_glyph_asset const *entry;
    struct bitmap_data *bitmap;
    short slot, key, i;
    boolean start_back;
    real scale, cell_width, cell_height, width, height, fit, x, y, center;
    slot = hud_button_start_back_slot(index);
    start_back = slot != NONE;
    if (!start_back)
        slot = index < 6 ? index : hud_button_control_slot(index,
            icon->frame_rate > 0 ? game_time_get() / icon->frame_rate : 0);
    key = controller_glyph_asset_index(style, slot);
    if (key == NONE) return FALSE;
    entry = &controller_glyph_assets[key];
    bitmap = controller_glyph_asset_bitmap(key);
    if (!bitmap) return FALSE;
    /* Cached artwork can acquire an external binding on a later draw. */
    if (unbind) controller_glyph_cache[key].unbind = unbind;
    scale = local_player_count() > 1 ? 0.75f : 1.0f;
    cell_width = (start_back || slot < 6 ? 21.0f : slot < 8 ? 44.0f : 32.0f) * scale;
    cell_height = (start_back || slot < 6 ? 26.0f : slot < 8 ? 33.0f : 34.0f) * scale;
    width = entry->bounds[2] - entry->bounds[0];
    height = entry->bounds[3] - entry->bounds[1];
    fit = MIN(cell_width / width, cell_height / height) * HUD_BUTTON_GAMEPLAY_SCALE;
    center = draw_unicode_string_capital_middle(cursor, L"");
    /* The highlight makes the shared Slim and 360 faces look high beside the text. */
    if (slot < 4 && key == GLYPH_XBOX_360_FACES + slot)
        center += (480.0f / 1080.0f) * scale;
    x = cursor->x0 + 4.0f * scale + (cell_width - width * fit) * 0.5f;
    y = center - height * fit * 0.5f;
    x -= entry->bounds[0] * fit;
    y -= entry->bounds[1] * fit;
    memset(&parameters, 0, sizeof(parameters));
    parameters.map[0] = bitmap;
    parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
    parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
    parameters.framebuffer_blend_function = 0; /* supplied straight-alpha artwork */
    color = ((icon->flags & 2 ? icon->color : color) & 0xff000000UL) | 0xffffffUL;
    for (i = 0; i < 4; i++)
    {
        boolean right = ((i + 1) & 2) != 0, bottom = i > 1;
        vertices[i].position.x = x + (right ? 512.0f * fit : 0.0f);
        vertices[i].position.y = y + (bottom ? 512.0f * fit : 0.0f);
        vertices[i].texture_coordinates.x = right ? 1.0f : 0.0f;
        vertices[i].texture_coordinates.y = bottom ? 1.0f : 0.0f;
        vertices[i].color = color;
    }
    rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
    cursor->x0 += (short)((start_back || slot < 4 ? 22.0f : slot < 6 ? 20.0f : slot < 8 ? 45.0f : 33.0f) * scale);
    return TRUE;
}

boolean controller_glyph_draw(short style, short index,
    struct icon_hud_element_definition const *icon, rectangle2d *cursor, pixel32 color)
{
    return controller_glyph_draw_with_release(style, index, icon, cursor, color, NULL);
}
