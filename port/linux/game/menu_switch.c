/*
MENU_SWITCH.C

The main menu's switch between the Xbox's menus and the PC version's
(display.menus, the PC version's by default). ui.map gets the menus
display.menus chooses as its tags load (menu_tags.c), so switching loads
ui.map again, as coming back from a game does.

- The PC version's menus choose with Video Setup > User Interface > Main Menu
  (tools/port_settings.py). OK writes display.menus, and the menus switch
  once the main menu's own screen has the focus again: not while Settings
  is open, whose profile changes are kept only by its own OK.
- The Xbox's menus have no settings screen of the port's, and nothing is
  added to their tags: on their main menu's screen, Y (the keyboard's Tab)
  switches to the PC version's, as does a click or tap on the line drawn at
  its bottom left that says so. The line shows for five seconds each time
  that screen has the focus, then fades; it stays on a touchscreen.

Not while a network game is on (its lobby is at the main menu too), nor
in a game, whose Video Setup (the pause menu's SETTINGS) writes the choice
for the next main menu.
*/

#include "cseries.h"
#include "bink/bink_playback.h"
#include "input/input.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "rasterizer/rasterizer.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "menu_switch.h"

/* ---------- constants */

enum
{
	FONT_GROUP_TAG = 'font',
	UI_WIDGET_DEFINITION_TAG = 'DeLa',
	/* draw_string.c's left-justified text (its enum is its own) */
	_menu_switch_text_left = 0,
	/* how long the line shows once the main menu's screen has the focus,
	the last of it fading */
	MENU_SWITCH_LINE_MILLISECONDS = 5000,
	MENU_SWITCH_LINE_FADE_MILLISECONDS = 500,
};

/* the line, in the menus' 640 by 480: at the bottom left, level with the
build's number at the bottom right; a click or tap anywhere on it (and a
little around it, for a finger) takes it (y0, x0, y1, x1) */
static rectangle2d const menu_switch_line_bounds = { { 403, 64, 421, 320 } };
static rectangle2d const menu_switch_click_bounds = { { 395, 56, 431, 260 } };

#ifdef HALO_ANDROID
static char const menu_switch_line[] = "Y: PC MENUS";
#else
static char const menu_switch_line[] = "Y (TAB): PC MENUS";
#endif

/* ---------- prototypes */

/* port_config.c's, menu_tags.c's, network_game_globals.c's, cseries_windows.c's */
void platform_log(char const *format, ...);
int config_write(char const *name, char const *value);
unsigned long config_changes(void);
boolean menu_tags_pc_chosen(void);
int platform_menu_has_touchscreen(void);
char const *menu_tags_main_menu_name(void);
boolean network_game_is_active(void);
unsigned long system_milliseconds(void);

/* ---------- globals */

static struct
{
	/* whether ui.map is loaded, and with which menus */
	boolean ui_loaded;
	boolean choice_initialized;
	boolean pc_menus;
	/* the main menu's own screen: NONE until looked up after ui.map loads */
	long main_menu_tag;
	/* display.menus' choice as config_changes last was */
	unsigned long read_at;
	boolean pc_chosen;
	/* whether the main menu's screen had the focus last frame, and since when */
	boolean main_menu_focused;
	unsigned long main_menu_since;
} menu_switch;

/* ---------- private code */

/* whether display.menus chooses the PC version's menus now, read when the
settings change */
static boolean menu_switch_pc_chosen(
	void)
{
	if (menu_switch.read_at != config_changes())
	{
		menu_switch.read_at = config_changes();
		menu_switch.pc_chosen = menu_tags_pc_chosen();
	}

	return menu_switch.pc_chosen;
}

/* whether the screen is the main menu's own (the one main_screen_shell_load
opens), with nothing on top of it, a movie or a network game */
static boolean menu_switch_at_main_menu(
	long definition_tag_index)
{
	if (!menu_switch.ui_loaded || !main_menu_is_active() || bink_playback_active() ||
		network_game_is_active() || definition_tag_index == NONE)
	{
		return FALSE;
	}
	if (menu_switch.main_menu_tag == NONE)
		menu_switch.main_menu_tag = tag_loaded(UI_WIDGET_DEFINITION_TAG, menu_tags_main_menu_name());

	return definition_tag_index == menu_switch.main_menu_tag;
}

/* whether the Xbox's main menu is up, with its line */
static boolean menu_switch_line_shown(
	long definition_tag_index)
{
	return !menu_switch.pc_menus && !menu_switch_pc_chosen() && menu_switch_at_main_menu(definition_tag_index);
}

/* how much of the line is drawn, 0 to 1: all of it for its first seconds
on the Xbox's main menu, then less, then none */
static real menu_switch_line_alpha(
	long definition_tag_index)
{
	unsigned long elapsed;

	if (!menu_switch.main_menu_focused || !menu_switch_line_shown(definition_tag_index))
		return 0.0f;
	if (platform_menu_has_touchscreen())
		return 1.0f;
	elapsed = system_milliseconds() - menu_switch.main_menu_since;
	if (elapsed >= MENU_SWITCH_LINE_MILLISECONDS)
		return 0.0f;
	if (elapsed <= MENU_SWITCH_LINE_MILLISECONDS - MENU_SWITCH_LINE_FADE_MILLISECONDS)
		return 1.0f;

	return (real)(MENU_SWITCH_LINE_MILLISECONDS - elapsed) / MENU_SWITCH_LINE_FADE_MILLISECONDS;
}

/* chooses the PC version's menus, for menu_switch_update to load */
static void menu_switch_choose_pc(
	void)
{
	if (!config_write("display.menus", "pc"))
		platform_log("menus: could not write display.menus to config.toml");
}

/* ---------- public code */

boolean menu_switch_pc_for_map(
	boolean main_menu)
{
	/* A direct launch can start on a gameplay map. After that, only
	loading ui.map commits the choice made in Video Setup. */
	if (main_menu || !menu_switch.choice_initialized)
	{
		menu_switch.pc_menus = menu_tags_pc_chosen();
		menu_switch.choice_initialized = TRUE;
	}
	menu_switch.ui_loaded = main_menu;
	menu_switch.main_menu_tag = NONE;
	menu_switch.main_menu_focused = FALSE;
	if (main_menu)
	{
		menu_switch.read_at = config_changes();
		menu_switch.pc_chosen = menu_switch.pc_menus;
	}
	return menu_switch.pc_menus;
}

boolean menu_switch_update(
	long definition_tag_index)
{
	short gamepad_index;

	if (!menu_switch_at_main_menu(definition_tag_index))
	{
		menu_switch.main_menu_focused = FALSE;
		return FALSE;
	}
	if (!menu_switch.main_menu_focused)
	{
		menu_switch.main_menu_focused = TRUE;
		menu_switch.main_menu_since = system_milliseconds();
	}
	/* (Y pressed this frame, on any controller: the Xbox's main menu has no
	use for it) */
	if (menu_switch_line_shown(definition_tag_index))
	{
		for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
		{
			struct gamepad_state const *state = input_has_gamepad(gamepad_index) ?
				input_get_gamepad_state(gamepad_index) : NULL;

			if (state && state->buttons[_gamepad_analog_button_y] == 1)
			{
				menu_switch_choose_pc();
				break;
			}
		}
	}
	if (menu_switch_pc_chosen() == menu_switch.pc_menus)
		return FALSE;
	platform_log("menus: the main menu switches to the %s menus",
		menu_switch.pc_menus ? "Xbox's" : "PC version's");
	menu_switch.ui_loaded = FALSE;
	main_menu_unload();
	main_goto_main_menu();

	return TRUE;
}

void menu_switch_render(
	long definition_tag_index)
{
	real_argb_color color = { 1.0f, 0.55f, 0.7f, 0.95f };

	color.alpha = menu_switch_line_alpha(definition_tag_index);
	if (color.alpha <= 0.0f)
		return;
	draw_string_set_draw_mode(tag_loaded(FONT_GROUP_TAG, "ui\\small_ui"), NONE, _menu_switch_text_left, 0, &color);
	rasterizer_draw_string(&menu_switch_line_bounds, NULL, NULL, 0,
		platform_menu_has_touchscreen() ? "PC MENUS" : menu_switch_line);

	return;
}

boolean menu_switch_click(
	long definition_tag_index,
	short x,
	short y)
{
	if (menu_switch_line_alpha(definition_tag_index) <= 0.0f ||
		x < menu_switch_click_bounds.x0 || x >= menu_switch_click_bounds.x1 ||
		y < menu_switch_click_bounds.y0 || y >= menu_switch_click_bounds.y1)
	{
		return FALSE;
	}
	menu_switch_choose_pc();

	return TRUE;
}
