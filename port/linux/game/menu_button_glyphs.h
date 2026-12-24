#ifndef MENU_BUTTON_GLYPHS_H
#define MENU_BUTTON_GLYPHS_H
#include "math/integer_math.h"

boolean menu_controller_navigation(short port);
boolean menu_xbox_prompts(void);
boolean menu_xbox_prompt(rectangle2d bounds, short button, short port, wchar_t const *caption,
    boolean focused, real alpha, short alignment);
boolean menu_xbox_action(rectangle2d bounds, short button, short port, wchar_t const *caption,
    boolean focused, real alpha, short alignment);
boolean menu_controller_shortcut(short button, short port, rectangle2d const *bounds, pixel32 color);
boolean menu_controller_caption(rectangle2d bounds, short button, short port, wchar_t const *caption,
    boolean focused, real alpha);
struct widget_instance;
boolean pc_menu_controller_button(struct widget_instance *screen, short button, short port, boolean physical, boolean *deleted);
boolean pc_menu_controller_prompt(struct widget_instance *widget, rectangle2d bounds, boolean focused,
    real alpha, long strings, short index);
void menu_controller_page_glyph(boolean trigger, boolean right, short port, short x, short y, pixel32 color);

/* Recognized stock face-button legends only. Returning false preserves native art. */
boolean menu_button_glyph_draw(short button, short port, rectangle2d const *bounds,
    rectangle2d const *clip, pixel32 color);
void menu_button_glyph_tab(boolean trigger, boolean right, short port, rectangle2d const *bounds);
boolean menu_button_glyph_inline(short icon, short port, rectangle2d *cursor);
boolean menu_button_glyph_legend(short button, short port, rectangle2d const *bounds);

/* the player's pad, falling back to the first connected pad for empty slots and the footer */
short menu_join_controller(short player);

boolean menu_error_prompt(rectangle2d bounds, boolean port_message);
boolean menu_postgame_prompts(boolean host, short top, real alpha);
boolean menu_button_glyph_join_draw(wchar_t const *text, short port, rectangle2d const *bounds);

boolean menu_button_glyph_keyboard_active(short port);

short menu_button_glyph_key_width(short button);
short menu_button_glyph_compact_key_width(short button);

#endif
