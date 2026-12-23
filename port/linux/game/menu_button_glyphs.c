/*
MENU_BUTTON_GLYPHS.C

PC menu prompts and selection tabs use the player's controller artwork
or the fixed menu keys, independently of gameplay bindings.
*/
#include "cseries.h"
#include "menu_button_glyphs.h"
#include "menu_map_vote.h"
#include "menu_map_selection.h"
#include "input/input.h"
#include "controller_glyphs.h"
#include "controller_buttons.h"
#include "keyboard_prompts.h"
#include "keyboard_glyphs.h"
#include "hud_button_layout.h"
#include "bitmaps/bitmaps.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "rasterizer/rasterizer.h"
#include <string.h>
#include <wchar.h>

unsigned long config_changes(void);
int config_boolean(char const *name);
char const *config_string(char const *name);
struct bitmap_data *hud_hires_button_bitmap(short style, short slot);

boolean menu_controller_navigation(short port)
{
    static unsigned long read_at;
    static enum { unread, off, automatic, always } mode;
    unsigned long changes = config_changes();

    if (port < 0 || port >= 4) return FALSE;
    /* (each prompt uses the same settings, but pads can come and go between draws) */
    if (mode == unread || read_at != changes)
    {
        if (!config_boolean("input.controller_navigation") || strcmp(config_string("display.menus"), "pc"))
            mode = off;
        else
            mode = config_boolean("input.auto_button_detection") ? automatic : always;
        read_at = changes;
    }
    return mode == always || (mode == automatic && keyboard_prompt_pad_connected(port));
}

static boolean menu_button_glyph_enabled(short button, short port)
{
    return button >= 0 && button < 4 && port >= 0 && port < 4 &&
        config_boolean("display.menu_button_glyphs") &&
        !strcmp(config_string("display.menus"), "pc");
}

static wchar_t const *menu_button_key(short button)
{
    static wchar_t const *keys[] = {L"Enter", L"Esc", L"Del", L"Tab", L"E", L"Q", L"Z", L"C"};
    return button >= 0 && button < NUMBEROF(keys) ? keys[button] : NULL;
}

/* OpenCE supplies a menu font and positions the imported GulchCE renderer.
 * Compact slots use smaller lettering with comfortable padding inside the outline. */
static real menu_button_key_layout(short button, rectangle2d const *box, pixel32 color, boolean compact)
{
    long font = tag_loaded('font', "ui\\small_ui"), old_font;
    short style, justification, initial, paragraph;
    unsigned long flags;
    real_argb_color old_color;
    rectangle2d measure = {0}, cursor = {0};
    real_rectangle2d ink, capitals;
    real width, height, middle;
    char label[16];
    unsigned int i;
    wchar_t const *key = menu_button_key(button);
    if (!key || font == NONE) return 0.0f;
    for (i = 0; key[i] && i < NUMBEROF(label) - 1; i++) label[i] = (char)key[i];
    label[i] = 0;
    old_font = draw_string_get_font();
    draw_string_get_color(&old_color);
    draw_string_get_format(&style, &justification, &flags);
    draw_string_get_indents(&initial, &paragraph);
    draw_string_set_draw_mode(font, NONE, 0, 0, &old_color);
    draw_string_set_indents(0, 0);
    measure.x1 = measure.y1 = 2048;
    rasterizer_unicode_string_ink_bounds(&measure, L"H", &capitals);
    rasterizer_unicode_string_ink_bounds(&measure, key, &ink);
    height = button >= 4 && box ? box->y1 - box->y0 : MAX(20.0f, capitals.y1 - capitals.y0 + 10.0f);
    width = MAX(height, (ink.x1 - ink.x0) * (compact ? KEYBOARD_GLYPH_COMPACT_TEXT_SCALE : 1.0f) +
        (compact ? KEYBOARD_GLYPH_COMPACT_PADDING : 12.0f));
    middle = (capitals.y0 + capitals.y1) * .5f;
    if (box)
    {
        cursor.x0 = button >= 4 ? (short)((box->x0 + box->x1 - width) * .5f - 4.0f + .5f) :
            (short)(box->x1 - width - 4.0f + .5f);
        cursor.x1 = 2048;
        cursor.y0 = (short)((box->y0 + box->y1) * .5f - middle + .5f);
        cursor.y1 = 2048;
        if (compact) keyboard_glyph_draw_compact(label, &cursor, color, box->y1 - box->y0);
        else keyboard_glyph_draw(label, &cursor, color, TRUE);
    }
    draw_string_set_draw_mode(old_font, style, justification, flags, &old_color);
    draw_string_set_indents(initial, paragraph);
    return width;
}

short menu_button_glyph_key_width(short button)
{
    return (short)(menu_button_key_layout(button, NULL, 0, FALSE) + .999f);
}

short menu_button_glyph_compact_key_width(short button)
{
    return (short)(menu_button_key_layout(button, NULL, 0, TRUE) + .999f);
}

static struct bitmap_data *menu_button_bitmap(short button, short port, boolean styled,
    real_rectangle2d *uv)
{
    struct bitmap_data *bitmap;
    real x, y, art_width, art_height;
    short style;

    /* (only the four face buttons use the menu artwork preference) */
    style = CONTROLLER_XBOX_MENU_GEMS;
    if (styled)
        style = button < 4 ? (short)controller_menu_button_style(port) : (short)controller_button_style_for_port(port);
    if (button == CONTROLLER_START_SLOT || button == CONTROLLER_BACK_SLOT)
        return controller_glyph_bitmap(style, button, uv);
    if (button >= 6 && style < CONTROLLER_XBOX_FLAT)
        style = CONTROLLER_XBOX_FLAT;
    /* (with glyphs off, skip the player's Black/White override too) */
    bitmap = NULL;
    if (style >= CONTROLLER_XBOX_FLAT || (styled && button >= 4))
        bitmap = controller_glyph_bitmap(style, button, uv);
    if (!bitmap && (button == 4 || button == 5) && (style < CONTROLLER_XBOX_FLAT || controller_xbox_preset(style) >= 0))
        style = CONTROLLER_XBOX_MENU_GEMS;
    if (!bitmap && style < CONTROLLER_XBOX_FLAT)
    {
        bitmap = hud_hires_button_bitmap(style, button);
        x = y = 0.0f; art_width = 21.0f; art_height = 26.0f;
        hud_button_face_bounds(style, button, &x, &y, &art_width, &art_height);
        /* Legacy helper describes the 168x208 sampled portion of its 256px sheet. */
        uv->x0 = -x / art_width * (168.0f / 256.0f);
        uv->y0 = -y / art_height * (208.0f / 256.0f);
        uv->x1 = (21.0f - x) / art_width * (168.0f / 256.0f);
        uv->y1 = (26.0f - y) / art_height * (208.0f / 256.0f);
    }
    return bitmap;
}

static boolean menu_button_draw(short button, short port, rectangle2d const *bounds,
    rectangle2d const *clip, pixel32 color, boolean styled, boolean shortcut)
{
    struct bitmap_data *bitmap;
    struct rasterizer_dynamic_screen_geometry_parameters parameters;
    struct dynamic_screen_vertex vertices[4];
    real_rectangle2d uv;
    rectangle2d key_box;
    short i;
    boolean compact;
    real width, height, fit, x, y, art_width, art_height;
    width = bounds->x1 - bounds->x0; height = bounds->y1 - bounds->y0;
    if (width <= 0.0f || height <= 0.0f) return FALSE;
    /* A partially clipped slot keeps the native renderer's clipping contract. */
    if (clip && (bounds->x0 < clip->x0 || bounds->y0 < clip->y0 ||
        bounds->x1 > clip->x1 || bounds->y1 > clip->y1)) return FALSE;
    if (styled && !shortcut && keyboard_prompt_enabled(port))
    {
        if (button >= 4)
            return menu_button_key_layout(button, bounds, color, TRUE) > 0.0f;
        /* Keep the label-facing edge fixed. The original controller picture is
         * tall and narrow; key names need a wider cap with a horizontal baseline. */
        compact = width <= 16.0f && height <= 20.0f;
        key_box = *bounds;
        key_box.x0 = key_box.x1 - (compact ? menu_button_glyph_compact_key_width(button) :
            menu_button_glyph_key_width(button));
        if (key_box.x0 < 0) return FALSE;
        return menu_button_key_layout(button, &key_box, color, compact) > 0.0f;
    }
    bitmap = menu_button_bitmap(button, port, styled, &uv);
    if (!bitmap) return FALSE;
    art_width = uv.x1 - uv.x0; art_height = uv.y1 - uv.y0;
    fit = MIN(width / art_width, height / art_height);
    x = bounds->x0 + (width - art_width * fit) * .5f;
    y = bounds->y0 + (height - art_height * fit) * .5f;
    memset(&parameters, 0, sizeof(parameters));
    parameters.map[0] = bitmap;
    parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
    parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
    for (i = 0; i < 4; i++)
    {
        boolean right = ((i + 1) & 2) != 0, bottom = i > 1;
        vertices[i].position.x = x + (right ? art_width * fit : 0.0f);
        vertices[i].position.y = y + (bottom ? art_height * fit : 0.0f);
        vertices[i].texture_coordinates.x = right ? uv.x1 : uv.x0;
        vertices[i].texture_coordinates.y = bottom ? uv.y1 : uv.y0;
        vertices[i].color = color;
    }
    rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
    return TRUE;
}

boolean menu_button_glyph_draw(short button, short port, rectangle2d const *bounds,
    rectangle2d const *clip, pixel32 color)
{
    return menu_button_glyph_enabled(button, port) &&
        menu_button_draw(button, port, bounds, clip, color, TRUE, FALSE);
}

/* inline actions have no widget bitmap to fall back on when the
optional glyphs are off */
boolean menu_button_glyph_legend(short button, short port, rectangle2d const *bounds)
{
    return button >= 0 && button < 4 &&
        menu_button_draw(button, port, bounds, NULL, 0xFFFFFFFFUL, menu_button_glyph_enabled(button, port), FALSE);
}

void menu_button_glyph_tab(boolean trigger, boolean right, short port, rectangle2d const *bounds)
{
    short slot = trigger ? (right ? 7 : 6) : (right ? 4 : 5);
    menu_button_draw(slot, port, bounds, NULL, 0xFFFFFFFFUL, config_boolean("display.menu_button_glyphs"), FALSE);
}

boolean menu_controller_shortcut(short button, short port, rectangle2d const *bounds, pixel32 color)
{
    return menu_button_draw(button, port, bounds, NULL, color, config_boolean("display.menu_button_glyphs"), TRUE);
}

void menu_controller_page_glyph(boolean trigger, boolean right, short port, short x, short y, pixel32 color)
{
    short half = trigger ? 10 : 12;
    short slot = trigger ? (right ? 7 : 6) : (right ? 4 : 5);
    rectangle2d bounds;

    bounds.x0 = x - half;
    bounds.x1 = x + half;
    bounds.y0 = y - 7;
    bounds.y1 = y + 7;
    menu_controller_shortcut(slot, port, &bounds, color);
}

boolean menu_button_glyph_inline(short icon, short port, rectangle2d *cursor)
{
    rectangle2d box = *cursor;
    real_argb_color color;
    short middle, slot = hud_button_start_back_slot(icon);
    boolean styled, keyboard;
    if (port < 0 || port >= 4 || (slot == NONE && (icon < 0 || icon >= 6)) ||
        strcmp(config_string("display.menus"), "pc")) return FALSE;
    styled = config_boolean("display.menu_button_glyphs");
    keyboard = styled && keyboard_prompt_enabled(port);
    if (icon >= 4 && keyboard) return FALSE;
    if (styled && (icon == 4 || icon == 5) &&
        controller_button_style_family(controller_button_style_for_port(port)) != CONTROLLER_XBOX) return FALSE;
    middle = draw_unicode_string_capital_middle(cursor, L"");
    box.x0 += 4;
    box.x1 = box.x0 + (keyboard ? menu_button_glyph_key_width(icon) : 26);
    box.y0 = middle - 13; box.y1 = middle + 13;
    draw_string_get_color(&color);
    if (!menu_button_draw(slot == NONE ? icon : slot, port, &box, NULL,
        ((pixel32)(color.alpha * 255.0f) << 24) | 0xffffffUL, styled, FALSE)) return FALSE;
    cursor->x0 = box.x1;
    return TRUE;
}

short menu_join_controller(short player)
{
    short port;

    if (menu_controller_navigation(player)) return player;
    for (port = 0; port < 4; port++)
        if (port != player && menu_controller_navigation(port)) return port;
    return NONE;
}

boolean menu_xbox_prompts(void)
{
    return menu_xbox_selection() && !strcmp(config_string("display.menus"), "pc");
}

/* fit the legend inside the button's hit area even with a wider keycap */
static boolean xbox_prompt(rectangle2d bounds, short button, short port, wchar_t const *caption,
    pixel32 color, boolean glow, real alpha, short alignment, boolean compact)
{
    wchar_t label[64];
    rectangle2d icon;
    pixel32 fade = (pixel32)(alpha * 255.0f) << 24;
    short height = bounds.y1 - bounds.y0;
    short middle = (bounds.y0 + bounds.y1) / 2;
    boolean keyboard = menu_button_glyph_keyboard_active(port);
    short half = MIN(height / 2, compact ? (keyboard ? 7 : 10) : (keyboard ? 10 : 13));
    short width = keyboard ? menu_button_glyph_compact_key_width(button) : MIN(compact ? 18 : 22, half * 2);
    short text, space;
    real scale;

    if (!caption || !*caption || wcslen(caption) + 2 > NUMBEROF(label) || width <= 0)
        return FALSE;
    label[0] = L'=';
    wcscpy(label + 1, caption);
    text = menu_panel_width(label, TRUE, 1.0f);
    space = bounds.x1 - bounds.x0 - width - 4;
    if (space <= 0 || text <= 0)
        return FALSE;
    /* The four actions share one line. Match the ten-unit menu captions. */
    scale = MIN(compact ? 10.0f / 13.0f : 1.0f, (real)space / text);
    space = MAX(0, space - (short)(text * scale + 0.5f));
    icon.x1 = bounds.x0 + width;
    if (alignment == MENU_PANEL_CENTER)
        icon.x1 += space / 2;
    else if (alignment == MENU_PANEL_RIGHT)
        icon.x1 += space;
    icon.x0 = icon.x1 - (keyboard ? 16 : width);
    icon.y0 = middle - half;
    icon.y1 = middle + half;
    /* A prompt can also show a trigger. The stock face-button filter stops at Y. */
    if (!menu_button_draw(button, port, &icon, NULL, fade | 0xFFFFFF, menu_button_glyph_enabled(0, port), FALSE))
        return FALSE;
    bounds.x0 = icon.x1 + 4;
    menu_panel_name(&bounds, label, MENU_PANEL_LEFT, scale, fade | color, TRUE, glow);
    return TRUE;
}

boolean menu_xbox_prompt(rectangle2d bounds, short button, short port, wchar_t const *caption,
    boolean focused, real alpha, short alignment)
{
    return xbox_prompt(bounds, button, port, caption, 0x2896FF, focused, alpha, alignment, FALSE);
}

boolean menu_xbox_action(rectangle2d bounds, short button, short port, wchar_t const *caption,
    boolean focused, real alpha, short alignment)
{
    return xbox_prompt(bounds, button, port, caption, focused ? 0xFFFFFF : 0x2896FF, FALSE, alpha, alignment, TRUE);
}

/* The alert accepts the menu's confirm button as well as Start. */
static boolean menu_continue_prompt(rectangle2d bounds)
{
    short port = menu_join_controller(0);
    short button = _gamepad_analog_button_a;
    real_argb_color color;
    rectangle2d icon;
    short width, text;
    pixel32 fade;

    if (port == NONE)
        port = 0;
    if (!menu_button_glyph_enabled(button, port))
        return FALSE;
    draw_string_get_color(&color);
    if (menu_xbox_prompts())
        return menu_xbox_prompt(bounds, button, port, L"CONTINUE", FALSE, color.alpha, MENU_PANEL_CENTER);

    width = keyboard_prompt_enabled(port) ? menu_button_glyph_key_width(button) : 18;
    text = menu_panel_width(L"CONTINUE", FALSE, 1.0f);
    if (!width || !text || width + 5 + text > bounds.x1 - bounds.x0)
        return FALSE;
    icon = bounds;
    icon.x0 += (bounds.x1 - bounds.x0 - width - 5 - text) / 2;
    icon.x1 = icon.x0 + width;
    fade = (pixel32)(color.alpha * 255.0f) << 24;
    if (!menu_button_draw(button, port, &icon, NULL, fade | 0xFFFFFF, TRUE, FALSE))
        return FALSE;
    bounds.x0 = icon.x1 + 5;
    bounds.x1 = bounds.x0 + text;
    menu_panel_text(&bounds, L"CONTINUE", FALSE, TRUE, 1.0f, fade | 0xD4D4D4);
    return TRUE;
}

boolean menu_error_prompt(rectangle2d bounds, boolean port_message)
{
    real_argb_color color;

    if (menu_continue_prompt(bounds))
        return TRUE;
    /* Keep Continue clickable with glyphs off or the button art missing. */
    if (!port_message || strcmp(config_string("display.menus"), "pc"))
        return FALSE;
    draw_string_get_color(&color);
    menu_panel_text(&bounds, L"CONTINUE", FALSE, TRUE, 1.0f, ((pixel32)(color.alpha * 255.0f) << 24) | 0xD4D4D4);
    return TRUE;
}

/* the carnage report is drawn over the game, without a menu button bar */
boolean menu_postgame_prompts(boolean host, short top, real alpha)
{
    short port = menu_join_controller(0);
    boolean navigation = port != NONE;
    boolean xbox_style = menu_xbox_prompts();
    boolean styled = menu_button_glyph_enabled(0, 0);
    boolean keyboard;
    real_rectangle2d uv;
    short button, right = 610;
    pixel32 fade = (pixel32)(alpha * 255.0f) << 24;

    if (!navigation && !styled && !xbox_style)
        return FALSE;
    if (!navigation)
        port = 0;
    keyboard = xbox_style ? menu_button_glyph_keyboard_active(port) : !navigation && keyboard_prompt_enabled(port);

    /* (check the second button before drawing the first: the map's
    fallback replaces the whole line) */
    button = xbox_style ? _gamepad_analog_button_b : _gamepad_analog_button_a;
    if (host && !keyboard && !menu_button_bitmap(button, port, styled, &uv))
        return FALSE;

    if (xbox_style)
    {
        rectangle2d box;

        box.y0 = top;
        box.y1 = top + 32;
        box.x1 = right;
        box.x0 = right - 178;
        if (host && !menu_xbox_prompt(box, _gamepad_analog_button_a, port, L"CONTINUE",
            FALSE, alpha, MENU_PANEL_RIGHT))
            return FALSE;
        if (host)
        {
            box.x1 = box.x0 - 12;
            box.x0 = box.x1 - 140;
        }
        return menu_xbox_prompt(box, _gamepad_analog_button_b, port, L"LEAVE", FALSE, alpha, MENU_PANEL_RIGHT);
    }

    /* (keep LEAVE in the same place for hosts and clients) */
    for (button = _gamepad_analog_button_b; button >= _gamepad_analog_button_a; button--)
    {
        wchar_t const *caption = button == _gamepad_analog_button_b ? L"LEAVE" : L"CONTINUE";
        short width = menu_panel_width(caption, FALSE, 1.0f);
        rectangle2d label, icon;

        if (!width)
            return FALSE;
        label.x1 = right;
        label.x0 = right - width;
        label.y0 = top + 5;
        label.y1 = top + 27;
        icon = label;
        icon.x1 = label.x0 - 5;
        icon.x0 = icon.x1 - (keyboard ? menu_button_glyph_key_width(button) : 18);
        if (!menu_button_draw(button, port, &icon, NULL, fade | 0xFFFFFF, styled, navigation))
            return FALSE;
        menu_panel_text(&label, caption, FALSE, TRUE, 1.0f, fade | 0xD4D4D4);
        if (!host)
            break;
        right = icon.x0 - 19;
    }
    return TRUE;
}

/* The stock mixed text/icon routine measures each run separately. For this
 * identified PC join label, center the complete localized line as one unit. */
boolean menu_button_glyph_join_draw(wchar_t const *text, short port, rectangle2d const *bounds)
{
    wchar_t prefix[64], suffix[64];
    wchar_t const *token;
    size_t length;
    rectangle2d measure = *bounds, box = *bounds;
    real_rectangle2d before, after;
    real width, icon_width, x, after_x;
    real_argb_color color;
    short style, justification, initial, paragraph, middle;
    unsigned long flags;
    boolean drawn = FALSE;
    boolean navigation = menu_controller_navigation(port);
    if (!navigation && !menu_button_glyph_enabled(0, port)) return FALSE;
    token = wcsstr(text, L"%a-button");
    if (!token || wcschr(token + 9, L'%')) return FALSE;
    length = token - text;
    if (length >= NUMBEROF(prefix) || wcslen(token + 9) >= NUMBEROF(suffix)) return FALSE;
    memcpy(prefix, text, length * sizeof(wchar_t)); prefix[length] = 0;
    wcscpy(suffix, token + 9);
    draw_string_get_format(&style, &justification, &flags);
    draw_string_get_indents(&initial, &paragraph);
    draw_string_set_format(NONE, 0, 0);
    draw_string_set_indents(0, 0);
    measure.x0 = 0; measure.x1 = 2048;
    rasterizer_unicode_string_ink_bounds(&measure, prefix, &before);
    rasterizer_unicode_string_ink_bounds(&measure, suffix, &after);
    icon_width = !navigation && keyboard_prompt_enabled(port) ? (real)menu_button_glyph_key_width(0) : 26.0f;
    width = before.x1 - before.x0 + after.x1 - after.x0 + icon_width + 12.0f;
    if (width <= bounds->x1 - bounds->x0)
    {
        x = (bounds->x0 + bounds->x1 - width) * .5f;
        box.x0 = (short)(x + before.x1 - before.x0 + 6.0f + .5f);
        box.x1 = box.x0 + (short)icon_width;
        middle = draw_unicode_string_capital_middle(&measure, L"");
        box.y0 = middle - 13; box.y1 = middle + 13;
        draw_string_get_color(&color);
        drawn = menu_button_draw(0, port, &box, NULL,
            ((pixel32)(color.alpha * 255.0f) << 24) | 0xffffffUL, menu_button_glyph_enabled(0, port), navigation);
        if (drawn)
        {
            after_x = x + before.x1 - before.x0 + icon_width + 12.0f;
            rasterizer_draw_unicode_string_offset(&measure, prefix, x - before.x0, 0.0f);
            rasterizer_draw_unicode_string_offset(&measure, suffix, after_x - after.x0, 0.0f);
        }
    }
    draw_string_set_format(style, justification, flags);
    draw_string_set_indents(initial, paragraph);
    return drawn;
}

boolean menu_button_glyph_keyboard_active(short port)
{
    return menu_button_glyph_enabled(0, port) && keyboard_prompt_enabled(port);
}
