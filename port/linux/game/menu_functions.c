/*
MENU_FUNCTIONS.C

The event handler functions the menus written in XML can run besides the
game's (menu_tags.c names them; ui_widget_event_handler_function_invoke
calls them from PC_MENU_FUNCTION_BASE on):

- "port quit game" (and the PC version's "main menu quit game") quits, as
  closing the window does;
- the PC version's "profile set edit begin" begins editing the first player
  profile, as its settings screens need, and fails with none: the main
  menu's then asks for a new one's name, as the menu's other items do, and
  its handlers open the screens that make the profile ("new campaign
  decision", after which Settings' is the one being edited);
- "gamespy screen init" hides the server browser's error and filter panels,
  and the title of the mode "mp type set mode" did not choose (Internet or
  LAN);
- its buttons' events: "mouse emit back event" and "mouse emit x event" push
  B and X (as the mouse does), "emit custom activation event" (an OK
  button) runs the screen's custom activation handler, "single prev cl item
  activated" (an item chosen) its list's, and its back handlers go back;
- "port setting load", on a spinner's created event, shows the value its
  setting has (or the nearest of its values): config.toml's, or for
  "profile.<field>" the controller's in the profile being edited;
- "port setting save", on its deleted event, writes the value shown back,
  if the player changed it;
- the settings screens' (tools/port_settings.py): "port settings save"
  (OK) writes those changed and applies the window's (the rest follow
  config.toml themselves), "port settings defaults" shows the defaults,
  "port settings keep" (before one of the screen's pages opens in its
  place) keeps the values changed for the screen made again on the way
  back, "port settings help" the help of the row chosen (and Video Setup's
  Resolution or Window Size, for the display mode shown; HDR's HDR
  Calibration only with an HDR display);
- HDR Calibration's: "port hdr calibration" has the renderer draw the
  pattern of the row chosen, at the peak and paper white its rows show,
  which the display takes while the screen is drawn;
- Controls Setup's: the keyboard and mouse's controls, two bindings each,
  shown a group at a time ("controls update menu"); "controls begin
  binding" takes the next key or button pressed for the binding left and
  right choose ("controls binding slot"); OK ("controls screen change set")
  writes them, "controls screen defaults" shows the defaults.

A spinner's values are its strings' (setting= and values= in its <widget>,
menu_tags.c's pc_menu_setting).

The PC version's campaign menus, on player 1's profile (the active one, else
the one last used, else the first) and the game's saved game in it:
- "campaign menu continue" goes on with the saved game;
- New Game's list of levels ("initialize sp level list solo", "solo map
  list update", "solo level set map") has those the profile has reached, and
  marks those it has finished on Normal, Heroic and Legendary, as the
  Xbox's list does; a level with the saved game in it goes on with it, at
  its difficulty;
- the difficulty menu: "difficulty item select" (a difficulty chosen) and
  "set difficulty" (its OK button: the difficulty shown) start the game;
- Load Game's list ("load game menu init", "load game list update", "load
  game menu activated") has each profile's saved game, and "load game menu
  delete request" and "delete finish" delete one.
The Xbox's functions of those names take the Xbox's widgets (a spinner of
levels, the difficulty list itself), so ours run instead (menu_tags.c).

Co-op (the Xbox's Cooperative Play, Multiplayer's CO-OP CAMPAIGN): "port coop
begin" makes two players, player 1 on its profile; "port coop player 2"
gives player 2 the profile chosen and the controller that chose it; then the
campaign's New Game and difficulty start the game for both.

The rest are the PC version's, which its menus (port/assets/menus/ce)
name and the Xbox's has not: they do nothing yet, and succeed, so that what
their handlers open opens.
*/

#include "cseries.h"
#include "memory/byte_swapping.h"
#include "lighting_menu.h"
#include "modern_shadows.h"
#include "cseries/errors.h"

#include "input/input.h"
#include "interface/event_manager.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "interface/ui_widget_event_handler_functions.h"
#include "math/integer_math.h"
#include "main/main.h"
#include "networking/network_game_manager.h"
#include "network_preview.h"
#include "network_lobby.h"
#include "saved games/player_profile.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox_hardware_bitmaps.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include "halo_menus.h"
#include "controller_remap.h"
#include "custom_edition_cache.h"
#include "custom_edition_menu.h"
#include "cache/cache_files.h"
#include "saved games/saved_game_files.h"
#include "mcc_ui.h"
#include "mcc_pause.h"
#include "custom_edition_maps.h"
#include "forge_sidecar.h"
#include "mcc_maps.h"
#include "mcc_server.h"
#include "mcc_progress.h"
#include "mcc_share.h"
#include "mcc_share_menu.h"
#include "mcc_cache.h"
#include "mcc_workshop.h"
#include "game_modes.h"
#include "network_voice.h"
#include "network_chat.h"
#include "menu_lobby.h"
#include "network_map_vote.h"
#include "menu_map_vote.h"
#include "menu_map_selection.h"
#include "menu_mods.h"
#include "menu_community_maps.h"
#include "map_share_community.h"
#include "text/draw_string.h"
/* (internet play's server browser: the platform layer's) */
#include "../src/p2p.h"
#include "../src/port_mods.h"
/* (the server browser's master servers, and Server Setup's publisher key) */
#include "../src/master_list.h"
#include "../src/player_link.h" /* port: port/linux/src/player_link.c */
#include "../src/server_master.h"
#include "../src/steam_screen.h" /* port: the Steam Workshop screen, port/linux/src/steam_screen.c */
#include "../src/workshop_authors.h"
#include "text_filter.h"

#include <stdlib.h>
#include <string.h>
#include <xtl.h>

/* the platform layer's (port/linux/src) */
void platform_log(char const *format, ...);
void platform_request_quit(void);
char const *pc_menu_function_name(long function_index);
char const *pc_menu_game_data_input_name(long function_index);
void event_manager_post_button(short controller_index, short button_index);
long config_integer(char const *name);
int config_text(char const *name, char *text, unsigned int size);
int config_write(char const *name, char const *value);
int config_boolean(char const *name);
int config_default(char const *name, char *text, unsigned int size);
char const *config_string(char const *name);
void platform_display_apply(void);
int halo_hdr_calibration_available(void);
int platform_ten_bit_color_offered(void);
void halo_hdr_calibration_show(int pattern, int paper_white, int peak_brightness);
void platform_binding_capture_begin(void);
int platform_binding_capture_poll(int *input);
void platform_binding_capture_cancel(void);
void halo_input_name(int input, char *name, unsigned int size);
void halo_input_shown_name(char const *binding, char *shown, unsigned int size);
short pc_menu_string_index(long definition_index);
/* cseries_windows.c's */
unsigned long system_milliseconds(void);

/* the game's (port) */
boolean ui_widget_port_dispatch_event(struct widget_instance *widget, short event_type, short controller_index,
	boolean *deleted);
void ui_widget_port_go_back(struct widget_instance *widget);
boolean ui_widget_port_going_back(void);
short ui_widget_port_list_index(struct widget_instance *list_widget);
boolean ui_widget_port_saved_game(char const **map_name, short *level, short *difficulty);
char const *ui_widget_event_handler_function_name(long function_index);
short main_get_solo_level_from_name(char const *name);
char player_name_character_ascii(wchar_t character);
boolean player_name_clean(wchar_t *name, long count);
short players_port_local_player_count(void);

/* the Forge menus' events, and the stock ones they extend (forge_hooks.c) */
boolean forge_menu_event(struct widget_instance *widget, struct event_record *event, long function_index,
	boolean *widget_deleted, boolean *result);
boolean forge_menu_game_data(struct widget_instance *widget, long function);

boolean pc_menu_tag(long tag_index);
boolean pc_menu_event_function_invoke(struct widget_instance *widget, struct event_record *event,
	long function_index, boolean *widget_deleted);
void pc_menu_game_data_function_invoke(struct widget_instance *widget, long function);

boolean pc_menu_team_set(struct widget_instance *widget, struct event_record *event, char team);

/* ---------- constants */

#define MAXIMUM_STRINGS 64
/* the PC version's custom activation event (this engine never sends it) */
#define EVENT_CUSTOM_ACTIVATION 32
#define BUTTON_A 0
#define BUTTON_B 1
#define BUTTON_X 2
#define BUTTON_Y 3
#define BUTTON_START 12

enum
{
	_pc_menu_function_quit_game,
	_pc_menu_function_setting_load,
	_pc_menu_function_setting_save,
	NUMBER_OF_PC_MENU_FUNCTIONS
};

/* ---------- structures */

/* a widget, as ui_widget.c has it */
struct widget_instance
{
	long definition_tag_index;
	char const *name;
	short local_player_index;
	short horizontal_offset;
	short vertical_offset;
	short type;
	boolean visible;
	boolean render_regardless_of_controller_index;
	boolean disabled;
	boolean pause_game_time;
	boolean delete_recursion_lock;
	boolean widget_is_error_dialog;
	boolean close_if_local_player_controller_present;
	byte pad17;
	long creation_time;
	unsigned long milliseconds_to_auto_close;
	unsigned long auto_close_fade_time;
	real alpha_modifier;
	struct widget_instance *previous;
	struct widget_instance *next;
	struct widget_instance *parent;
	struct widget_instance *child;
	struct widget_instance *focused_child;
	union
	{
		struct
		{
			wchar_t *text;
			short string_list_index;
		} text_box;
		struct
		{
			short selected_index;
			short last_list_tab_direction;
			void *list_items;
			word number_of_items;
			struct widget_instance *extended_description;
			wchar_t *item_text;
		} list;
	} parameters;
	struct
	{
		short current_frame_index;
		short first_frame_index;
		short last_frame_index;
		short number_of_sprite_frames;
	} animation;
};

typedef char verify_widget_instance_size[
	sizeof(struct widget_instance) == 0x58 ? 1 : -1];
typedef char verify_widget_instance_child_offset[
	offsetof(struct widget_instance, child) == 0x34 ? 1 : -1];
typedef char verify_widget_instance_parent_offset[
	offsetof(struct widget_instance, parent) == 0x30 ? 1 : -1];
typedef char verify_widget_instance_selected_index_offset[
	offsetof(struct widget_instance, parameters.list.selected_index) == 0x3C ? 1 : -1];
typedef char verify_widget_instance_number_of_items_offset[
	offsetof(struct widget_instance, parameters.list.number_of_items) == 0x44 ? 1 : -1];
typedef char verify_widget_instance_animation_offset[
	offsetof(struct widget_instance, animation) == 0x50 ? 1 : -1];

/* menu_tags.c's */
struct pc_menu_setting
{
	long definition_index;
	char const *setting;
	long value_count;
	char const *values[MAXIMUM_STRINGS];
	short loaded_index;
	short kept_index;
	short previous_index;
};

struct pc_menu_setting *pc_menu_setting_get(long definition_index);
struct pc_menu_setting *pc_menu_setting_kept(char const *name);

/* ---------- private code */

static boolean campaign_profile(short controller, struct player_profile *profile);

static boolean text_is_number(char const *text, double *number)
{
	char *end;

	*number = strtod(text, &end);
	return *text && !*end;
}

/* Both reticle spinners offer 50% to 200% in steps of ten. Keep a size from
config.toml selectable even when it falls between or outside those presets. */
boolean pc_menu_custom_reticle_size(char *value, char *label, unsigned int capacity)
{
	double multiple;
	long tenths;

	if (!config_text("display.reticle_scale", value, capacity) ||
		!text_is_number(value, &multiple) || !(multiple >= 0.25 && multiple <= 4.0))
		return FALSE;
	tenths = (long)(multiple * 10.0 + 0.5);
	if (tenths >= 5 && tenths <= 20 && multiple == tenths / 10.0)
		return FALSE;
	snprintf(label, capacity, "%.15g%%", multiple * 100.0);
	return TRUE;
}

/* Both Draw Distance spinners offer 1024, 2048 and 4096. Keep a distance from
config.toml that is none of them selectable as a choice of its own, shown by its
number (shown as one of them, Defaults then OK could leave it in place). */
boolean pc_menu_custom_draw_distance(char *value, unsigned int capacity)
{
	double distance;

	if (!config_text("display.draw_distance", value, capacity) || !text_is_number(value, &distance))
		return FALSE;
	return distance != 1024.0 && distance != 2048.0 && distance != 4096.0;
}

/* whether the widget is one of a spinner's items, which the game makes of
its strings from its own definition, handlers and all (ui_widget.c,
ui_widget_load_children_recursive) */
static boolean spinner_item(struct widget_instance const *widget)
{
	return widget->parent && widget->parent->definition_tag_index == widget->definition_tag_index;
}

/* the value shown for the setting's: the same one, else the nearest number;
a word with "-" before it (network.browser_sort's order reversed: "-players")
the word's */
static short setting_value_index(struct pc_menu_setting const *setting, char const *current)
{
	double current_number, value_number, distance = 0.0;
	short index, nearest = 0;

	for (index = 0; index < setting->value_count; index++)
	{
		if (!_stricmp(setting->values[index], current))
			return index;
	}
	if (current[0] == '-' && !text_is_number(current, &current_number))
	{
		for (index = 0; index < setting->value_count; index++)
		{
			if (!_stricmp(setting->values[index], current + 1))
				return index;
		}
	}
	if (!text_is_number(current, &current_number))
		return 0;
	for (index = 0; index < setting->value_count; index++)
	{
		if (text_is_number(setting->values[index], &value_number))
		{
			double gap = value_number > current_number ? value_number - current_number : current_number - value_number;

			if (index == 0 || gap < distance)
			{
				distance = gap;
				nearest = index;
			}
		}
	}
	return nearest;
}

/* the profile's settings ("profile.<field>"): those of the controller in
the profile being edited */
static struct
{
	char const *name;
	short field;
	/* its default (player_profile.c's new profile's) */
	byte default_value;
} const profile_settings[] =
{
	{ "profile.look_sensitivity", 0, 3 },
	{ "profile.invert_look", 1, FALSE },
	{ "profile.flight_inversion", 2, FALSE },
	{ "profile.autocenter", 3, FALSE },
	{ "profile.button_preset", 4, 0 },
	{ "profile.joystick_preset", 5, 0 },
	{ "profile.vibration", 6, TRUE },
	{ "profile.ingame_help", 7, TRUE },
};

static byte *profile_setting_field(struct player_profile *profile, short field)
{
	struct player_profile_controller_settings *controls = &profile->controller_settings;

	switch (field)
	{
	case 0: return &controls->look_sensitivity;
	case 1: return (byte *)&controls->invert_look;
	case 2: return (byte *)&controls->flight_stick_aircraft_controls;
	case 3: return (byte *)&controls->autocenter;
	case 4: return &controls->button_preset;
	case 5: return &controls->joystick_preset;
	case 6: return (byte *)&controls->vibration_disabled;
	case 7: return (byte *)&controls->ingame_help_disabled;
	}
	return NULL;
}

static boolean profile_setting_boolean(short field)
{
	return field != 0 && field != 4 && field != 5;
}

/* a setting's value as text, or (default_value) its default: config.toml's,
or the profile's */
static boolean setting_text(char const *name, char *text, unsigned int size, boolean default_value)
{
	short index;
	int grouped = lighting_menu_text(name, text, size, default_value);
	if (grouped >= 0) return grouped;

	/* (DISCORD ACCOUNT's LINK: no change, until one is chosen; the master a
	server that refused this machine for its VPN is listed by, chosen
	already, player_link.c) */
	if (!strcmp(name, "link.action"))
	{
		int needed = default_value ? -1 : player_link_needed_master();

		if (needed >= 0)
			snprintf(text, size, "link_%d", needed + 1);
		else
			snprintf(text, size, "none");
		return TRUE;
	}
	if (strncmp(name, "profile.", 8))
	{
		if (!(default_value ? config_default(name, text, size) : config_text(name, text, size)))
			return FALSE;
		/* Load Hard as the unchanged selection so OK preserves a saved Soft
		   preference when the player edits another row. */
		if (!strcmp(name, "display.modern_shadows") && !strcmp(text, "soft") && !modern_shadows_soft_available())
			snprintf(text, size, "hard");
		if (!strcmp(name, "display.shadow_resolution") && !default_value && config_integer(name) > 4096)
			snprintf(text, size, "4096");
		/* (display.mode empty: display.fullscreen's, as the window has it:
		sdl_platform.c) */
		if (!strcmp(name, "display.mode") && !text[0])
			snprintf(text, size, "%s", default_value || config_boolean("display.fullscreen") ? "borderless" : "windowed");
		/* (display.window_size empty: 640x480 times display.window_scale, as
		older versions set it) */
		if (!strcmp(name, "display.window_size") && !text[0])
		{
			char scale_text[32] = "";
			long scale;

			if (default_value)
				config_default("display.window_scale", scale_text, sizeof(scale_text));
			else
				config_text("display.window_scale", scale_text, sizeof(scale_text));
			scale = atol(scale_text);
			if (scale < 1)
				scale = 1;
			snprintf(text, size, "%ldx%ld", 640 * scale, 480 * scale);
		}
		return TRUE;
	}
	for (index = 0; index < NUMBEROF(profile_settings); index++)
	{
		struct player_profile *profile = player_ui_get_edit_player_profile();
		short field = profile_settings[index].field;
		long value;

		if (strcmp(name, profile_settings[index].name))
			continue;
		if (default_value)
			value = profile_settings[index].default_value;
		else if (profile && profile_setting_field(profile, field))
			value = *profile_setting_field(profile, field);
		else
			return FALSE;
		/* (vibration and help are kept as their opposites) */
		if (!default_value && (field == 6 || field == 7))
			value = !value;
		if (profile_setting_boolean(field))
			snprintf(text, size, "%s", value ? "true" : "false");
		else
			snprintf(text, size, "%ld", value);
		return TRUE;
	}
	return FALSE;
}

static boolean setting_write(char const *name, char const *value)
{
	short index;
	int grouped = lighting_menu_write(name, value);
	if (grouped >= 0) return grouped;

	/* (DISCORD ACCOUNT's LINK: done, not written: the master's page opened
	in the browser, or the account forgotten, player_link.c) */
	if (!strcmp(name, "link.action"))
	{
		if (!strncmp(value, "link_", 5))
			player_link_begin(atoi(value + 5) - 1);
		else if (!strcmp(value, "unlink"))
			player_link_unlink();
		return TRUE;
	}
	if (strncmp(name, "profile.", 8))
		return config_write(name, value);
	for (index = 0; index < NUMBEROF(profile_settings); index++)
	{
		struct player_profile *profile = player_ui_get_edit_player_profile();
		short field = profile_settings[index].field;
		byte *place;
		long number;

		if (strcmp(name, profile_settings[index].name))
			continue;
		if (!profile || !(place = profile_setting_field(profile, field)))
			return FALSE;
		number = profile_setting_boolean(field) ? !strcmp(value, "true") : atol(value);
		if (field == 6 || field == 7)
			number = !number;
		*place = (byte)number;
		return TRUE;
	}
	return FALSE;
}

static boolean setting_load(struct widget_instance *widget)
{
	struct pc_menu_setting *setting = pc_menu_setting_get(widget->definition_tag_index);
	struct pc_menu_setting const *kept;
	char current[300];
	short kept_loaded_index;

	if (spinner_item(widget))
		return TRUE;
	if (!setting || !setting_text(setting->setting, current, sizeof(current), FALSE))
		return FALSE;
	kept_loaded_index = setting->loaded_index;
	setting->loaded_index = setting_value_index(setting, current);
	if (setting->loaded_index < (short)widget->parameters.list.number_of_items)
		widget->parameters.list.selected_index = setting->loaded_index;
	/* (DISCORD ACCOUNT's LINK: an action, loaded as no change, so OK does
	the master chosen already, setting_text's) */
	if (!strcmp(setting->setting, "link.action"))
		setting->loaded_index = setting_value_index(setting, "none");
	/* (the value "port settings keep" kept: shown once, when the screen is
	gone back to, not opened afresh after the menus closed on its page, and
	not if the page saved the setting, as HDR Calibration saves HDR's) */
	if (setting->kept_index != NONE && setting->kept_index < (short)widget->parameters.list.number_of_items &&
		setting->loaded_index == kept_loaded_index && ui_widget_port_going_back())
		widget->parameters.list.selected_index = setting->kept_index;
	setting->kept_index = NONE;
	/* (a page with a setting of the screen it opened from, as HDR Calibration has HDR's: the value that screen
	kept is shown, for the page's OK to save) */
	if (!ui_widget_port_going_back() && (kept = pc_menu_setting_kept(setting->setting)) != NULL)
	{
		short index = setting_value_index(setting, kept->values[kept->kept_index]);

		if (index < (short)widget->parameters.list.number_of_items)
			widget->parameters.list.selected_index = index;
	}
	setting->previous_index = widget->parameters.list.selected_index;
	return TRUE;
}

static boolean setting_save(struct widget_instance *widget)
{
	struct pc_menu_setting *setting = pc_menu_setting_get(widget->definition_tag_index);
	int written;

	if (spinner_item(widget))
		return TRUE;
	if (!setting || setting->loaded_index == NONE || widget->parameters.list.selected_index < 0 ||
		widget->parameters.list.selected_index >= setting->value_count)
		return FALSE;
	if (widget->parameters.list.selected_index == setting->loaded_index)
		return TRUE;
	written = lighting_menu_write(setting->setting, setting->values[widget->parameters.list.selected_index]);
	if (written < 0) written = config_write(setting->setting, setting->values[widget->parameters.list.selected_index]);
	if (!written)
	{
		platform_log("menus: could not write %s to config.toml", setting->setting);
		return FALSE;
	}
	platform_log("menus: %s = %s (from the next start)", setting->setting, setting->values[widget->parameters.list.selected_index]);
	setting->loaded_index = widget->parameters.list.selected_index;
	return TRUE;
}

static short controller_of(struct widget_instance const *widget)
{
	return widget->local_player_index >= 0 && widget->local_player_index < 4 ? widget->local_player_index : 0;
}

/* the controller the event came from, else the widget's */
static short event_controller(struct widget_instance const *widget, struct event_record const *event)
{
	return event && event->controller_index >= 0 && event->controller_index < 4 ?
		event->controller_index : controller_of(widget);
}

/* runs the custom activation handler of the widget's list, or the nearest
of its parents' that has one (widget_deleted: the widget went with its
screen) */
static boolean item_activated(struct widget_instance *widget, short controller, boolean *widget_deleted)
{
	struct widget_instance *parent;

	for (parent = widget->parent; parent; parent = parent->parent)
	{
		boolean deleted;

		if (ui_widget_port_dispatch_event(parent, EVENT_CUSTOM_ACTIVATION, controller, &deleted))
		{
			if (deleted)
				*widget_deleted = TRUE;
			return TRUE;
		}
	}
	return FALSE;
}

/* The error and filter panels start hidden. */
static void server_browser_initialize(struct widget_instance *screen)
{
	struct widget_instance *child;

	/* (a widget's name is its definition's: the last part of ours) */
	for (child = screen->child; child; child = child->next)
	{
		if (!strcmp(child->name, "gamespy_error_fullscreen") || !strcmp(child->name, "filters_screen"))
		{
			child->visible = FALSE;
			if (screen->focused_child == child)
				screen->focused_child = NULL;
		}
	}
	for (child = screen->child; child && !screen->focused_child; child = child->next)
	{
		if (child->visible && child->type == 3)
			screen->focused_child = child;
	}
}

/* begins editing player 1's profile (as the campaign has it); FALSE if
there is none */
boolean pc_menu_profile_edit_begin(void)
{
	struct player_profile profile;

	if (!campaign_profile(0, &profile))
		return FALSE;
	player_ui_begin_editing_profile(player_ui_get_active_player_profile_index(0));
	return TRUE;
}

/* the game's own function of the name (as its tags name it), run for the
widget: for ours of a name of the game's, which do more than it */
static boolean game_function(char const *name, struct widget_instance *widget, struct event_record *event,
	boolean *widget_deleted)
{
	char const *function;
	long index;

	for (index = 0; (function = ui_widget_event_handler_function_name(index)) != NULL; index++)
	{
		if (!strcmp(function, name))
			return ui_widget_event_handler_function_invoke(widget, event, (word)index, widget_deleted);
	}
	return FALSE;
}

/* "profile set edit begin": Settings, the main menu's and a game's pause
menu's. With no profile, the main menu's asks for a new one's name, as the
menu's other items do ("new game if no plyr profiles"), and fails: the
screens its handler then opens make the profile and edit it
(new_profile_decision). Without the name asked, they made none, and showed
"new campaign decision" as failed. The pause menu's has no such screens,
and only fails. */
static boolean profile_edit_begin(struct widget_instance *widget, struct event_record *event,
	boolean *widget_deleted)
{
	if (pc_menu_profile_edit_begin())
		return TRUE;
	/* (a press: the profile is made on its controller) */
	if (main_menu_is_active() && event && event->controller_index >= 0 && event->controller_index < 4)
		game_function("new campaign chosen", widget, event, widget_deleted);
	return FALSE;
}

/* "new campaign decision" (the screen after a new profile's name, each of
the main menu's items having its own): the game's makes the profile, if the
name was entered. Settings' then begins editing it: the PC version's screens
open Settings with nothing more run, and its screen closes at once with no
profile being edited ("close if not editing profile"). */
static boolean new_profile_decision(struct widget_instance *widget, struct event_record *event,
	boolean *widget_deleted)
{
	if (!game_function("new campaign decision", widget, event, widget_deleted))
		return FALSE;
	return strcmp(widget->name, "settings_creating_profile") || pc_menu_profile_edit_begin();
}

/* ---------- the campaign */

/* the rows of its lists (main_menu/new_select/list_item_0 to 10) */
#define MAXIMUM_ROWS 11
/* its strings' and sp_levels' entries past the levels': a level not
reached, and (map_data) a saved game on the level */
#define LEVEL_UNAVAILABLE 10
#define LEVEL_IN_PROGRESS 11
#define ROW_TEXT_LENGTH 64
#define MAXIMUM_PROFILES 32
#define SOUND_ERROR 4
#define SOUND_CURSOR 1
#define SOUND_FORWARD 2
#define SOUND_BACK 3

/* (an index whose profile reads: saved_game_files.c's) */
#define PROFILE_VALID_BIT 0x80000000UL

struct campaign_level
{
	boolean available;
	/* finished on Normal, Heroic, Legendary (difficulty_options_small's
	frames 1 to 3) */
	boolean finished[3];
};

struct campaign_saved_game
{
	long profile_index;
	wchar_t profile_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH + 1];
	short level;
	short difficulty;
};

static struct
{
	struct campaign_level levels[NUMBER_OF_SINGLE_PLAYER_LEVELS];
	/* player 1's saved game's level, else NONE */
	short saved_level;
	/* the level and saved game the lists' descriptions last showed */
	short shown_level;
	short shown_saved_game;
	/* Load Game's */
	struct campaign_saved_game saved_games[MAXIMUM_ROWS];
	short saved_game_count;
	short saved_game_to_delete;
} campaign;

/* MCC checkpoint identities are independent of the stock campaign's level
 * numbers. Only MCC rows use this additional storage. */
static char mcc_saved_game_names[MAXIMUM_ROWS][256];

/* the descendant of the widget with the name (a widget's name is its
definition's: the last part of ours), the nth of them */
static struct widget_instance *descendant(struct widget_instance *widget, char const *name, long *nth)
{
	struct widget_instance *child;

	for (child = widget->child; child; child = child->next)
	{
		struct widget_instance *found;

		if (!strcmp(child->name, name) && (*nth)-- == 0)
			return child;
		found = descendant(child, name, nth);
		if (found)
			return found;
	}
	return NULL;
}

static struct widget_instance *named(struct widget_instance *widget, char const *name, long nth)
{
	return widget ? descendant(widget, name, &nth) : NULL;
}

/* the text box's own text (as the server list sets its items'), in a
buffer of length characters (made the first time: a text box is always
given the same length) */
static void text_set_length(struct widget_instance *text_box, wchar_t const *text, short length)
{
	if (!text_box)
		return;
	if (!text_box->parameters.text_box.text)
	{
		text_box->parameters.text_box.text = ui_widget_realloc(NULL, length * sizeof(wchar_t),
			__FILE__, __LINE__);
	}
	if (text_box->parameters.text_box.text)
	{
		ustrncpy(text_box->parameters.text_box.text, text, length - 1);
		text_box->parameters.text_box.text[length - 1] = 0;
	}
}

static void text_set(struct widget_instance *text_box, wchar_t const *text)
{
	text_set_length(text_box, text, ROW_TEXT_LENGTH);
}

/* ---------- GAMEMODE selection screen (Standard, Forge) */

static void profile_name_show(struct widget_instance *description);
static int s_selected_gamemode = 0; /* 0 = Standard, 1 = Forge */
static short s_focused_gamemode = 0;

static void gamemode_menu_init(struct widget_instance *list)
{
	if (!list)
		return;

	if (list->name && !strcmp(list->name, "forge_menu_select_list"))
	{
		list->focused_child = named(list, "forge_item_single_player", 0);
		return;
	}

	s_focused_gamemode = (short)(s_selected_gamemode == 1 ? 1 : 0);
	list->focused_child = (s_selected_gamemode == 1 && named(list, "gm_forge_item", 0)) ?
		named(list, "gm_forge_item", 0) :
		named(list, "gm_standard_item", 0);
}

static void gamemode_menu_update(struct widget_instance *list)
{
	struct widget_instance *desc = list ? list->parameters.list.extended_description : NULL;

	if (!list)
		return;

	if (list->name && !strcmp(list->name, "forge_menu_select_list"))
	{
		if (desc)
		{
			struct widget_instance *pic = named(desc, "gamemode_options_pic", 0);
			struct widget_instance *txt = named(desc, "gamemode_options_txt", 0);
			char const *fc = (list->focused_child && list->focused_child->name) ? list->focused_child->name : "";

			if (pic)
				pic->animation.current_frame_index = 1;
			if (txt)
			{
				text_set_length(
					txt,
					!strcmp(fc, "forge_item_edit_maps") ?
						L"SAVED FORGE MAPS\r\nBROWSE & LOAD SAVED\r\nFORGE & CUSTOM MAPS" :
						L"SINGLE PLAYER FORGE\r\nEDIT STOCK, CUSTOM OR\r\nFORGE MAPS SOLO",
					160);
			}
			profile_name_show(desc);
		}
		return;
	}

	if (list->focused_child && list->focused_child->name)
	{
		if (!strcmp(list->focused_child->name, "gm_standard_item"))
			s_focused_gamemode = 0;
		else if (!strcmp(list->focused_child->name, "gm_forge_item"))
			s_focused_gamemode = 1;
	}

	if (desc)
	{
		struct widget_instance *pic = named(desc, "gamemode_options_pic", 0);
		struct widget_instance *txt = named(desc, "gamemode_options_txt", 0);

		if (pic)
			pic->animation.current_frame_index = s_focused_gamemode;
		if (txt)
		{
			text_set_length(
				txt,
				s_focused_gamemode == 1 ?
					L"MAP & SANDBOX EDITOR\r\nEDIT STOCK, CUSTOM OR\r\nSAVED FORGE MAPS" :
					L"STANDARD MULTIPLAYER\r\nSLAYER, CTF, KING,\r\nODDBALL & RACE",
				160);
		}
		profile_name_show(desc);
	}
}

static void mp_type_screen_update(struct widget_instance *list)
{
	struct widget_instance *screen;
	struct widget_instance *h_mp;
	struct widget_instance *h_std;
	struct widget_instance *h_frg;
	struct widget_instance *desc;

	if (!list || !list->parent)
		return;
	screen = list->parent;
	h_mp = named(screen, "header_multiplayer", 0);
	h_std = named(screen, "header_standard", 0);
	h_frg = named(screen, "header_forge", 0);
	if (h_mp)
		h_mp->visible = FALSE;
	if (h_std)
		h_std->visible = (s_selected_gamemode == 0);
	if (h_frg)
		h_frg->visible = (s_selected_gamemode == 1);

	desc = list->parameters.list.extended_description;
	if (desc)
		profile_name_show(desc);
}

/* one of our string lists' strings, on one line (its line breaks spaces),
of up to size characters */
static void words_get(char const *list, short index, wchar_t *text, short size)
{
	long tag_index = tag_loaded('ustr', list);
	wchar_t const *string = tag_index != NONE ? unicode_string_list_get_string(tag_index, index) : NULL;
	long length = 0;

	for (; string && *string && length < size - 1; string++)
	{
		wchar_t character = *string == '\r' || *string == '\n' ? ' ' : *string;

		if (character != ' ' || (length && text[length - 1] != ' '))
			text[length++] = character;
	}
	while (length && text[length - 1] == ' ')
		length--;
	text[length] = 0;
}

static void string_get(char const *list, short index, wchar_t *text)
{
	words_get(list, index, text, ROW_TEXT_LENGTH);
}

/* the list's row that has the focus, else NONE (its buttons) */
static short focused_row(struct widget_instance *list)
{
	struct widget_instance *child;
	short index = 0;

	for (child = list->child; child && index < MAXIMUM_ROWS; child = child->next, index++)
	{
		if (child == list->focused_child)
			return strncmp(child->name, "list_item_", 10) ? NONE : index;
	}
	return NONE;
}

static void focus_row(struct widget_instance *list, short row)
{
	struct widget_instance *child = list->child;
	short index;

	for (index = 0; child && child->next && index < row; index++)
		child = child->next;
	if (row == NONE)
	{
		/* (its buttons: the last child) */
		while (child && child->next)
			child = child->next;
	}
	if (child)
	{
		list->focused_child = child;
		list->parameters.list.selected_index = row == NONE ? 0 : row;
	}
}

/* shows the first count rows, with their texts, the arrows on the one that
has the focus, and no scroll buttons (the rows are enough) */
static void rows_update(struct widget_instance *list, short count, void (*row_text)(short row, wchar_t *text))
{
	struct widget_instance *row;
	short index = 0;

	for (row = list->child; row && index < MAXIMUM_ROWS; row = row->next, index++)
	{
		wchar_t text[ROW_TEXT_LENGTH];
		struct widget_instance *arrows = named(row, "list_item_arrows", 0);

		if (strncmp(row->name, "list_item_", 10))
			break;
		row->visible = index < count;
		if (index < count)
		{
			row_text(index, text);
			text_set(named(row, "list_item_text", 0), text);
		}
		if (arrows)
			arrows->visible = row == list->focused_child;
		if (named(row, "scroll_up_button", 0))
			named(row, "scroll_up_button", 0)->visible = FALSE;
		if (named(row, "scroll_down_button", 0))
			named(row, "scroll_down_button", 0)->visible = FALSE;
	}
}

/* player 1's profile, read again (the active one, else the one last used,
else the first), on the controller (in co-op, on the one that chose co-op:
coop_begin); FALSE if there is none */
static boolean campaign_profile(short controller, struct player_profile *profile)
{
	long profile_index = player_ui_get_active_player_profile_index(0);

	if (profile_index == NONE || !player_profile_get(profile_index, profile))
	{
		profile_index = player_ui_get_player1_last_used_profile_index();
		if (profile_index == NONE || !player_profile_get(profile_index, profile))
		{
			word count = 1;

			profile_index = NONE;
			player_profiles_enumerate_available_to_local_player_index(NONE, &count, &profile_index, FALSE);
			if ((short)count <= 0 || profile_index == NONE || !player_profile_get(profile_index, profile))
				return FALSE;
		}
	}
	player_ui_set_active_player_profile(0, profile_index, profile);
	if (player_spawn_count < 2)
		player_ui_set_single_player_local_player_controller(0, controller);
	return TRUE;
}

/* the levels the profile has reached (as the Xbox's list has them: those
it has played, the one after the last it finished, the first) and finished,
and its saved game's; in co-op, those either player's has reached and
finished, and no saved game (a game of one player's does not go on with
two: game_state.c's game_state_header_valid) */
static void campaign_levels_read(struct player_profile const *profile)
{
	char const *map_name;
	struct player_profile player2;
	short highest_level, highest_difficulty, difficulty, level, player;

	for (level = 0; level < NUMBER_OF_SINGLE_PLAYER_LEVELS; level++)
		memset(&campaign.levels[level], 0, sizeof(campaign.levels[level]));
	if (player_spawn_count >= 2)
		player_ui_get_active_player_profile(1, &player2);
	for (player = 0; player < (player_spawn_count >= 2 ? 2 : 1); player++)
	{
		struct player_profile const *reader = player == 0 ? profile : &player2;

		player_profile_get_highest_completed_solo_level((struct player_profile *)reader, &highest_level,
			&highest_difficulty);
		for (level = 0; level < NUMBER_OF_SINGLE_PLAYER_LEVELS; level++)
		{
			byte flags = reader->single_player_map_flags[level];
			short marker;

			campaign.levels[level].available |= flags || level == highest_level + 1 || level == 0;
			for (marker = 0; marker < 3; marker++)
				campaign.levels[level].finished[marker] |= (flags >> (marker + 1)) & 1;
		}
	}
	if (player_spawn_count >= 2 || !ui_widget_port_saved_game(&map_name, &campaign.saved_level, &difficulty))
		campaign.saved_level = NONE;
}

/* plays the map, at the difficulty (a saved game in it goes on: main.c's
main_new_map, if its difficulty is this one) */
static void campaign_start(char const *map_name, short difficulty, short controller)
{
	if (player_spawn_count < 2)
		player_ui_set_single_player_local_player_controller(0, controller);
	main_set_map_name(map_name);
	main_set_difficulty(difficulty);
	game_connection_set(0);
	main_menu_switch_to_single_player();
	player_ui_remember_player1_profile(TRUE);
	ui_play_audio_feedback_sound(SOUND_FORWARD);
}

static boolean campaign_fail(void)
{
	ui_play_audio_feedback_sound(SOUND_ERROR);
	return FALSE;
}

/* the description's level: its name, picture and words, and the
difficulties it has been finished on (finished: New Game's, NULL for a level
not reached), or (saved_difficulty, not NONE: Load Game's) the saved game's
difficulty */
static void level_description(struct widget_instance *description, char const *prefix, short level, boolean in_progress,
	boolean const *finished, short saved_difficulty)
{
	char name[64];
	struct widget_instance *widget;
	short marker;

	snprintf(name, sizeof(name), "%s_right_name", prefix);
	if ((widget = named(description, name, 0)) != NULL)
		widget->parameters.text_box.string_list_index = level;
	snprintf(name, sizeof(name), "%s_right_pic", prefix);
	if ((widget = named(description, name, 0)) != NULL)
		widget->animation.current_frame_index = level;
	snprintf(name, sizeof(name), "%s_right_data", prefix);
	if ((widget = named(description, name, 0)) != NULL && saved_difficulty != NONE)
	{
		wchar_t text[ROW_TEXT_LENGTH];

		string_get("pc\\main_menu\\player_profiles_select\\difficulty_names", saved_difficulty, text);
		text_set(widget, text);
	}
	else if (widget)
		widget->parameters.text_box.string_list_index = in_progress ? LEVEL_IN_PROGRESS : level;
	for (marker = 0; marker < 3; marker++)
	{
		if ((widget = named(description, "difficulty_indicator", marker)) != NULL)
		{
			widget->visible = saved_difficulty != NONE ? marker == 0 : finished && finished[marker];
			widget->animation.current_frame_index = saved_difficulty != NONE ? saved_difficulty : marker + 1;
		}
	}
}

/* player 1's profile's name (the active one, else the one used last: the
main menu clears the active ones), on the descriptions'
current_profile_name */
static void profile_name_show(struct widget_instance *description)
{
	/* (the profile read from its file at most once a second) */
	static struct player_profile profile;
	static long read_index = NONE;
	static unsigned long read_time;
	static boolean read_good;
	long index = player_ui_get_active_player_profile_index(0);

	if (!description)
		return;
	if (index != NONE)
	{
		player_ui_get_active_player_profile(0, &profile);
		read_index = NONE;
	}
	else if ((index = player_ui_get_player1_last_used_profile_index()) == NONE)
		return;
	else
	{
		/* (one that cannot be read too: tried again a second later) */
		if (index != read_index || system_milliseconds() - read_time > 1000)
		{
			read_index = index;
			read_good = player_profile_get(index, &profile);
			read_time = system_milliseconds();
		}
		if (!read_good)
			return;
	}
	text_set(named(description, "current_profile_name", 0), profile.player_name);
}

/* (Campaign's menu) "campaign menu init": player 1's profile and saved
game, for its items */
static boolean campaign_menu_initialize(short controller)
{
	struct player_profile profile;

	if (campaign_profile(controller, &profile))
		campaign_levels_read(&profile);
	return TRUE;
}

/* "campaign menu continue": the saved game goes on */
static boolean mcc_saved_game_read(char name[256], short *difficulty)
{
	boolean corrupted = FALSE;

	name[0] = 0;
	if (player_ui_get_active_player_profile_index(0) == NONE ||
		!game_state_test_persistent_storage(name, difficulty, &corrupted) ||
		!mcc_level_name(name))
	{
		name[0] = 0;
		return FALSE;
	}
	*difficulty = (short)PIN(*difficulty, 0, NUMBER_OF_GAME_DIFFICULTY_LEVELS - 1);
	return TRUE;
}

static boolean campaign_continue(short controller)
{
	struct player_profile profile;
	char const *map_name;
	short level, difficulty;

	{
		char mcc_name[256];
		if (mcc_saved_game_read(mcc_name, &difficulty))
		{
			if (!campaign_profile(controller, &profile) || !mcc_cache_require(mcc_name, 0))
				return campaign_fail();
			campaign_start(mcc_name, difficulty, controller);
			return TRUE;
		}
	}
	if (!campaign_profile(controller, &profile) || !ui_widget_port_saved_game(&map_name, &level, &difficulty))
		return campaign_fail();
	campaign_start(map_name, difficulty, controller);
	return TRUE;
}

/* ---------- Load Level and Select Map */

/* the format tabs advance by pairs. Load Level uses the first of each pair */

enum
{
	MAP_KIND_SINGLEPLAYER,
	MAP_KIND_MULTIPLAYER,
	MAP_KIND_CUSTOM_SINGLEPLAYER,
	MAP_KIND_CUSTOM_MULTIPLAYER,
	MAP_KIND_MCC_SINGLEPLAYER,
	MAP_KIND_MCC_MULTIPLAYER,
	NUMBER_OF_MAP_KINDS
};

static void visible_set(struct widget_instance *widget, boolean visible);
short ui_widget_port_multiplayer_maps(char const *const **names, short *last_used);

static boolean map_kind_singleplayer(short kind)
{
	return kind == MAP_KIND_SINGLEPLAYER || kind == MAP_KIND_CUSTOM_SINGLEPLAYER || kind == MAP_KIND_MCC_SINGLEPLAYER;
}

static boolean map_kind_mcc(short kind)
{
	return kind == MAP_KIND_MCC_SINGLEPLAYER || kind == MAP_KIND_MCC_MULTIPLAYER;
}

/* tab -1 and the tab past the last label are the two button glyphs */
static short map_kind_tab(short kind, boolean category, short tab)
{
	short format = kind / 2, mode = kind % 2;

	if (category)
		mode = tab < 0 || tab >= 2 ? 1 - mode : tab;
	else
		format = tab < 0 ? (format + 2) % 3 : tab >= 3 ? (format + 1) % 3 : tab;
	return 2 * format + mode;
}

/* keep the same window while the selection is still in it */
static short selection_first_visible(short first, short chosen, short count, short rows)
{
	return (short)PIN(first, MAX(chosen - rows + 1, 0), MIN(chosen, MAX(count - rows, 0)));
}

static short map_kind_scroll(short first, short chosen, short count)
{
	return selection_first_visible(first, chosen, count, menu_map_selection_rows());
}

/* a Custom Edition map's own list keeps its two scroll buttons */
#define CUSTOM_MAP_LIST_ROWS 9

static boolean map_own_list(struct widget_instance *list)
{
	return custom_edition_menu_widget(list) && !strcmp(list->name, "select_screen_list_template");
}

static short map_kind_first(short chosen, short count, short rows)
{
	return (short)PIN(chosen - rows / 2, 0, MAX(count - rows, 0));
}

static boolean list_scrolls_at_end(void);

static void scroll_button_set(struct widget_instance *row, char const *name, boolean shown, boolean enabled);

static void map_kind_focus(struct widget_instance *list, short first, short chosen)
{
	focus_row(list, (short)(1 + chosen - first));
}

static struct
{
	short kind, step;
	/* hosting over the network, which co-op needs */
	boolean hosting;
	/* the multiplayer maps (ui_widget_port_multiplayer_maps): the Xbox's,
	then the Custom Edition ones */
	short map_count;
	short first, chosen;
	/* the level or Custom Edition campaign map (the kind's entry) whose
	difficulties are listed */
	short level;
} map_list;

static void map_difficulty_text(short difficulty, wchar_t *text);

static short map_kind_rows_update(struct widget_instance *list, short *first, short count,
	void (*entry_text)(short entry, wchar_t *text))
{
	boolean own_screen = map_own_list(list);
	short rows = own_screen ? CUSTOM_MAP_LIST_ROWS :
		entry_text == map_difficulty_text ? NUMBER_OF_GAME_DIFFICULTY_LEVELS : menu_map_selection_rows();
	short shown = (short)MIN(count, rows);
	short row = focused_row(list), index = 0;
	short focused_entry;
	struct widget_instance *child;

	if (!own_screen)
	{
		visible_set(list->child, FALSE);
		if (!count)
			focus_row(list, NONE);
	}
	else if (row >= 1 && row == shown && *first + shown < count && list_scrolls_at_end())
	{
		(*first)++;
		focus_row(list, --row);
	}
	else if (row == 1 && *first > 0 && list_scrolls_at_end())
	{
		(*first)--;
		focus_row(list, ++row);
	}
	focused_entry = row < 1 || row > shown ? NONE : (short)(*first + row - 1);
	for (child = list->child; child; child = child->next, index++)
	{
		wchar_t text[ROW_TEXT_LENGTH];

		if (index < 1)
			continue;
		if (strncmp(child->name, "list_item_", 10))
			break;
		child->visible = index <= shown;
		if (child->visible)
		{
			entry_text((short)(*first + index - 1), text);
			text_set(named(child, "list_item_text", 0), text);
			if (own_screen && (child->animation.number_of_sprite_frames == 2 || child->animation.number_of_sprite_frames == 3))
			{
				short chosen = focused_entry == NONE ? map_list.chosen : focused_entry;

				child->animation.current_frame_index = *first + index - 1 == chosen ? 1 : 0;
			}
		}
		if (own_screen)
		{
			visible_set(named(child, "scroll_up_button", 0), FALSE);
			visible_set(named(child, "scroll_down_button", 0), FALSE);
		}
	}
	/* (Edit Gametypes starts with Create New and Delete, then OK and Back) */
	if (!own_screen && child && child->child && !strcmp(list->name, "playlist_select_list"))
	{
		visible_set(child->child->next, count > 0);
		visible_set(named(child, "playlist_button_ok", 0), count > 0);
		if (!count && (!child->focused_child || !child->focused_child->visible))
			focus_row(child, 0);
	}
	else if (!own_screen && child && child->child)
	{
		struct widget_instance *ok = child->child;

		if (!count)
			focus_row(child, 1);
		else if (!ok->visible)
			focus_row(child, 0);
		ok->visible = count > 0;
	}
	return focused_entry;
}

/* the Xbox's multiplayer maps: the first of the multiplayer maps
(ui_widget_port_multiplayer_maps), which go on with the Custom Edition ones */
static short xbox_multiplayer_map_count(short multiplayer_map_count)
{
	return (short)MAX(multiplayer_map_count - custom_edition_maps_count(FALSE), 0);
}

static void multiplayer_map_text(short map, wchar_t *text)
{
	string_get("pc\\main_menu\\mp_map_list", map, text);
}

/* a Custom Edition map's name (the menus find its name, picture and
description by its display index: custom_edition_maps.c) */
static struct custom_edition_map_browser custom_solo_browser, custom_host_browsers[2];

static struct custom_edition_map_browser *custom_browser(short kind, boolean solo)
{
	if (kind == MAP_KIND_CUSTOM_SINGLEPLAYER)
		return solo ? &custom_solo_browser : &custom_host_browsers[TRUE];
	return kind == MAP_KIND_CUSTOM_MULTIPLAYER ? &custom_host_browsers[FALSE] : NULL;
}

static void custom_solo_map_text(short row, wchar_t *text)
{
	custom_edition_browser_text(&custom_solo_browser, row, text, ROW_TEXT_LENGTH);
}

static void custom_campaign_map_text(short row, wchar_t *text)
{
	custom_edition_browser_text(&custom_host_browsers[TRUE], row, text, ROW_TEXT_LENGTH);
}

static void custom_multiplayer_map_text(short row, wchar_t *text)
{
	custom_edition_browser_text(&custom_host_browsers[FALSE], row, text, ROW_TEXT_LENGTH);
}

/* the New Game screen supplied by a Custom Edition map has its own description */
static void map_description_show(struct widget_instance *description, short map)
{
	struct widget_instance *widget;

	if ((widget = named(description, "mp_map_right_name", 0)) != NULL)
		widget->parameters.text_box.string_list_index = map;
	if ((widget = named(description, "mp_map_right_pic", 0)) != NULL)
		widget->animation.current_frame_index = map;
	if ((widget = named(description, "mp_map_right_data", 0)) != NULL)
		widget->parameters.text_box.string_list_index = map;
}

static struct
{
	short first, chosen, folder_first;
} mcc_solo_list;

static struct mcc_map_browser mcc_solo_browser;

static void mcc_browser_focus(struct widget_instance *list, struct mcc_map_browser *browser,
	short *first, short *chosen)
{
	*chosen = browser->chosen;
	*first = map_kind_scroll(*first, *chosen, browser->count);
	if (browser->count)
		map_kind_focus(list, *first, *chosen);
	else
		focus_row(list, NONE);
}

static void mcc_solo_map_text(short row, wchar_t *text)
{
	mcc_map_browser_text(&mcc_solo_browser, row, text);
}

static void text_append(wchar_t *text, short size, wchar_t const *word);

/* the help under a folder in the MCC map lists' panel, in a text box of this length */
#define MCC_FOLDER_HELP_LENGTH (ROW_TEXT_LENGTH * 3)

/* a collection holds items by several authors. Only individual Workshop items have a publisher */
static void mcc_folder_help_text(struct mcc_map_browser const *browser, short row, wchar_t *help, short size)
{
	char author[WORKSHOP_AUTHORS_NAME_SIZE];
	/* (one more than the name: mods_wide_text keeps 2 for a line break) */
	wchar_t wide[WORKSHOP_AUTHORS_NAME_SIZE + 1];

	help[0] = 0;
	text_append(help, size, browser->count ? L"Open folder to\r\nchoose a map." : L"No MCC maps found\r\nin this category.");
	if (row < 0 || row >= browser->count || !browser->folders[row] || browser->groups[row] != NONE ||
		!workshop_authors_get(mcc_maps_item_id(browser->entries[row]), author, sizeof(author)))
	{
		return;
	}
	mods_wide_text(author, wide, NUMBEROF(wide));
	text_append(help, size, L"\r\n\r\nPublisher: ");
	text_append(help, size, wide);
}

static boolean mcc_solo_folder_choose(struct widget_instance *list)
{
	struct mcc_map_browser *browser = &mcc_solo_browser;

	if (!mcc_map_browser_enter(browser, mcc_solo_list.chosen))
		return FALSE;
	mcc_solo_list.folder_first = mcc_solo_list.first;
	mcc_solo_list.first = 0;
	mcc_browser_focus(list, browser, &mcc_solo_list.first, &mcc_solo_list.chosen);
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	return TRUE;
}

static void mcc_solo_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct mcc_map_browser *browser = &mcc_solo_browser;
	short row = map_kind_rows_update(list, &mcc_solo_list.first, browser->count, mcc_solo_map_text);

	if (row != NONE)
	{
		mcc_solo_list.chosen = row;
		mcc_map_browser_select(browser, row);
	}
	profile_name_show(description);
}

static struct
{
	short kind, first, chosen;
} level_list;

static void custom_solo_focus(struct widget_instance *list)
{
	level_list.chosen = custom_solo_browser.chosen;
	level_list.first = map_kind_first(level_list.chosen, custom_solo_browser.count, menu_map_selection_rows());
	map_kind_focus(list, level_list.first, level_list.chosen);
}

/* Handle Back explicitly: a failed handler would propagate B to the
screen's default back action even after returning to the package list. */
static boolean mcc_solo_back(struct widget_instance *list, boolean *widget_deleted)
{
	struct widget_instance *child = named(list, "solo_level_select_list", 0);

	if (child)
		list = child;
	if (level_list.kind == MAP_KIND_CUSTOM_SINGLEPLAYER && custom_edition_browser_back(&custom_solo_browser))
	{
		custom_solo_focus(list);
		ui_play_audio_feedback_sound(SOUND_BACK);
		return TRUE;
	}
	if (map_kind_mcc(level_list.kind) && mcc_map_browser_back(&mcc_solo_browser))
	{
		mcc_solo_list.first = mcc_solo_list.folder_first;
		mcc_browser_focus(list, &mcc_solo_browser,
			&mcc_solo_list.first, &mcc_solo_list.chosen);
		ui_play_audio_feedback_sound(SOUND_BACK);
		return TRUE;
	}
	ui_play_audio_feedback_sound(SOUND_BACK);
	ui_widget_port_go_back(list);
	*widget_deleted = TRUE;
	return TRUE;
}

/* a map list's entries of a kind (the Map screen's difficulties aside) */
static short map_kind_count(short kind, short multiplayer_map_count, boolean solo)
{
	switch (kind)
	{
	case MAP_KIND_SINGLEPLAYER:
		return NUMBER_OF_SINGLE_PLAYER_LEVELS;
	case MAP_KIND_MULTIPLAYER:
		return xbox_multiplayer_map_count(multiplayer_map_count);
	case MAP_KIND_CUSTOM_SINGLEPLAYER:
		return custom_browser(kind, solo)->count;
	case MAP_KIND_MCC_SINGLEPLAYER:
		return mcc_maps_type_count(TRUE);
	case MAP_KIND_MCC_MULTIPLAYER:
		return mcc_maps_type_count(FALSE);
	default:
		return custom_host_browsers[FALSE].count;
	}
}

/* the display index of a multiplayer or Custom Edition kind's entry, for its
description and thumbnail */
static short map_kind_display_index(short kind, short entry, boolean solo)
{
	struct custom_edition_map_browser *browser = custom_browser(kind, solo);

	return browser ? custom_edition_maps_display_index_of(browser->campaign,
		custom_edition_browser_map(browser, entry)) : entry;
}

/* "initialize sp level list solo" starts on the level last played */
static boolean level_list_initialize(struct widget_instance *list, short controller)
{
	struct player_profile profile;
	short level;

	mcc_maps_rescan();
	custom_edition_maps_look_again();

	if (!campaign_profile(controller, &profile))
		return FALSE;
	campaign_levels_read(&profile);
	level = PIN(profile.last_single_player_map_played, 0, NUMBER_OF_SINGLE_PLAYER_LEVELS - 1);
	if (campaign.saved_level != NONE)
		level = campaign.saved_level;
	if (!campaign.levels[level].available)
		level = 0;
	campaign.shown_level = level;
	/* Keep the folder when the difficulty screen recreates this list. */
	if (level_list.kind == MAP_KIND_CUSTOM_SINGLEPLAYER && custom_solo_browser.folder[0])
	{
		custom_edition_browser_open(&custom_solo_browser, TRUE, NONE);
		custom_solo_focus(list);
	}
	else if (level_list.kind == MAP_KIND_MCC_SINGLEPLAYER)
	{
		mcc_map_browser_open(&mcc_solo_browser, TRUE);
		mcc_browser_focus(list, &mcc_solo_browser, &mcc_solo_list.first, &mcc_solo_list.chosen);
	}
	else
	{
		level_list.kind = MAP_KIND_SINGLEPLAYER;
		level_list.chosen = level;
		level_list.first = map_kind_first(level, NUMBER_OF_SINGLE_PLAYER_LEVELS, menu_map_selection_rows());
		map_kind_focus(list, level_list.first, level_list.chosen);
	}
	return TRUE;
}

static void level_row_text(short level, wchar_t *text)
{
	string_get("pc\\main_menu\\map_list", campaign.levels[level].available ? level : LEVEL_UNAVAILABLE, text);
}

/* "solo map list update" */
static void level_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	short kind = level_list.kind, count, entry;

	if (map_kind_mcc(kind))
	{
		mcc_solo_list_update(list);
		return;
	}
	count = map_kind_count(kind, 0, TRUE);
	entry = map_kind_rows_update(list, &level_list.first, count,
		kind == MAP_KIND_SINGLEPLAYER ? level_row_text : custom_solo_map_text);
	if (entry != NONE)
		level_list.chosen = entry;
	if (kind == MAP_KIND_SINGLEPLAYER)
		campaign.shown_level = level_list.chosen;
	profile_name_show(description);
}

/* a tap can focus and activate a map or folder before the next update */
static boolean level_choose(struct widget_instance *list)
{
	short level;

	level_list_update(list);
	level = campaign.shown_level;
	if (level_list.kind != MAP_KIND_SINGLEPLAYER)
	{
		char const *map_name;

		if (map_kind_mcc(level_list.kind))
		{
			short index;

			if (mcc_solo_folder_choose(list))
				return FALSE;
			index = mcc_map_browser_index(&mcc_solo_browser, mcc_solo_list.chosen);
			map_name = mcc_maps_level_name(index);
		}
		else
		{
			if (custom_edition_browser_enter(&custom_solo_browser, level_list.chosen))
			{
				custom_solo_focus(list);
				ui_play_audio_feedback_sound(SOUND_FORWARD);
				return FALSE;
			}
			map_name = custom_edition_maps_level_name(map_kind_display_index(level_list.kind, level_list.chosen, TRUE));
		}
		if (!map_name)
			return campaign_fail();
		main_set_map_name(map_name);
		main_defer_map_map_change();
		return TRUE;
	}
	if (level < 0 || level >= NUMBER_OF_SINGLE_PLAYER_LEVELS || !campaign.levels[level].available)
		return campaign_fail();
	/* (not yet: setting it at the main menu changes map, as the Xbox's has it
	not) */
	main_set_map_name(main_get_solo_level_name(level));
	main_defer_map_map_change();
	return TRUE;
}

/* the difficulty menu: "difficulty item select" starts the game at the
item's; "set difficulty" (its OK button) at the one its description shows */
static boolean difficulty_start(short difficulty, short controller)
{
	struct player_profile profile;
	char const *map_name = main_get_map_name();

	if (!campaign_profile(controller, &profile))
		return campaign_fail();
	if (mcc_maps_level_campaign(map_name))
	{
		campaign_start(map_name, PIN(difficulty, 0, 3), controller);
		return TRUE;
	}
	/* (a campaign level, or a Custom Edition campaign map) */
	if (!custom_edition_maps_level_campaign(map_name))
		map_name = main_get_solo_level_name(0);
	campaign_start(map_name, PIN(difficulty, 0, 3), controller);
	return TRUE;
}

static short difficulty_shown(struct widget_instance *widget)
{
	for (; widget; widget = widget->parent)
	{
		if (!strcmp(widget->name, "difficulty_select_list") && widget->parameters.list.extended_description)
		{
			struct widget_instance *picture = named(widget->parameters.list.extended_description,
				"difficulty_options", 0);

			return picture ? picture->animation.current_frame_index : main_get_difficulty();
		}
	}
	return main_get_difficulty();
}

static short sibling_index(struct widget_instance *widget)
{
	struct widget_instance *child;
	short index = 0;

	for (child = widget->parent ? widget->parent->child : widget; child && child != widget; child = child->next)
		index++;
	return index;
}

/* Load Game's list: each profile's saved game (read with the profile as
player 1's, which then is again) */
static void saved_games_read(short controller)
{
	struct player_profile profile, active;
	long profiles[MAXIMUM_PROFILES];
	long active_index;
	word count = MAXIMUM_PROFILES;
	short index;

	campaign.saved_game_count = 0;
	memset(mcc_saved_game_names, 0, sizeof(mcc_saved_game_names));
	if (!campaign_profile(controller, &active))
		return;
	active_index = player_ui_get_active_player_profile_index(0);
	player_profiles_enumerate_available_to_local_player_index(NONE, &count, profiles, FALSE);
	for (index = 0; index < (short)count && campaign.saved_game_count < MAXIMUM_ROWS; index++)
	{
		struct campaign_saved_game *saved_game = &campaign.saved_games[campaign.saved_game_count];
		char const *map_name;

		if (!((unsigned long)profiles[index] & PROFILE_VALID_BIT) || !player_profile_get(profiles[index], &profile))
			continue;
		player_ui_set_active_player_profile(0, profiles[index], &profile);
		if (mcc_saved_game_read(mcc_saved_game_names[campaign.saved_game_count], &saved_game->difficulty))
		{
			saved_game->profile_index = profiles[index];
			saved_game->level = NONE;
			ustrncpy(saved_game->profile_name, profile.player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
			saved_game->profile_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
			campaign.saved_game_count++;
			continue;
		}
		if (ui_widget_port_saved_game(&map_name, &saved_game->level, &saved_game->difficulty))
		{
			saved_game->profile_index = profiles[index];
			ustrncpy(saved_game->profile_name, profile.player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
			saved_game->profile_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
			campaign.saved_game_count++;
		}
	}
	player_ui_set_active_player_profile(0, active_index, &active);
	campaign_levels_read(&active);
}

/* "load game menu init" */
static boolean saved_game_list_initialize(struct widget_instance *list, short controller)
{
	short index;

	saved_games_read(controller);
	campaign.shown_saved_game = 0;
	for (index = 0; index < campaign.saved_game_count; index++)
	{
		if (campaign.saved_games[index].profile_index == player_ui_get_active_player_profile_index(0))
			campaign.shown_saved_game = index;
	}
	focus_row(list, campaign.saved_game_count ? campaign.shown_saved_game : NONE);
	return TRUE;
}

static void saved_game_row_text(short row, wchar_t *text)
{
	ustrncpy(text, campaign.saved_games[row].profile_name, ROW_TEXT_LENGTH - 1);
	text[ROW_TEXT_LENGTH - 1] = 0;
}

/* "load game list update" */
static void saved_game_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct widget_instance *item = named(description, "load_level_right_item", 0);
	short row = focused_row(list);

	rows_update(list, campaign.saved_game_count, saved_game_row_text);
	if (row != NONE && row < campaign.saved_game_count)
		campaign.shown_saved_game = row;
	if (campaign.shown_saved_game >= campaign.saved_game_count)
		campaign.shown_saved_game = campaign.saved_game_count - 1;
	if (item)
		item->visible = campaign.saved_game_count > 0;
	if (campaign.saved_game_count > 0)
	{
		struct campaign_saved_game const *saved_game = &campaign.saved_games[campaign.shown_saved_game];

		if (mcc_saved_game_names[campaign.shown_saved_game][0])
		{
			short index = mcc_maps_find(mcc_saved_game_names[campaign.shown_saved_game]);
			struct widget_instance *picture = named(description, "load_level_right_pic", 0);
			level_description(description, "load_level",
				index == NONE ? LEVEL_UNAVAILABLE : MCC_MAPS_FIRST_DISPLAY_INDEX + index,
				FALSE, NULL, saved_game->difficulty);
			if (picture) picture->animation.current_frame_index = LEVEL_UNAVAILABLE;
			profile_name_show(description);
			return;
		}
		level_description(description, "load_level", saved_game->level, FALSE, NULL, saved_game->difficulty);
	}
	else if (row != NONE)
	{
		focus_row(list, NONE);
	}
	profile_name_show(description);
}

/* "load game menu activated": the saved game goes on, with its profile as
player 1's */
static boolean saved_game_continue(short controller)
{
	struct campaign_saved_game const *saved_game;
	struct player_profile profile;

	if (campaign.shown_saved_game < 0 || campaign.shown_saved_game >= campaign.saved_game_count)
		return campaign_fail();
	saved_game = &campaign.saved_games[campaign.shown_saved_game];
	if (!player_profile_get(saved_game->profile_index, &profile))
		return campaign_fail();
	player_ui_set_active_player_profile(0, saved_game->profile_index, &profile);
	if (mcc_saved_game_names[campaign.shown_saved_game][0])
	{
		char const *name = mcc_saved_game_names[campaign.shown_saved_game];
		if (!mcc_cache_require(name, 0))
			return campaign_fail();
		campaign_start(name, saved_game->difficulty, controller);
		return TRUE;
	}
	campaign_start(main_get_solo_level_name(saved_game->level), saved_game->difficulty, controller);
	return TRUE;
}

/* "load game menu delete request" (before its question) and "delete
finish" (its OK): the saved game shown goes */
static boolean saved_game_delete_request(void)
{
	if (campaign.shown_saved_game < 0 || campaign.shown_saved_game >= campaign.saved_game_count)
		return campaign_fail();
	campaign.saved_game_to_delete = campaign.shown_saved_game;
	return TRUE;
}

static boolean saved_game_delete(short controller)
{
	char path[256];

	if (campaign.saved_game_to_delete < 0 || campaign.saved_game_to_delete >= campaign.saved_game_count ||
		!player_profile_get_enclosing_directory_path(campaign.saved_games[campaign.saved_game_to_delete].profile_index,
			path) || strlen(path) + strlen("savegame.bin") >= sizeof(path))
	{
		return campaign_fail();
	}
	strcat(path, "savegame.bin");
	if (!DeleteFileA(path))
		platform_log("menus: could not delete %s", path);
	campaign.saved_game_to_delete = NONE;
	saved_games_read(controller);
	return TRUE;
}

/* the settings' screens (tools/port_settings.py): every spinner of a
setting in the screen */
static void settings_each(struct widget_instance *widget, boolean (*visit)(struct widget_instance *spinner,
	struct pc_menu_setting *setting))
{
	struct widget_instance *child;

	for (child = widget->child; child; child = child->next)
	{
		struct pc_menu_setting *setting = child->type == 2 && !spinner_item(child) ?
			pc_menu_setting_get(child->definition_tag_index) : NULL;

		if (setting)
			visit(child, setting);
		else
			settings_each(child, visit);
	}
}

static struct widget_instance *screen_of(struct widget_instance *widget)
{
	while (widget->parent)
		widget = widget->parent;
	return widget;
}

/* "port settings save" (OK): those changed written, and applied */
static boolean setting_changed_save(struct widget_instance *spinner, struct pc_menu_setting *setting)
{
	short index = spinner->parameters.list.selected_index;
	struct pc_menu_setting *kept;

	if (index < 0 || index >= setting->value_count)
		return TRUE;
	/* (OK decides the setting for the screen the page opened from too, also when it is the value saved already) */
	while ((kept = pc_menu_setting_kept(setting->setting)) != NULL)
		kept->kept_index = NONE;
	if (index == setting->loaded_index)
		return TRUE;
	if (!setting_write(setting->setting, setting->values[index]))
	{
		platform_log("menus: could not set %s", setting->setting);
		return FALSE;
	}
	platform_log("menus: %s = %s", setting->setting, setting->values[index]);
	setting->loaded_index = index;
	return TRUE;
}

/* "port settings keep" */
static boolean setting_keep(struct widget_instance *spinner, struct pc_menu_setting *setting)
{
	short index = spinner->parameters.list.selected_index;

	setting->kept_index = index >= 0 && index < setting->value_count && index != setting->loaded_index ? index : NONE;
	return TRUE;
}

/* "port settings defaults" */
static boolean setting_default_show(struct widget_instance *spinner, struct pc_menu_setting *setting)
{
	char text[300];

	if (setting_text(setting->setting, text, sizeof(text), TRUE))
		spinner->parameters.list.selected_index = setting_value_index(setting, text);
	return TRUE;
}

/* "port settings help": the line of the row chosen (by its label's string:
the buttons' is the first) */
static void settings_help(struct widget_instance *list)
{
	struct widget_instance *help = list->parameters.list.extended_description;
	struct widget_instance *row = list->focused_child;
	short index = 0;

	if (!help)
		return;
	if (row && row->child && row->child->type == 1 && strncmp(row->name, "button", 6))
	{
		short label = pc_menu_string_index(row->child->definition_tag_index);

		if (label != NONE)
			index = label + 1;
	}
	help->parameters.text_box.string_list_index = index;
}

static char const *shadow_setting_choice(struct widget_instance *spinner)
{
	struct pc_menu_setting *setting = spinner ? pc_menu_setting_get(spinner->definition_tag_index) : NULL;
	short index = spinner ? spinner->parameters.list.selected_index : NONE;

	return setting && index >= 0 && index < setting->value_count ? setting->values[index] : NULL;
}

/* Follow the pending choices so the menu updates before OK saves them. */
static void shadow_rows_show(struct widget_instance *list)
{
	struct widget_instance *mode = named(list, "modern_shadows_spinner", 0);
	struct widget_instance *sun = named(list, "environment_sun_spinner", 0);
	char const *mode_choice = shadow_setting_choice(mode);
	char const *sun_choice = shadow_setting_choice(sun);
	boolean modern = mode_choice && strcmp(mode_choice, "off");
	boolean show_sun_options = modern && sun_choice && !strcmp(sun_choice, "true");
	struct widget_instance *row;
	short index, sun_index = NONE, top;

	if (!mode) return;
	top = mode->parent->vertical_offset;
	for (index = 0, row = list->child; row; row = row->next, index++)
	{
		if (strncmp(row->name, "op_", 3)) continue;
		if (sun && row == sun->parent) sun_index = index;
		if (!strcmp(row->name, "op_soft_shadow_filter"))
			row->visible = mode_choice && !strcmp(mode_choice, "soft");
		else if (!strcmp(row->name, "op_environment_distant_sun") || !strcmp(row->name, "op_sun_colour_tint") ||
			!strcmp(row->name, "op_sun_shadow_detail_range"))
			row->visible = show_sun_options;
		else if (row != mode->parent && strcmp(row->name, "op_shadow_resolution"))
			row->visible = modern;
		if (row->visible)
		{
			row->vertical_offset = top;
			top += 29;
		}
	}
	if (list->focused_child && !list->focused_child->visible)
	{
		if (modern && sun_index != NONE && strcmp(list->focused_child->name, "op_soft_shadow_filter"))
			focus_row(list, sun_index);
		else
			focus_row(list, 0);
	}
}

/* Video Setup's Resolution and Window Size, in the one row's place
(tools/port_settings.py): the one the display mode shown uses (Window Size
the window's, Resolution fullscreen's and borderless's) is shown, and the
list passes over the other, which takes no focus while it is hidden */
static void video_rows_show(struct widget_instance *list)
{
	struct widget_instance *mode = named(list, "mode_spinner", 0);
	struct widget_instance *resolution = named(list, "op_resolution", 0);
	struct widget_instance *window_size = named(list, "op_window_size", 0);
	struct pc_menu_setting *setting = mode ? pc_menu_setting_get(mode->definition_tag_index) : NULL;
	struct widget_instance *shown, *child;
	short index;

	if (!setting || !resolution || !window_size)
		return;
	index = mode->parameters.list.selected_index;
	shown = index >= 0 && index < setting->value_count && !strcmp(setting->values[index], "windowed") ?
		window_size : resolution;
	resolution->visible = shown == resolution;
	window_size->visible = shown == window_size;
	/* (the focus on the one hidden goes to the one shown: Defaults can
	change the mode while it has it) */
	if (list->focused_child == (shown == resolution ? window_size : resolution))
	{
		for (index = 0, child = list->child; child && child != shown; child = child->next)
			index++;
		list->focused_child = shown;
		list->parameters.list.selected_index = index;
	}
}

/* (OK saves hidden spinners too, so keep an unsaved choice in reach) */
static void color_depth_row_show(struct widget_instance *list)
{
	struct widget_instance *spinner = named(list, "color_depth_spinner", 0);
	struct widget_instance *row;

	if (!spinner)
		return;
	row = spinner->parent;
	row->visible = spinner->parameters.list.selected_index == 1 || platform_ten_bit_color_offered();
	if (!row->visible && list->focused_child == row && row->previous)
		focus_row(list, sibling_index(row->previous));
}

/* Network Setup's SERVER BROWSER's MASTER SERVERS (tools/port_settings.py:
its words): how many of masters.txt's answered when the browser last asked,
"<answered> OF <count>"; none listed, not asked yet, or off (network.listings
is "brokers"). masters.txt is read again every few seconds */
#define SERVER_BROWSER_WORDS \
	"pc\\main_menu\\settings_select\\player_setup\\player_profile_edit\\network_setup\\server_browser\\words"
enum
{
	_master_servers_word_of,
	_master_servers_word_none,
	_master_servers_word_not_asked,
	_master_servers_word_off,
};

static void master_servers_show(struct widget_instance *list)
{
	static int listed;
	static unsigned long read_time;
	static boolean read;
	struct widget_instance *value = named(list, "master_servers_value", 0);
	wchar_t text[ROW_TEXT_LENGTH], word[ROW_TEXT_LENGTH];
	int count, answered, asked;

	if (!value)
		return;
	if (!read || system_milliseconds() - read_time > 3000)
	{
		static char urls[MASTER_LIST_MAXIMUM_MASTERS][MASTER_LIST_URL_SIZE];
		static unsigned char keys[MASTER_LIST_MAXIMUM_MASTERS][MASTER_LIST_KEY_SIZE];

		listed = master_list_read(config_string("network.masters_file"), urls, keys, MASTER_LIST_MAXIMUM_MASTERS);
		read_time = system_milliseconds();
		read = TRUE;
	}
	master_list_counts(&count, &answered, &asked);
	if (master_list_policy() == _master_listings_brokers)
		words_get(SERVER_BROWSER_WORDS, _master_servers_word_off, text, NUMBEROF(text));
	else if (!listed)
		words_get(SERVER_BROWSER_WORDS, _master_servers_word_none, text, NUMBEROF(text));
	else if (!asked)
		words_get(SERVER_BROWSER_WORDS, _master_servers_word_not_asked, text, NUMBEROF(text));
	else
	{
		words_get(SERVER_BROWSER_WORDS, _master_servers_word_of, word, NUMBEROF(word));
		usnprintf(text, NUMBEROF(text) - 1, L"%d %s %d", answered, word, count);
		text[NUMBEROF(text) - 1] = 0;
	}
	text_set(value, text);
}

/* Network Setup's DISCORD ACCOUNT (tools/port_settings.py: its words): the
account, "LINKED AS <name> (<n> OF <masters>)", the link page's code while it
waits, revoked, expired (the passes ran out and no master answered), or not
linked; and a row a master, "<host>: <its state>", a server that refused
this machine for its VPN marking the one to link with (player_link.c) */
#define DISCORD_ACCOUNT_WORDS \
	"pc\\main_menu\\settings_select\\player_setup\\player_profile_edit\\network_setup\\discord_account\\words"
enum
{
	_discord_account_word_none,
	_discord_account_word_linked,
	_discord_account_word_waiting,
	_discord_account_word_revoked,
	_discord_account_word_expired,
	_discord_account_word_of,
	_discord_account_word_needed,
	_discord_account_word_no_master,
};

/* text widened into a wide one (ASCII) */
static void discord_account_widen(char const *text, wchar_t *wide, long size)
{
	long index;

	for (index = 0; text[index] && index < size - 1; index++)
		wide[index] = (wchar_t)(unsigned char)text[index];
	wide[index] = 0;
}

/* a state's word and its detail (a name, a code), into text */
static void discord_account_state_text(int state, char const *name, char const *code, wchar_t *text, long size)
{
	wchar_t word[ROW_TEXT_LENGTH], detail[48];
	short word_index = state == _player_link_state_linked ? _discord_account_word_linked :
		state == _player_link_state_waiting ? _discord_account_word_waiting :
		state == _player_link_state_revoked ? _discord_account_word_revoked :
		state == _player_link_state_expired ? _discord_account_word_expired :
		state == _player_link_state_needed ? _discord_account_word_needed : _discord_account_word_none;

	words_get(DISCORD_ACCOUNT_WORDS, word_index, word, NUMBEROF(word));
	discord_account_widen(state == _player_link_state_waiting ? code : state == _player_link_state_linked ||
		state == _player_link_state_expired ? name : "", detail, NUMBEROF(detail));
	if (detail[0])
		usnprintf(text, size - 1, L"%s %s", word, detail);
	else
		usnprintf(text, size - 1, L"%s", word);
	text[size - 1] = 0;
}

static void discord_account_show(struct widget_instance *list)
{
	struct widget_instance *value = named(list, "discord_account_value", 0);
	wchar_t text[ROW_TEXT_LENGTH], state_text[ROW_TEXT_LENGTH], word[ROW_TEXT_LENGTH], wide[96];
	char name[PLAYER_LINK_NAME_SIZE + 1], code[PLAYER_LINK_CODE_SIZE], host[80], row[32];
	long master;
	int state, linked, masters;

	if (!value)
		return;
	state = player_link_state(name, sizeof(name), code, sizeof(code), &linked, &masters);
	discord_account_state_text(state, name, code, text, NUMBEROF(text));
	/* ("(1 OF 2)": the masters it is linked with) */
	if (state == _player_link_state_linked && masters > 1)
	{
		words_get(DISCORD_ACCOUNT_WORDS, _discord_account_word_of, word, NUMBEROF(word));
		usnprintf(state_text, NUMBEROF(state_text) - 1, L"%s (%d %s %d)", text, linked, word, masters);
		state_text[NUMBEROF(state_text) - 1] = 0;
		text_set(value, state_text);
	}
	else
	{
		text_set(value, text);
	}
	for (master = 0; master < PLAYER_LINK_MAXIMUM_MASTERS; master++)
	{
		struct widget_instance *row_value;

		snprintf(row, sizeof(row), "link_master_%ld_value", master + 1);
		row_value = named(list, row, 0);
		if (!row_value)
			continue;
		state = player_link_master_state((int)master, host, sizeof(host), name, sizeof(name), code, sizeof(code));
		if (!host[0])
		{
			words_get(DISCORD_ACCOUNT_WORDS, _discord_account_word_no_master, text, NUMBEROF(text));
			text_set(row_value, text);
			continue;
		}
		discord_account_state_text(state, name, code, state_text, NUMBEROF(state_text));
		discord_account_widen(host, wide, NUMBEROF(wide));
		usnprintf(text, NUMBEROF(text) - 1, L"%s: %s", wide, state_text);
		text[NUMBEROF(text) - 1] = 0;
		text_set(row_value, text);
	}
}

/* Graphics' button style follows the pending HUD choice, including Defaults.
The remaining options close the gap; the help and bottom buttons stay put. */
/* Button Appearance filters its rows in the controller feature module. */
#include "controller_buttons.h"
#include "../src/dualsense.h"
#include "keyboard_prompts.h"
#include "menu_button_glyphs.h"
#include "controller_button_menu.inl"

/* the pending Main Menu choice controls visibility without resetting either preference */
static void menu_style_rows_show(struct widget_instance *list)
{
	struct widget_instance *menus = named(list, "menus_spinner", 0);
	struct widget_instance *layout, *thumbnail, *row;
	boolean pc;
	short shift;

	if (!menus)
		return;
	layout = named(list, "op_map_selection_layout", 0);
	thumbnail = named(list, "op_map_thumbnail_style", 0);
	if (!layout || !thumbnail)
		return;
	pc = menus->parameters.list.selected_index == 0;
	if (layout->visible != pc)
	{
		shift = 2 * (thumbnail->vertical_offset - layout->vertical_offset);
		for (row = thumbnail->next; row && !strncmp(row->name, "op_", 3); row = row->next)
			row->vertical_offset += pc ? shift : -shift;
		layout->visible = thumbnail->visible = pc;
	}
	if (!pc && (list->focused_child == layout || list->focused_child == thumbnail))
		focus_row(list, sibling_index(menus->parent));
}

static void hud_button_style_row_show(struct widget_instance *list)
{
	struct widget_instance *hud = named(list, "high_res_hud_spinner", 0);
	struct widget_instance *row = named(list, "op_hud_button_style", 0);
	struct pc_menu_setting *setting = hud ? pc_menu_setting_get(hud->definition_tag_index) : NULL;
	struct widget_instance *child;
	short index;
	boolean visible;

	if (named(list, "op_auto_button_detection", 0))
	{
		controller_button_rows_show(list);
		return;
	}
	if (!setting || !row) return;
	index = hud->parameters.list.selected_index;
	visible = index >= 0 && index < setting->value_count && !strcmp(setting->values[index], "true");
	if (row->visible != visible)
	{
		for (child = row->next; child; child = child->next)
			if (!strncmp(child->name, "op_", 3))
				child->vertical_offset += visible ? 30 : -30;
		row->visible = visible;
	}
	if (!visible && list->focused_child == row)
	{
		for (index = 0, child = list->child; child && child != hud->parent; child = child->next)
			index++;
		list->focused_child = hud->parent;
		list->parameters.list.selected_index = index;
	}
}

/* ---------- HDR Calibration (tools/port_settings.py): the HDR page's row
for it is there only with an HDR display (display.hdr_output's window, the
system's HDR on); on its screen the renderer draws the pattern of the row
chosen, at the values the rows show, and the display takes them until the
screen closes (d3d8_gl.c). OK writes them, as any settings screen's does. */

/* d3d8_gl.c's patterns */
#define HDR_CALIBRATION_PEAK 0
#define HDR_CALIBRATION_PAPER_WHITE 1

/* the pattern shown: the last row chosen's (the buttons keep it) */
static int hdr_calibration_pattern = HDR_CALIBRATION_PEAK;

static void hdr_calibration_row_show(struct widget_instance *list)
{
	struct widget_instance *row = named(list, "op_hdr_calibration", 0);
	struct widget_instance *child;
	short index;

	if (!row)
		return;
	row->visible = halo_hdr_calibration_available() != 0;
	/* (the focus on it, if the display's HDR went off, to the row before) */
	if (!row->visible && list->focused_child == row && row->previous)
	{
		for (index = 0, child = list->child; child && child != row->previous; child = child->next)
			index++;
		list->focused_child = row->previous;
		list->parameters.list.selected_index = index;
	}
}

/* the number a spinner of a setting shows; 0 if none */
static int setting_number_shown(struct widget_instance *list, char const *spinner_name)
{
	struct widget_instance *spinner = named(list, spinner_name, 0);
	struct pc_menu_setting *setting = spinner ? pc_menu_setting_get(spinner->definition_tag_index) : NULL;
	short index;

	if (!setting)
		return 0;
	index = spinner->parameters.list.selected_index;
	return index >= 0 && index < setting->value_count ? atoi(setting->values[index]) : 0;
}

/* "port hdr calibration" (its list's, as it is drawn) */
static void hdr_calibration_update(struct widget_instance *list)
{
	struct widget_instance *row = list->focused_child;

	if (row && !strcmp(row->name, "op_hdr_peak_brightness"))
		hdr_calibration_pattern = HDR_CALIBRATION_PEAK;
	else if (row && !strcmp(row->name, "op_hdr_paper_white"))
		hdr_calibration_pattern = HDR_CALIBRATION_PAPER_WHITE;
	halo_hdr_calibration_show(hdr_calibration_pattern, setting_number_shown(list, "hdr_paper_white_spinner"),
		setting_number_shown(list, "hdr_peak_brightness_spinner"));
}

/* ---------- Change Color: the profile's colour, from a list of the
game's colours (more than its rows: it scrolls), by the Xbox's names for
its spinner's functions */

static struct
{
	/* the colour on the first row, and the colour chosen */
	short first;
	short color;
} color_list;

/* port: a Custom Edition map has not the port's string list: the game's 18 primary colours by name */
static wchar_t const *const color_names[COLOR_COUNT] =
{
	L"White", L"Black", L"Red", L"Blue", L"Gray", L"Yellow", L"Green", L"Pink", L"Purple",
	L"Cyan", L"Cobalt", L"Orange", L"Teal", L"Sage", L"Brown", L"Tan", L"Maroon", L"Salmon"
};

static void color_row_text(short row, wchar_t *text)
{
	string_get("pc\\main_menu\\settings_select\\player_setup\\player_profile_edit\\color_edit\\colors_list",
		(short)(color_list.first + row), text);
}

/* "color picker menu initialize": on the profile's colour */
static boolean color_list_initialize(struct widget_instance *list)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();

	if (!profile)
		return FALSE;
	color_list.color = (short)PIN(profile->primary_color_index, 0, COLOR_COUNT - 1);
	if (custom_edition_menu_widget(list) && list->name && !strcmp(list->name, "color_select_list"))
	{
		/* port: rows 1 to 9 hold the colours */
		color_list.first = (short)PIN(color_list.color - 4, 0, COLOR_COUNT - 9);
		focus_row(list, (short)(color_list.color - color_list.first + 1));
		return TRUE;
	}
	color_list.first = map_kind_first(color_list.color, COLOR_COUNT, menu_player_selection_rows());
	focus_row(list, (short)(color_list.color - color_list.first));
	return TRUE;
}

/* (ui_widget.c) whether the pointer moved the menus' focus last */
boolean ui_widget_port_pointer_focused(void);
boolean ui_widget_port_hover_focused(void);

/* Whether a list whose focus is on its first or last row moves on: when the
d-pad put it there. The pointer resting there would make it move every
frame; the wheel scrolls it instead. */
static boolean list_scrolls_at_end(void)
{
	return !ui_widget_port_pointer_focused();
}

/* a list of more items than its rows: the row chosen kept off its ends
while there are more past them, the list moving instead; the item chosen,
or NONE (its buttons) */
static short list_scroll(struct widget_instance *list, short *first, short count, short rows)
{
	short row = focused_row(list);

	if (row == rows - 1 && *first + rows < count && list_scrolls_at_end())
	{
		(*first)++;
		focus_row(list, --row);
	}
	else if (row == 0 && *first > 0 && list_scrolls_at_end())
	{
		(*first)--;
		focus_row(list, ++row);
	}
	return row == NONE || row >= rows ? NONE : (short)(*first + row);
}

static boolean color_list_initialize(struct widget_instance *list);
static boolean color_choose(void);
static void color_list_update(struct widget_instance *list);
static void hide_row_arrows(struct widget_instance *list);

void pc_menu_color_update(struct widget_instance *list)
{
	color_list_update(list);
	hide_row_arrows(list);
}

/* port: a Custom Edition map's colour screen is laid out as its map lists are: row 0 pages up, row 10 pages
down, rows 1 to 9 hold the colours (nine a page) */
#define COLOR_OWN_ROWS 9

/* the row clicked (ui_widget_event_handler_functions.c, Halo PC's 160): FALSE if it paged, TRUE if it is a colour */
static boolean color_row_click_paging(struct widget_instance *row);

boolean pc_menu_color_row_click(struct widget_instance *row)
{
	if (color_row_click_paging(row))
	{
		short color = (short)(color_list.first + sibling_index(row) - 1);

		if (color >= 0 && color < COLOR_COUNT)
		{
			color_list.color = color;
		}
		return TRUE;
	}
	return FALSE;
}

static boolean color_row_click_paging(struct widget_instance *row)
{
	if (!strcmp(row->name, "list_item_0"))
	{
		if (color_list.first > 0)
			ui_play_audio_feedback_sound(SOUND_CURSOR);
		color_list.first = (short)MAX(0, color_list.first - COLOR_OWN_ROWS);
	}
	else if (!strcmp(row->name, "list_item_10"))
	{
		if (color_list.first + COLOR_OWN_ROWS < COLOR_COUNT)
			ui_play_audio_feedback_sound(SOUND_CURSOR);
		color_list.first = (short)MIN(COLOR_COUNT - COLOR_OWN_ROWS, color_list.first + COLOR_OWN_ROWS);
	}
	else
		return TRUE;
	return FALSE;
}

/* port: a map's own list's scroll button (its first and last rows): shown always on its row, greyed when there
is nothing to scroll to, its picture's second frame (a guess) while the focus is on its row. Other rows hide it. */
static void scroll_button_set(struct widget_instance *row, char const *name, boolean shown, boolean enabled)
{
	struct widget_instance *button = named(row, name, 0);

	if (!button)
		return;
	button->visible = shown;
	button->alpha_modifier = enabled ? 1.0f : 0.5f;
	button->animation.current_frame_index = 0;
}

static void color_own_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct widget_instance *widget;
	struct widget_instance *row;
	short focused = focused_row(list);
	short index = 0;

	if (focused == COLOR_OWN_ROWS && color_list.first + COLOR_OWN_ROWS < COLOR_COUNT && list_scrolls_at_end())
	{
		color_list.first++;
		focus_row(list, --focused);
	}
	else if (focused == 1 && color_list.first > 0 && list_scrolls_at_end())
	{
		color_list.first--;
		focus_row(list, ++focused);
	}
	if ((widget = named(description, "awards_right_pic", 0)) != NULL)
		widget->animation.current_frame_index = color_list.color;
	if (focused >= 1 && focused <= COLOR_OWN_ROWS && !ui_widget_port_hover_focused())
		color_list.color = (short)(color_list.first + focused - 1);
	for (row = list->child; row; row = row->next, index++)
	{
		short color = (short)(color_list.first + index - 1);
		boolean is_color = index >= 1 && index <= COLOR_OWN_ROWS;

		if (strncmp(row->name, "list_item_", 10))
			break;
		row->visible = !is_color || color < COLOR_COUNT;
		if (is_color && color < COLOR_COUNT)
			text_set(named(row, "list_item_text", 0), color_names[color]);
		visible_set(named(row, "list_item_text", 0), is_color);
		visible_set(named(row, "list_item_arrows", 0), FALSE);
		scroll_button_set(row, "scroll_up_button", index == 0, color_list.first > 0);
		scroll_button_set(row, "scroll_down_button", index == COLOR_OWN_ROWS + 1,
			color_list.first + COLOR_OWN_ROWS < COLOR_COUNT);
		/* the bitmap shows only the colour the profile has (the third frame); passing the focus over a row
		changes its text's colour alone */
		if (row->animation.number_of_sprite_frames == 2)
			row->animation.current_frame_index =
				(is_color && color < COLOR_COUNT && color == color_list.color) ? 1 : 0;
	}
	if ((widget = named(description, "color_right_name", 0)) != NULL)
		widget->parameters.text_box.string_list_index = color_list.color;
	if ((widget = named(description, "color_right_pic", 0)) != NULL)
		widget->animation.current_frame_index = color_list.color;
	profile_name_show(description);
}

#include "custom_edition_menu_settings.inl"

/* "color picker update": the list scrolled on at its ends, the colour's
name and picture */
static void color_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	short color, rows;

	if (custom_edition_menu_widget(list) && list->name && !strcmp(list->name, "color_select_list"))
	{
		color_own_list_update(list);
		return;
	}
	rows = menu_player_selection_rows();
	color = list_scroll(list, &color_list.first, COLOR_COUNT, rows);
	if (color != NONE)
		color_list.color = color;
	rows_update(list, rows, color_row_text);
	visible_set(named(description, "color_right_item", 0), FALSE);
	profile_name_show(description);
}

/* "color picker select color" */
static boolean color_choose(void)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();

	if (!profile)
		return FALSE;
	profile->primary_color_index = color_list.color;
	return TRUE;
}

/* ---------- Edit Profile Settings: its picture of Gamepad Setup, the
profile's button settings as the Xbox's Controller Setup shows them */

/* the picture's frames (the bitmap's: tools/port_settings.py's
BITMAP_FRAMES): Gamepad Setup's row's, as the list numbers its rows
(player_profile_edit_select_menu_update_extended_description), and after
the PC version's nine the Xbox's five of the button settings */
#define PROFILE_GAMEPAD_FRAME 2
#define PROFILE_FIRST_LAYOUT_FRAME 9
#define PROFILE_LAYOUT_FRAMES (_button_preset_swap_b_and_right_thumb + 1)

/* "port gamepad layout preview" (the picture's own): on Gamepad Setup's
row, the edited profile's button settings; the port's own (Bumper Jumper),
of which the Xbox has no picture, keeps the row's */
static void profile_gamepad_layout(struct widget_instance *picture)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();
	short frame = picture->animation.current_frame_index;

	if (frame == PROFILE_GAMEPAD_FRAME ||
		(frame >= PROFILE_FIRST_LAYOUT_FRAME && frame < PROFILE_FIRST_LAYOUT_FRAME + PROFILE_LAYOUT_FRAMES))
	{
		byte preset = profile ? profile->controller_settings.button_preset : (byte)_button_preset_standard;

		picture->animation.current_frame_index = preset < PROFILE_LAYOUT_FRAMES ?
			(short)(PROFILE_FIRST_LAYOUT_FRAME + preset) : PROFILE_GAMEPAD_FRAME;
	}
}

/* ---------- Profiles: the player profiles, and a row to make one (as the
PC version's list has them, but by the Xbox's names for its spinner's
functions); choosing one makes it player 1's, the profile the campaign and
Settings use; deleting one asks first */

#define PROFILE_DEFAULT_BIT 0x40000000UL

static struct
{
	long indices[MAXIMUM_PROFILES];
	struct player_profile profiles[MAXIMUM_PROFILES];
	/* the profiles; the row after them makes a new one */
	short count;
	short first;
	short chosen;
	long to_delete;
} profile_list;

/* the profiles, read again when they are not those read last */
static void profile_list_read(boolean always)
{
	long indices[MAXIMUM_PROFILES];
	word count = MAXIMUM_PROFILES;
	short index, valid = 0;

	player_profiles_enumerate_available_to_local_player_index(NONE, &count, indices, FALSE);
	for (index = 0; index < (short)count; index++)
	{
		if ((unsigned long)indices[index] & PROFILE_VALID_BIT)
			indices[valid++] = indices[index];
	}
	if (!always && valid == profile_list.count &&
		!memcmp(indices, profile_list.indices, valid * sizeof(indices[0])))
	{
		return;
	}
	profile_list.count = 0;
	for (index = 0; index < valid; index++)
	{
		if (player_profile_get(indices[index], &profile_list.profiles[profile_list.count]))
			profile_list.indices[profile_list.count++] = indices[index];
	}
	profile_list.chosen = (short)PIN(profile_list.chosen, 0, profile_list.count);
}

/* every empty slot on the first Xbox page can create a profile */
static short profile_item_count(void)
{
	short count = profile_list.count + 1;

	return menu_xbox_selection() ? MAX(count, XBOX_SELECTION_CARDS) : count;
}

static void profile_list_focus(struct widget_instance *list)
{
	profile_list.first = map_kind_first(profile_list.chosen, profile_item_count(), menu_player_selection_rows());
	focus_row(list, (short)(profile_list.chosen - profile_list.first));
}

/* "player profile list initialize": on player 1's profile */
static boolean profile_list_initialize(struct widget_instance *list)
{
	long active = player_ui_get_active_player_profile_index(0);
	short index;

	profile_list_read(TRUE);
	if (active == NONE)
		active = player_ui_get_player1_last_used_profile_index();
	profile_list.chosen = 0;
	for (index = 0; index < profile_list.count; index++)
	{
		if (profile_list.indices[index] == active)
			profile_list.chosen = index;
	}
	profile_list_focus(list);
	return TRUE;
}

static void profile_row_text(short row, wchar_t *text)
{
	short item = (short)(profile_list.first + row);

	if (item < profile_list.count)
	{
		ustrncpy(text, profile_list.profiles[item].player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
		text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
	}
	else
	{
		string_get("pc\\main_menu\\player_profiles_select\\profile_description_labels", 4, text);
	}
}

static void visible_set(struct widget_instance *widget, boolean visible)
{
	if (widget)
		widget->visible = visible;
}

static void profile_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	short item, count, rows = menu_player_selection_rows();

	profile_list_read(FALSE);
	count = profile_item_count();
	rows = MIN(rows, count);
	/* (deleting from the last page can remove the focused row) */
	profile_list.first = MIN(profile_list.first, count - rows);
	if (focused_row(list) >= rows)
		focus_row(list, rows - 1);
	item = list_scroll(list, &profile_list.first, count, rows);
	if (item != NONE)
		profile_list.chosen = item;
	rows_update(list, rows, profile_row_text);
	if (menu_xbox_selection() && list->parent && !strcmp(list->parent->name, "player_profile_manager_screen"))
		visible_set(named(list, "profile_manager_button_delete", 0), FALSE);
	visible_set(named(description, "player_profile_right_item", 0), FALSE);
	profile_name_show(description);
}

/* "profile manager select": the profile chosen made player 1's (and the
one used last); FALSE for the row that makes one (its handler then asks) */
static boolean profile_choose(short controller)
{
	struct player_profile profile;

	if (profile_list.chosen >= profile_list.count ||
		!player_profile_get(profile_list.indices[profile_list.chosen], &profile))
	{
		return FALSE;
	}
	player_ui_set_active_player_profile(0, profile_list.indices[profile_list.chosen], &profile);
	player_ui_set_single_player_local_player_controller(0, controller);
	player_ui_remember_player1_profile(TRUE);
	return TRUE;
}

/* "request del player profile" (before its question) */
static boolean profile_delete_request(void)
{
	if (profile_list.chosen >= profile_list.count)
		return campaign_fail();
	profile_list.to_delete = profile_list.indices[profile_list.chosen];
	return TRUE;
}

/* "final del player profile" (its OK): deleted, and if it was player 1's,
the first left is */
static boolean profile_delete(void)
{
	long index = profile_list.to_delete;
	boolean active = index == player_ui_get_active_player_profile_index(0);

	profile_list.to_delete = NONE;
	if (index == NONE || ((unsigned long)index & PROFILE_DEFAULT_BIT))
		return campaign_fail();
	player_profile_delete(index);
	profile_list_read(TRUE);
	if (active)
	{
		struct player_profile profile;

		if (profile_list.count && player_profile_get(profile_list.indices[0], &profile))
		{
			player_ui_set_active_player_profile(0, profile_list.indices[0], &profile);
			player_ui_remember_player1_profile(TRUE);
		}
		else
		{
			memset(&profile, 0, sizeof(profile));
			player_ui_set_active_player_profile(0, NONE, &profile);
		}
	}
	return TRUE;
}

/* ---------- Co-op: the campaign for two players on this machine, in split
screen (the Xbox's Cooperative Play, which the PC version has not):
Multiplayer's CO-OP CAMPAIGN ("port coop begin"), player 2's profile, chosen
with player 2's controller ("port coop player 2"), then New Game's levels
(those either has reached) and difficulty, with either player's controller
(ui_widget.c, widget_takes_events_of_controller). The main menu and
Multiplayer go back to one player (main_menu_initialize,
multiplayer_type_menu_initialize).
With one gamepad, it is player 2's (pc_menu_split_players) */

/* "port coop begin": two players, player 1 on its profile (campaign_profile)
and the controller that chose co-op */
static boolean coop_begin(short controller)
{
	struct player_profile profile;

	player_spawn_count = 1;
	player_ui_reset_single_player_local_player_controllers();
	if (!campaign_profile(controller, &profile))
		return campaign_fail();
	player_spawn_count = 2;
	return TRUE;
}

/* "port coop player 2 list initialize": on player 2's profile, else the first
that is not player 1's */
static boolean coop_player2_list_initialize(struct widget_instance *list)
{
	long player1 = player_ui_get_active_player_profile_index(0);
	long player2 = player_ui_get_active_player_profile_index(1);
	short index;

	profile_list_read(TRUE);
	profile_list.chosen = 0;
	for (index = profile_list.count - 1; index >= 0; index--)
	{
		if (profile_list.indices[index] != player1)
			profile_list.chosen = index;
	}
	for (index = 0; index < profile_list.count && player2 != NONE; index++)
	{
		if (profile_list.indices[index] == player2)
			profile_list.chosen = index;
	}
	profile_list_focus(list);
	return TRUE;
}

/* "port coop player 2": the profile chosen made player 2's, on the controller
that chose it, which must not be player 1's */
static boolean coop_player2_choose(short controller)
{
	struct player_profile profile;

	if (player_spawn_count < 2 || profile_list.chosen >= profile_list.count ||
		!player_profile_get(profile_list.indices[profile_list.chosen], &profile))
	{
		return campaign_fail();
	}
	if (controller == player_ui_get_single_player_local_player_controller(0))
	{
		display_error_text_deferred(L"Player 2 chooses their\r\nprofile with their own\r\ncontroller.",
			NONE);
		return campaign_fail();
	}
	player_ui_set_single_player_local_player_controller(1, controller);
	player_ui_set_active_player_profile(1, profile_list.indices[profile_list.chosen], &profile);
	return TRUE;
}

/* ---------- Controls Setup: the keyboard and mouse's controls
(port/linux/include/halo_keyboard.h), shown a group at a time, two
bindings each */

#define CONTROL_BINDINGS 2
#define CONTROL_ROWS 7
#define CONTROL_NAME_LENGTH 32

static struct
{
	char const *setting;
	wchar_t const *label;
	short group;
} const controls[] =
{
	{ "controls.move_forward", L"MOVE FORWARD", 0 },
	{ "controls.move_backward", L"MOVE BACKWARD", 0 },
	{ "controls.strafe_left", L"STRAFE LEFT", 0 },
	{ "controls.strafe_right", L"STRAFE RIGHT", 0 },
	{ "controls.jump", L"JUMP", 0 },
	{ "controls.crouch", L"CROUCH", 0 },
	{ "controls.fire", L"FIRE", 1 },
	{ "controls.throw_grenade", L"THROW GRENADE", 1 },
	{ "controls.melee", L"MELEE", 1 },
	{ "controls.reload", L"RELOAD", 1 },
	{ "controls.zoom", L"ZOOM", 1 },
	{ "controls.switch_weapon", L"SWITCH WEAPON", 1 },
	{ "controls.switch_grenade", L"SWITCH GRENADE", 1 },
	{ "controls.action", L"ACTION", 2 },
	{ "controls.flashlight", L"FLASHLIGHT", 2 },
	{ "controls.scoreboard", L"SHOW SCORES", 2 },
	{ "controls.pause", L"PAUSE MENU", 2 },
	{ "controls.screenshot", L"SCREENSHOT", 2 },
	{ "controls.teammate_names", L"TEAMMATE NAMES", 2 },
	{ "controls.push_to_talk", L"PUSH TO TALK", 3 },
	{ "controls.chat", L"CHAT", 3 },
	{ "controls.team_chat", L"TEAM CHAT", 3 },
	{ "controls.vote_yes", L"VOTE YES", 3 },
	{ "controls.vote_no", L"VOTE NO", 3 },
};

static struct
{
	/* the bindings shown, until OK writes them */
	char bindings[NUMBEROF(controls)][CONTROL_BINDINGS][CONTROL_NAME_LENGTH];
	/* the binding left and right choose, and the one being set */
	short slot;
	short capturing_control;
	short capturing_slot;
} controls_screen = { { { { 0 } } }, 0, NONE, 0 };

/* a setting's bindings ("Left Ctrl, C") into the control's */
static void control_bindings_read(short control, char const *text)
{
	short slot;

	for (slot = 0; slot < CONTROL_BINDINGS; slot++)
	{
		char *binding = controls_screen.bindings[control][slot];
		unsigned int length;

		while (*text == ' ' || *text == ',')
			text++;
		length = (unsigned int)strcspn(text, ",");
		if (length >= CONTROL_NAME_LENGTH)
			length = CONTROL_NAME_LENGTH - 1;
		memcpy(binding, text, length);
		binding[length] = 0;
		while (length && binding[length - 1] == ' ')
			binding[--length] = 0;
		text += strcspn(text, ",");
	}
}

static void control_bindings_text(short control, char *text, unsigned int size)
{
	char const *first = controls_screen.bindings[control][0];
	char const *second = controls_screen.bindings[control][1];

	snprintf(text, size, "%s%s%s", *first ? first : second, *first && *second ? ", " : "", *first ? second : "");
}

/* "controls screen init" (and "controls screen defaults": the defaults) */
static boolean controls_load(boolean defaults)
{
	short control;

	for (control = 0; control < NUMBEROF(controls); control++)
	{
		char text[128];

		if (defaults)
			config_default(controls[control].setting, text, sizeof(text));
		else
			snprintf(text, sizeof(text), "%s", config_string(controls[control].setting));
		control_bindings_read(control, text);
	}
	controls_screen.capturing_control = NONE;
	return TRUE;
}

/* "controls screen change set" (OK) */
static boolean controls_save(void)
{
	short control;
	boolean result = TRUE;

	for (control = 0; control < NUMBEROF(controls); control++)
	{
		char text[128];

		control_bindings_text(control, text, sizeof(text));
		if (strcmp(text, config_string(controls[control].setting)))
		{
			if (config_write(controls[control].setting, text))
				platform_log("menus: %s = %s", controls[control].setting, text);
			else
				result = FALSE;
		}
	}
	return result;
}

static struct widget_instance *control_row(struct widget_instance *widget)
{
	for (; widget; widget = widget->parent)
	{
		if (!strncmp(widget->name, "op_command_", 11))
			return widget;
	}
	return NULL;
}

/* the control on the row (op_command_<n>) in the group shown, else NONE */
static short control_of_row(struct widget_instance *row, short group)
{
	short wanted = row ? (short)(atoi(row->name + 11) - 1) : NONE;
	short control;

	for (control = 0; control < NUMBEROF(controls) && wanted >= 0; control++)
	{
		if (controls[control].group == group && wanted-- == 0)
			return control;
	}
	return NONE;
}

static short controls_group(struct widget_instance *screen)
{
	struct widget_instance *spinner = named(screen, "group_spinner", 0);

	/* port: a Custom Edition map's controls screen has its command groups'
	spinner beside the "command_group_label" of its second row */
	if (!spinner && custom_edition_menu_widget(screen))
	{
		struct widget_instance *label = named(screen, "command_group_label", 0);

		if (label && label->parent)
		{
			spinner = label->parent->child;
			/* (2 is a spinner list: the type's name is not visible here) */
			while (spinner && spinner->type != 2)
				spinner = spinner->next;
		}
	}
	return spinner ? spinner->parameters.list.selected_index : 0;
}

/* "controls begin binding" (A on a row): the next key or button pressed */
static boolean control_capture_begin(struct widget_instance *widget)
{
	short control = control_of_row(control_row(widget), controls_group(screen_of(widget)));

	if (control == NONE)
		return FALSE;
	controls_screen.capturing_control = control;
	controls_screen.capturing_slot = controls_screen.slot;
	platform_binding_capture_begin();
	return TRUE;
}

/* the key or button taken (then bound to no other control), or cleared */
static void control_capture_poll(void)
{
	short control = controls_screen.capturing_control;
	short slot = controls_screen.capturing_slot;
	int input = -1;
	int result;

	if (control == NONE || !(result = platform_binding_capture_poll(&input)))
		return;
	controls_screen.capturing_control = NONE;
	if (result == 1)
	{
		char name[CONTROL_NAME_LENGTH];
		short other, other_slot;

		halo_input_name(input, name, sizeof(name));
		if (!*name)
			return;
		for (other = 0; other < NUMBEROF(controls); other++)
		{
			for (other_slot = 0; other_slot < CONTROL_BINDINGS; other_slot++)
			{
				if (!_stricmp(controls_screen.bindings[other][other_slot], name))
					controls_screen.bindings[other][other_slot][0] = 0;
			}
		}
		snprintf(controls_screen.bindings[control][slot], CONTROL_NAME_LENGTH, "%s", name);
	}
	else if (result == 2)
	{
		controls_screen.bindings[control][slot][0] = 0;
	}
}

/* "controls back handler" (B, Back): the key being set is left as it was,
else the screen is left */
static boolean controls_back(struct widget_instance *widget, boolean *widget_deleted)
{
	if (controls_screen.capturing_control != NONE)
	{
		controls_screen.capturing_control = NONE;
		platform_binding_capture_cancel();
		ui_play_audio_feedback_sound(SOUND_BACK);
		return TRUE;
	}
	ui_play_audio_feedback_sound(SOUND_BACK);
	ui_widget_port_go_back(widget);
	*widget_deleted = TRUE;
	return TRUE;
}

/* port: the string of a map's own action label (its list, in the map's
tag) for each of controls[], in order; NONE where it has none */
static short const control_label_strings[] =
{
	1, 2, 3, 4, 16, 17, 9, 10, 14, 13, 19, 12, 11, 20, 18, 26, 0x7000, 27, 0x7003, 23, 23, 24, 0x7001, 0x7002
};

/* "controls update menu": the group's rows, their bindings (the one left
and right choose marked on the row chosen), and the help */
static void controls_update(struct widget_instance *list)
{
	short group = controls_group(list);
	struct widget_instance *row;
	struct widget_instance *focused_row = control_row(list->focused_child);

	control_capture_poll();
	for (row = list->child; row; row = row->next)
	{
		short control = control_of_row(row, group);
		short slot;
		struct widget_instance *label;

		if (strncmp(row->name, "op_command_", 11))
			continue;
		row->visible = control != NONE;
		if (control == NONE)
		{
			if (row == focused_row)
				focus_row(list, 0);
			continue;
		}
		label = named(row, "command_label", 0);
		if (label)
			text_set(label, controls[control].label);
		else if (custom_edition_menu_widget(list))
		{
			/* port: a map's own label draws from its string list */
			label = named(row, "command_1_label", 0);
			if (label)
				label->parameters.text_box.string_list_index =
					control < (short)NUMBEROF(control_label_strings) ? control_label_strings[control] : NONE;
		}
		for (slot = 0; slot < CONTROL_BINDINGS; slot++)
		{
			char const *binding = controls_screen.bindings[control][slot];
			wchar_t text[ROW_TEXT_LENGTH];
			char name[CONTROL_NAME_LENGTH];
			char shown[64];
			short index;
			struct widget_instance *field;

			/* (the key as the keyboard's layout labels it: xinput_sdl.c) */
			if (*binding)
				halo_input_shown_name(binding, name, sizeof(name));
			else
				snprintf(name, sizeof(name), "%s", "-");
			if (controls_screen.capturing_control == control && controls_screen.capturing_slot == slot)
				snprintf(shown, sizeof(shown), "%s", "PRESS A KEY");
			else if (row == focused_row && controls_screen.slot == slot)
				snprintf(shown, sizeof(shown), "> %s <", name);
			else
				snprintf(shown, sizeof(shown), "%s", name);
			for (index = 0; shown[index] && index < ROW_TEXT_LENGTH - 1; index++)
				text[index] = (wchar_t)(unsigned char)shown[index];
			text[index] = 0;
			field = named(row, "command_binding", slot);
			if (!field && custom_edition_menu_widget(list))
				field = named(row, "command_mk_button_text", slot);
			if (field)
				text_set(field, text);
		}
	}
	if (list->parameters.list.extended_description)
	{
		list->parameters.list.extended_description->parameters.text_box.string_list_index =
			controls_screen.capturing_control != NONE ? 2 : focused_row ? 1 : 0;
	}
}

/* the map's controls screen uses its own action labels */
void pc_menu_controls_update(struct widget_instance *list)
{
	controls_update(list);
}

#include "controller_remap_menu.inl"

/* ---------- Mods: the one loaded last plays over the others and comes first.
The list owns edits and focus. menu_mods.c draws the visible rows and cards. */

#define MOD_DETAILS_LENGTH 1024
/* (from the shadow of each box's last character) */
#define MOD_TEXT_MARGIN 8

/* the original text measurements are still used by Steam Workshop */
enum
{
	_mod_details_name,
	_mod_details_text,
	_mod_row_name,
	NUMBER_OF_MOD_TEXT_BOXES
};

/* the text boxes' names, and as many characters as fit across each until
it has been drawn, and its font is known */
static char const *const mod_text_box_names[NUMBER_OF_MOD_TEXT_BOXES] = { "mod_details_name", "mod_details_text",
	"mod_name" };
static short const mod_text_box_characters[NUMBER_OF_MOD_TEXT_BOXES] = { 17, 30, 24 };

/* (mods.c) */
void mods_apply(void);

static struct
{
	/* the place on the list (0 the top: the mod loaded last) of the first
	row, and of the mod chosen last (MOVE UP and MOVE DOWN's, which take the
	focus from the rows) */
	short first;
	short chosen;
	/* the text boxes' fonts and widths as they were last drawn
	(menu_functions_text_box_drawn), which their lines are measured in;
	NONE before then */
	long fonts[NUMBER_OF_MOD_TEXT_BOXES];
	short widths[NUMBER_OF_MOD_TEXT_BOXES];
} mods_screen;

/* the row (op_mod_<n>) a widget is or is in, else NULL */
static struct widget_instance *mod_row(struct widget_instance *widget)
{
	for (; widget; widget = widget->parent)
	{
		if (!strncmp(widget->name, "op_mod_", 7))
			return widget;
	}
	return NULL;
}

/* the place on the list of the mod on a row, else NONE */
static short mod_row_place(struct widget_instance *row)
{
	short place = row ? (short)(mods_screen.first + atoi(row->name + 7) - 1) : NONE;

	return place >= 0 && place < port_mods_count() ? place : NONE;
}

/* the mod at a place on the list (its place in the load order counted from
the end), else NONE */
static long mod_at_place(short place)
{
	long count = port_mods_count();

	return place >= 0 && place < count ? port_mods_at(count - 1 - place) : NONE;
}

/* UTF-8 text (mod.toml's) as the menus' (a line break the game's \r\n; a
character the menus' UTF-16 cannot hold, or a broken one, a ?) */
void mods_wide_text(char const *text, wchar_t *wide, short length)
{
	short index = 0;

	while (*text && index < length - 2)
	{
		unsigned char first = (unsigned char)*text++;
		unsigned long character = first;
		short following = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;

		if (first >= 0x80)
		{
			character = first & (0x3F >> following);
			for (; following > 0 && ((unsigned char)*text & 0xC0) == 0x80; following--)
				character = (character << 6) | ((unsigned char)*text++ & 0x3F);
			if (following || first < 0xC0 || character > 0xFFFF)
				character = '?';
		}
		if (character == '\n')
			wide[index++] = '\r';
		wide[index++] = (wchar_t)character;
	}
	wide[index] = 0;
}

/* the start of the UTF-8 character before `at` in text */
static size_t mods_character_before(char const *text, size_t at)
{
	if (at > 0)
		at--;
	while (at > 0 && ((unsigned char)text[at] & 0xC0) == 0x80)
		at--;
	return at;
}

/* whether `count` bytes of text fit across a text box (box): measured in
its font, from its left as it is drawn (leading spaces and all), else
counted */
static boolean mods_text_fits(short box, char const *text, size_t count)
{
	static real_argb_color const white = { 1.0f, 1.0f, 1.0f, 1.0f };
	char part[MOD_DETAILS_LENGTH];
	wchar_t wide[MOD_DETAILS_LENGTH];
	rectangle2d bounds;
	rectangle2d text_bounds;
	rectangle2d cursor;

	if (!count)
		return TRUE;
	if (mods_screen.fonts[box] == NONE)
		return count <= (size_t)mod_text_box_characters[box];
	if (count >= sizeof(part))
		return FALSE;
	memcpy(part, text, count);
	part[count] = 0;
	mods_wide_text(part, wide, NUMBEROF(wide));
	bounds.x0 = 0;
	bounds.y0 = 0;
	bounds.x1 = 0x3FFF;
	bounds.y1 = 480;
	draw_string_set_draw_mode(mods_screen.fonts[box], NONE, 0, 0, &white);
	draw_unicode_string_compute_bounds(&bounds, wide, &text_bounds, &cursor);
	return MAX(text_bounds.x1, cursor.x0) - bounds.x0 <= mods_screen.widths[box] - MOD_TEXT_MARGIN;
}

/* `count` bytes of text, as much of them as fits across a text box (box)
with "..." after it, into `shortened` */
static void mods_text_shorten(short box, char const *text, size_t count, char *shortened, size_t size)
{
	size_t kept = count;

	for (;;)
	{
		snprintf(shortened, size, "%.*s...", (int)kept, text);
		if (!kept || mods_text_fits(box, shortened, strlen(shortened)))
			return;
		kept = mods_character_before(text, kept);
	}
}

/* text, after what `wrapped` holds, in lines that fit across a text box
(box), broken at spaces and at its own line breaks (word by word: a word
too long for a line broken where it fits); `lines` lines in all at most,
the last cut short with "..." when there is more: how many it holds now */
static short mods_wrap(char const *text, char *wrapped, size_t size, short box, short lines, short line)
{
	size_t length = strlen(wrapped);

	while (line < lines && *text)
	{
		char const *end = strchr(text, '\n');
		size_t count = end ? (size_t)(end - text) : strlen(text);
		size_t cut = 0;
		boolean more;

		for (;;)
		{
			size_t next = cut;

			while (next < count && text[next] == ' ')
				next++;
			while (next < count && text[next] != ' ')
				next++;
			if (next == cut || !mods_text_fits(box, text, next))
				break;
			cut = next;
		}
		if (!cut && count)
		{
			for (cut = 0; cut < count && text[cut] == ' '; cut++)
			{
			}
			while (cut < count && text[cut] != ' ')
				cut++;
			while (cut > 1 && !mods_text_fits(box, text, cut))
				cut = mods_character_before(text, cut);
			if (!cut)
				cut = 1;
		}
		more = cut < count || (text[count] == '\n' && text[count + 1]);
		if (line == lines - 1 && more)
		{
			char shortened[MOD_DETAILS_LENGTH];

			mods_text_shorten(box, text, cut, shortened, sizeof(shortened));
			snprintf(wrapped + length, size - length, "%s%s", length ? "\n" : "", shortened);
			return lines;
		}
		snprintf(wrapped + length, size - length, "%s%.*s", length ? "\n" : "", (int)cut, text);
		length = strlen(wrapped);
		line++;
		text += cut;
		while (*text == ' ')
			text++;
		if (*text == '\n')
			text++;
	}
	return line;
}

static boolean community_download_screen(struct widget_instance *screen)
{
	return screen && screen->name && !strcmp(screen->name, "community_download") &&
		pc_menu_tag(screen->definition_tag_index);
}

/* These screens draw the buttons that also supply their pointer targets. */
boolean pc_menu_mods_buttons(struct widget_instance *screen)
{
	return pc_menu_mods_active(screen) || community_download_screen(screen);
}

boolean pc_menu_mods_active(struct widget_instance *screen)
{
	return screen && screen->name && !strcmp(screen->name, "mods_screen") && pc_menu_tag(screen->definition_tag_index);
}

/* "port mods init" (the list's created), and "port mods close" (its
deleted: what OK has not kept is forgotten) */
static boolean mods_screen_reset(void)
{
	short index;

	menu_mods_reset();
	port_mods_revert();
	mods_screen.first = 0;
	mods_screen.chosen = 0;
	for (index = 0; index < NUMBER_OF_MOD_TEXT_BOXES; index++)
	{
		mods_screen.fonts[index] = NONE;
		mods_screen.widths[index] = 0;
	}
	return TRUE;
}

/* "port mods toggle" (A on a row; a mod that cannot be played stays as it
is, so that it is still off when it can be) */
static boolean mods_toggle(struct widget_instance *widget)
{
	short place = mod_row_place(mod_row(widget));
	long mod = mod_at_place(place);
	int status;

	if (place == NONE)
		return FALSE;
	status = port_mods_status(mod, NULL, 0);
	if (!port_mods_on(mod) && status == _port_mod_incompatible)
		menu_mods_conflict(mod);
	else if (status != _port_mod_unplayable)
		port_mods_turn(mod, !port_mods_on(mod));
	return TRUE;
}

/* "port mods move up" and "port mods move down" (left and right on a row,
and the buttons): the mod of the row, else the one chosen last, moved one
place on the list (up: later in the load order, over one more mod); the
focus follows it on its row */
static boolean mods_move(struct widget_instance *widget, short places)
{
	struct widget_instance *row = mod_row(widget);
	short count = (short)port_mods_count();
	short place = row ? mod_row_place(row) : mods_screen.chosen;
	short moved;

	/* (no mods: nothing to move) */
	if (!count)
		return TRUE;
	if (place == NONE || place >= count)
		return FALSE;
	moved = (short)(count - 1 - port_mods_move(count - 1 - place, -places));
	mods_screen.chosen = moved;
	mods_screen.first = selection_first_visible(mods_screen.first, moved, count, menu_mods_rows());
	if (row && row->parent)
		focus_row(row->parent, (short)(moved - mods_screen.first));
	return TRUE;
}

/* The list owns focus even when the selected mod has scrolled.
The buttons keep the last mod chosen while the player reorders it. */
static void mods_update(struct widget_instance *list)
{
	struct widget_instance *row;
	short rows = menu_mods_rows();
	short count = (short)port_mods_count();
	short place = mod_row_place(mod_row(list->focused_child));
	short index = 0;

	mods_screen.chosen = count ? (short)PIN(mods_screen.chosen, 0, count - 1) : 0;
	mods_screen.first = (short)PIN(mods_screen.first, 0, MAX(0, count - rows));
	if (place != NONE && place < mods_screen.first + rows)
		mods_screen.chosen = place;
	for (row = list->child; row; row = row->next)
	{
		if (!strncmp(row->name, "op_mod_", 7))
		{
			row->visible = index < rows && mods_screen.first + index < count;
			index++;
		}
	}
	if (!list->focused_child || !list->focused_child->visible ||
		(count && menu_xbox_selection() && !mod_row(list->focused_child)))
		focus_row(list, count ? (short)(mods_screen.chosen - mods_screen.first) : NONE);
}

static void mods_draw(struct widget_instance *list, point2d offset)
{
	struct mods_view view = { 0 };
	struct widget_instance *row, *bar = named(list, "button_bar", 0);
	short index = 0;

	view.first = mods_screen.first;
	view.chosen = mods_screen.chosen;
	view.count = (short)port_mods_count();
	view.focused_button = NONE;
	for (row = list->child; row && index < MOD_ROWS; row = row->next)
		if (!strncmp(row->name, "op_mod_", 7))
			view.rows[index++] = row;
	index = 0;
	for (row = bar ? bar->child : NULL; row && index < NUMBEROF(view.buttons); row = row->next)
	{
		if (list->focused_child == bar && bar->focused_child == row)
			view.focused_button = index;
		view.buttons[index++] = row;
	}
	menu_mods_draw(list, offset, controller_of(list), &view);
}

/* Page arrows wrap between groups. Wheel and stick movement keep the
chosen mod visible, and the PC list can still tab down to its buttons. */
static boolean mods_scroll(struct widget_instance *screen, long delta, boolean page, boolean wheel)
{
	struct widget_instance *list = named(screen, "mods_list", 0);
	short count = (short)port_mods_count();
	short rows = menu_mods_rows();
	long next = mods_screen.chosen + delta;
	boolean wrap;

	if (menu_mods_community() || menu_mods_details() || !list)
		return TRUE;
	/* Controller shortcuts leave A on the chosen mod at both ends of the list. */
	wrap = menu_xbox_selection() || menu_controller_navigation(controller_of(list));
	if (!count || (!wheel && !page && !mod_row(list->focused_child) && !wrap))
		return wheel || page;
	if (page)
	{
		next = (mods_screen.chosen / rows + delta) * rows;
		next = next < 0 ? (count - 1) / rows * rows : next >= count ? 0 : next;
		mods_screen.first = (short)MIN(next, MAX(0, count - rows));
	}
	else if (!wheel && (next < 0 || next >= count))
	{
		if (!wrap)
			return FALSE;
		next = next < 0 ? count - 1 : 0;
	}
	mods_screen.chosen = (short)PIN(next, 0, count - 1);
	mods_screen.first = selection_first_visible(mods_screen.first, mods_screen.chosen, count, rows);
	focus_row(list, (short)(mods_screen.chosen - mods_screen.first));
	ui_play_audio_feedback_sound(SOUND_CURSOR);
	return TRUE;
}

static boolean mods_direction(struct widget_instance *screen, short button)
{
	switch (button)
	{
	case _gamepad_binary_button_dpad_up:
	case _gamepad_binary_button_dpad_down:
		return mods_scroll(screen, button == _gamepad_binary_button_dpad_up ? -1 : 1, FALSE, FALSE);
	case _gamepad_binary_button_dpad_left:
	case _gamepad_binary_button_dpad_right:
		return menu_xbox_selection() &&
			mods_scroll(screen, button == _gamepad_binary_button_dpad_left ? -1 : 1, FALSE, FALSE);
	case _gamepad_analog_button_left_trigger:
	case _gamepad_analog_button_right_trigger:
	{
		struct widget_instance *list = named(screen, "mods_list", 0);

		return mods_move(list ? list->focused_child : NULL, button == _gamepad_analog_button_left_trigger ? -1 : 1);
	}
	}
	return FALSE;
}

/* "port mods save" (OK): kept, and played at once (port_mods_save keeps
what it cannot write until the game quits) */
static boolean mods_save(void)
{
	port_mods_save();
	mods_apply();
	return TRUE;
}

/* ---------- Multiplayer (port/assets/menus' PLAN: Create Game > Internet
or LAN; Join Game > Server Browser (blank, for now), LAN, Direct Link): the
Xbox's networking, run by the engine's port entry points
(ui_widget_event_handler_functions.c) on our lists */

#define MAXIMUM_ADVERTISED_GAMES 9
#define GAMETYPE_ROWS 10
#define MAXIMUM_GAMETYPES 100
#define GAMETYPE_DESCRIPTION_LENGTH 192
#define TEXT_FIELD_LENGTH 128
#define PLAYLIST_READ_ONLY_BIT 0x40000000UL
/* (a key stroke's modifier, as input_xbox.c has them: shift, control) */
#define KEY_MODIFIER_CONTROL_BIT 1
#define LOBBY_NAME "pc\\main_menu\\multiplayer_type_select\\lobby\\lobby_screen"
#define PREVIEW_NAME "pc\\main_menu\\multiplayer_type_select\\lobby\\preview_screen"
/* the server browser's password screen (tools/port_settings.py), and the
longest password */
#define PASSWORD_NAME "pc\\main_menu\\multiplayer_type_select\\join_game\\password\\password_screen"
#define LAN_DIRECT_NAME "pc\\main_menu\\multiplayer_type_select\\join_game\\lan_direct_screen"
#define PASSWORD_LENGTH 32

enum
{
	_multiplayer_mode_server_browser,
	_multiplayer_mode_lan,
	_multiplayer_mode_direct_link,
	_multiplayer_mode_host_internet,
	_multiplayer_mode_host_lan,
	_multiplayer_mode_split_screen,
};

enum
{
	_client_state_searching,
	_client_state_joining,
	_client_state_pregame,
	_client_state_ingame,
	_client_state_postgame,
};

/* a game the client found, as network_client_manager.c has it */
struct advertised_game
{
	byte key_id[8];
	byte key[16];
	/* XNADDR: size, flags, abEnet (the port's machine identifier), ina */
	byte xnaddr[12];
	byte nonce[8];
	unsigned long update_time;
	wchar_t game_name[16];
	long map_version;
	char map_name[0x80];
	short engine_type;
	word machine_count;
	word player_count;
	short maximum_player_count;
	short unknown100;
	short platform;
	boolean open;
	boolean valid;
	boolean has_teams;
	boolean oddball_variant;
};

typedef char verify_advertised_game_platform_offset[offsetof(struct advertised_game, platform) == 0xDE ? 1 : -1];
typedef char verify_advertised_game_open_offset[offsetof(struct advertised_game, open) == 0xE0 ? 1 : -1];

/* the engine's (port) */
short ui_widget_port_multiplayer_maps(char const *const **names, short *last_used);
boolean ui_widget_port_multiplayer_map_choose(short level_index);
boolean ui_widget_port_cooperative_level_choose(char const *map_name, short difficulty);
short ui_widget_port_gametypes(long *indices, short maximum, short *last_used);
boolean ui_widget_port_gametype_choose(long profile_index);
boolean ui_widget_port_host(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted,
	boolean split_screen);
boolean ui_widget_port_browse(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
boolean ui_widget_port_open(struct widget_instance *widget, char const *name, boolean *widget_deleted);
boolean network_game_client_advertised_game_in_progress(void *client, struct advertised_game *game);
byte network_game_client_advertised_game_kind(void *client, struct advertised_game *game);
boolean network_game_client_advertised_game_dedicated(void *client, struct advertised_game *game);
boolean network_game_client_joined_dedicated(void);
void network_game_client_tell_version(unsigned int theirs, boolean distributed);
boolean ui_widget_port_join(struct widget_instance *widget, void *advertised_game, char const *lobby_name,
	unsigned long direct_address, boolean *widget_deleted);
struct network_game_client;
struct network_advertised_game;
boolean network_game_client_direct_start(unsigned long address);
struct network_advertised_game *network_game_client_direct_poll(struct network_game_client *client);
void network_game_client_direct_stop(void);
unsigned long network_game_client_advertised_game_address(long index);
int halo_parse_unicast_ipv4(const char *text, unsigned long *address); /* xnet.c */
boolean ui_widget_port_multiplayer_player(short controller_index, long profile_index);
boolean ui_widget_port_unjoin_player(struct widget_instance *widget, struct event_record *event,
	boolean *widget_deleted);
void network_game_server_port_set_settings(wchar_t const *name, long maximum_players);
void network_game_server_port_set_cooperative_friendly_fire(short friendly_fire);
void network_game_server_port_set_cooperative_player_collisions(boolean player_collisions);
void network_game_server_port_set_cooperative_ally_friendly_fire(boolean ally_friendly_fire);
void *global_network_game_client_get(void);
void *global_network_game_server_get(void);
boolean network_game_is_splitscreen_local(void);
struct advertised_game *network_game_client_get_available_games(void *client);
boolean network_game_client_advertised_game_is_valid(struct advertised_game *game);
short network_game_client_get_state(void *client, short *state_data);
struct network_game *network_game_client_get_game(void *client);
struct network_game *network_game_server_get_game(void *server);
short network_game_client_get_local_machine_index(void);
short network_game_client_get_seconds_to_game_start(void *client);
boolean network_player_is_valid(struct network_player *player);
boolean playlist_profile_get(long index, struct game_variant *variant);
boolean playlist_profile_get_display_name(long index, wchar_t *name);
boolean playlist_profile_get_options(long index, struct game_variant_options *options);
boolean input_get_key(struct key_stroke *key);
boolean game_engine_running(void);
void game_engine_end_game(void);
void game_engine_override_map_name(char const *map_name);
void game_engine_override_game_variant(struct game_variant const *variant);
/* the platform layer's */
int p2p_join_invite(char const *text);
int p2p_join_listing(struct p2p_listing const *listing);
int p2p_invite_link(char *link, int size);
void p2p_set_hosting_allowed(int allowed);
int p2p_peer_address(unsigned char const *identifier, unsigned long *address);
int platform_clipboard_get(char *text, int size);
void platform_clipboard_set(char const *text);
void platform_text_field(int typing, int password);
int config_boolean(char const *name);
void ui_widget_port_post_button(short controller_index, short button_index);

static wchar_t const *const engine_names[] = { L"", L"CTF", L"SLAYER", L"ODDBALL", L"KING OF THE HILL", L"RACE" };
static short const maximum_players[] = { 2, 4, 8, 12, 16, 24, 32, 48, 64, 96, 128 };

static struct
{
	short mode;
	/* Create Game's gametype list */
	long gametypes[MAXIMUM_GAMETYPES];
	short gametype_count;
	/* (those of the bank the list's spinner shows: STANDARD, OPENCE, CUSTOM) */
	short bank[MAXIMUM_GAMETYPES], bank_count, bank_shown;
	short gametype_first, gametype_chosen;
	short gametype_frames[MAXIMUM_GAMETYPES];
	short rules_entry[XBOX_SELECTION_CARDS];
	wchar_t rules[XBOX_SELECTION_CARDS][GAMETYPE_DESCRIPTION_LENGTH];
	/* the server settings */
	wchar_t game_name[16];
	short maximum_players_index;
	/* (co-op's own, so it leaves multiplayer's as it was: each game hosted
	starts with COOPERATIVE_DEFAULT_PLAYERS players at most) */
	short cooperative_maximum_players_index;
	boolean cooperative_maximum_players_set;
	/* the co-op game's FRIENDLY FIRE, and its PLAYER COLLISIONS OFF, as it
	starts (CO-OP OPTIONS': network.coop_friendly_fire's and
	network.coop_player_collisions': server_start) */
	short cooperative_friendly_fire;
	boolean cooperative_no_player_collisions;
	/* the lobby's */
	struct lobby_pages lobby_pages;
	/* the game under way whose lobby is shown before joining it: its key
	(the client's slot it is in may come to hold another game) */
	byte preview_key_id[8];
	byte preview_xnaddr[12];
	struct lobby_pages preview_pages;
	struct network_preview const *preview;
	/* (the preview owns the direct search while this address is set) */
	unsigned long preview_address;
	/* Server Setup's LISTING: PRIVATE (each new game starts with
	network.host_public's choice: PUBLIC unless set otherwise) */
	boolean game_private;
	/* Server Setup's PASSWORD (a public internet game's; empty: none), kept
	while the game runs, never written down */
	char game_password[PASSWORD_LENGTH + 1];
} multiplayer = { .maximum_players_index = NUMBEROF(maximum_players) - 1 };

/* ---- a text field (Direct Link's link, the game's name): the keyboard
types into it (Ctrl+V pastes), its row's A (enter) is done, B (escape)
cancels */
static struct
{
	struct widget_instance *row;
	char text[TEXT_FIELD_LENGTH];
	char before[TEXT_FIELD_LENGTH];
	short maximum;
	void (*done)(char const *text);
	/* a password's: shown as stars (text_field_begin_masked) */
	boolean masked;
} text_field;

/* when the field was last shown (a field not shown for a while is let go
of: its screen has gone) */
static unsigned long text_field_shown_time;

static boolean text_field_editing(struct widget_instance *row)
{
	return text_field.row && (!row || text_field.row == row);
}

static void text_field_open(struct widget_instance *row, char const *text, short maximum,
	void (*done)(char const *text), boolean masked)
{
	struct key_stroke key;

	text_field.row = row;
	snprintf(text_field.text, sizeof(text_field.text), "%s", text);
	snprintf(text_field.before, sizeof(text_field.before), "%s", text);
	text_field.maximum = (short)MIN(maximum, TEXT_FIELD_LENGTH - 1);
	text_field.done = done;
	text_field.masked = masked;
	text_field_shown_time = system_milliseconds();
	while (input_get_key(&key))
		;
	platform_text_field(TRUE, masked);
}

static void text_field_begin(struct widget_instance *row, char const *text, short maximum,
	void (*done)(char const *text))
{
	text_field_open(row, text, maximum, done, FALSE);
}

/* a password's field: as text_field_begin, its text shown as stars */
static void text_field_begin_masked(struct widget_instance *row, char const *text, short maximum,
	void (*done)(char const *text))
{
	text_field_open(row, text, maximum, done, TRUE);
}

static void text_field_end(boolean keep)
{
	void (*done)(char const *text) = text_field.done;

	platform_text_field(FALSE, FALSE);
	text_field.row = NULL;
	text_field.done = NULL;
	if (!keep)
		snprintf(text_field.text, sizeof(text_field.text), "%s", text_field.before);
	else if (done)
		done(text_field.text);
}

static void text_field_insert(char const *text)
{
	size_t length = strlen(text_field.text);

	for (; *text && length < (size_t)text_field.maximum; text++)
	{
		if (*text >= ' ' && *text <= '~')
			text_field.text[length++] = *text;
	}
	text_field.text[length] = 0;
}

static void text_field_read(void)
{
	struct key_stroke key;

	text_field_shown_time = system_milliseconds();
	while (input_get_key(&key))
	{
		size_t length = strlen(text_field.text);

		if (key.key_code == _key_backspace)
		{
			if (length)
				text_field.text[length - 1] = 0;
		}
		else if (TEST_FLAG(key.modifier_flags, KEY_MODIFIER_CONTROL_BIT) && key.key_code == _key_v)
		{
			char clipboard[TEXT_FIELD_LENGTH];

			if (platform_clipboard_get(clipboard, sizeof(clipboard)))
				text_field_insert(clipboard);
		}
		else if ((unsigned char)key.ascii_code >= ' ' && (unsigned char)key.ascii_code <= '~')
		{
			char character[2] = { key.ascii_code, 0 };

			text_field_insert(character);
		}
	}
}

/* Community Maps draws its own field. The menu still owns typing, paste
and the platform keyboard for its lifetime. */
char const *mods_search_field(struct widget_instance *list, char const *query, short length)
{
	if (!text_field_editing(list))
		text_field_begin(list, query, length, menu_community_query);
	text_field_read();
	return text_field.text;
}

void mods_search_key(char key)
{
	char character[2] = { key, 0 };

	if (text_field.done != menu_community_query)
		return;
	if (key)
		text_field_insert(character);
	else if (*text_field.text)
		text_field.text[strlen(text_field.text) - 1] = 0;
}

void mods_search_end(boolean keep)
{
	if (text_field.done == menu_community_query)
		text_field_end(keep);
}

/* the keys typed since the last frame, and the field shown (a caret
blinking while it is edited) */

static void text_field_show(struct widget_instance *value, char const *text, boolean editing)
{
	wchar_t shown[TEXT_FIELD_LENGTH + 2];
	short index;

	if (editing)
	{
		text_field_read();
		text = text_field.text;
	}
	for (index = 0; text[index] && index < TEXT_FIELD_LENGTH; index++)
		shown[index] = editing && text_field.masked ? L'*' : (wchar_t)(unsigned char)text[index];
	if (editing && (system_milliseconds() / 500) % 2)
		shown[index++] = L'_';
	shown[index] = 0;
	text_set(value, shown);
	/* (what is being typed shown as it is: streamer mode hides nothing of it,
	text_filter.c) */
	if (editing && value)
		text_filter_exempt(value->parameters.text_box.text);
	else if (!text_field_editing(NULL))
		text_filter_exempt(NULL);
}

/* ---- the menu */

/* "mp type set mode": the item's (by its name) */
static void multiplayer_mode_set(struct widget_instance *widget)
{
	char const *name = widget->name;

	/* (an instance's name is cut to 31 characters:
	"multiplayer_type_create_interne") */
	multiplayer.mode =
		strstr(name, "create_inter") ? _multiplayer_mode_host_internet :
		strstr(name, "create_split") ? _multiplayer_mode_split_screen :
		strstr(name, "create_lan") ? _multiplayer_mode_host_lan :
		strstr(name, "join_lan") ? _multiplayer_mode_lan :
		strstr(name, "join_direct") ? _multiplayer_mode_direct_link : _multiplayer_mode_server_browser;
}

/* player 1's profile for the controller's player in a network game */
static boolean multiplayer_player(short controller)
{
	struct player_profile profile;

	if (!campaign_profile(controller, &profile))
		return campaign_fail();
	return ui_widget_port_multiplayer_player(controller, player_ui_get_active_player_profile_index(0));
}

/* Create Game's ("join controller to mp game", first): player 1 in, and
the server made for internet play, LAN or split screen */
static boolean multiplayer_host(struct widget_instance *widget, struct event_record *event, short controller,
	boolean *widget_deleted)
{
	char const *map_name;

	multiplayer_mode_set(widget);
	if (!multiplayer_player(controller))
		return FALSE;
	/* The server advertises the previous map before the picker opens.
	Let the playlist use its default if that map has been removed. */
	map_name = main_get_multiplayer_map_name();
	if (custom_edition_level_name(map_name))
	{
		char path[256];

		custom_edition_maps_look_again();
		if (!halo_custom_edition_tag_cache() || !custom_edition_map_file_named(map_name, path))
			main_set_multiplayer_map_name("");
	}
	p2p_set_hosting_allowed(multiplayer.mode == _multiplayer_mode_host_internet);
	/* (in the server browser, if PUBLIC: Server Setup's LISTING, which a
	new game starts with as network.host_public says) */
	multiplayer.game_private = !config_boolean("network.host_public");
	p2p_set_hosting_public(multiplayer.mode == _multiplayer_mode_host_internet && !multiplayer.game_private);
	multiplayer.cooperative_maximum_players_set = FALSE;
	if (ui_widget_port_host(widget, event, widget_deleted, multiplayer.mode == _multiplayer_mode_split_screen))
		return TRUE;
	if (multiplayer.mode == _multiplayer_mode_split_screen)
		player_ui_local_player_left_multiplayer_game(controller);
	return FALSE;
}

/* ---------- Select Map */

enum
{
	MAP_STEP_MAPS,
	MAP_STEP_DIFFICULTIES,
};

#define SERVER_SETUP_NAME "pc\\main_menu\\multiplayer_type_select\\server_settings\\server_settings_screen"

static short map_step_count(void)
{
	if (map_list.step == MAP_STEP_DIFFICULTIES)
		return NUMBER_OF_GAME_DIFFICULTY_LEVELS;
	return map_kind_count(map_list.kind, map_list.map_count, FALSE);
}

/* opens a step at the entry given */
static void map_step_open(struct widget_instance *list, short step, short entry)
{
	short count;

	map_list.step = step;
	count = map_step_count();
	map_list.chosen = (short)PIN(entry, 0, MAX(count - 1, 0));
	map_list.first = step == MAP_STEP_DIFFICULTIES ? 0 : map_kind_first(map_list.chosen, count, menu_map_selection_rows());
	map_kind_focus(list, map_list.first, map_list.chosen);
}

static void map_level_text(short level, wchar_t *text)
{
	string_get("pc\\main_menu\\map_list", level, text);
}

static void map_difficulty_text(short difficulty, wchar_t *text)
{
	string_get("pc\\main_menu\\player_profiles_select\\difficulty_names", difficulty, text);
}

static struct
{
	short first, chosen, step, level;
	boolean multiplayer_only;
	boolean campaign;
} mcc_host_list;

static struct mcc_map_browser mcc_host_browsers[2];
static short mcc_host_folder_first[2];

static void mcc_host_map_text(short row, wchar_t *text)
{
	mcc_map_browser_text(&mcc_host_browsers[mcc_host_list.campaign], row, text);
}

static void mcc_host_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct mcc_map_browser *browser = &mcc_host_browsers[mcc_host_list.campaign];
	short count = mcc_host_list.step == MAP_STEP_DIFFICULTIES ? NUMBER_OF_GAME_DIFFICULTY_LEVELS :
		browser->count;
	short row = map_kind_rows_update(list, &mcc_host_list.first, count,
		mcc_host_list.step == MAP_STEP_DIFFICULTIES ? map_difficulty_text : mcc_host_map_text);

	if (row != NONE)
	{
		mcc_host_list.chosen = row;
		if (mcc_host_list.step != MAP_STEP_DIFFICULTIES)
			mcc_map_browser_select(browser, row);
	}
	profile_name_show(description);
}

static boolean mcc_host_list_choose(struct widget_instance *list, boolean *widget_deleted)
{
	struct mcc_map_browser *browser = &mcc_host_browsers[mcc_host_list.campaign];
	short index = mcc_host_list.step == MAP_STEP_DIFFICULTIES ? mcc_host_list.level :
		mcc_map_browser_index(browser, mcc_host_list.chosen);
	char const *level_name = mcc_maps_level_name(index);

	if (mcc_host_list.step != MAP_STEP_DIFFICULTIES && mcc_map_browser_enter(browser, mcc_host_list.chosen))
	{
		mcc_host_folder_first[mcc_host_list.campaign] = mcc_host_list.first;
		mcc_host_list.first = 0;
		mcc_browser_focus(list, browser, &mcc_host_list.first, &mcc_host_list.chosen);
		ui_play_audio_feedback_sound(SOUND_FORWARD);
		return FALSE;
	}
	if (!level_name)
		return campaign_fail();
	if (mcc_host_list.step == MAP_STEP_DIFFICULTIES)
	{
		if (!ui_widget_port_mcc_cooperative_level_choose(level_name, mcc_host_list.chosen))
			return campaign_fail();
		return ui_widget_port_open(list, SERVER_SETUP_NAME, widget_deleted);
	}
	if (!mcc_maps_campaign(index))
		return ui_widget_port_mcc_multiplayer_map_choose(level_name);
	if (mcc_host_list.multiplayer_only)
		return campaign_fail();
	mcc_map_browser_select(browser, mcc_host_list.chosen);
	mcc_host_list.level = index;
	mcc_host_list.step = MAP_STEP_DIFFICULTIES;
	mcc_host_list.chosen = (short)PIN(main_get_difficulty(), 0, NUMBER_OF_GAME_DIFFICULTY_LEVELS - 1);
	mcc_host_list.first = 0;
	map_kind_focus(list, 0, mcc_host_list.chosen);
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	return FALSE;
}

/* "mp level list initialize": on the multiplayer map used last */
static boolean map_list_initialize(struct widget_instance *list)
{
	char const *const *names;
	short last_used = 0;
	short mcc_kind = map_list.kind;

	map_list.hosting = global_network_game_server_get() != NULL && !network_game_is_splitscreen_local();
	mcc_maps_rescan();
	csmemset(&mcc_host_list, 0, sizeof(mcc_host_list));
	mcc_host_list.multiplayer_only = !map_list.hosting;
	/* (the maps folders looked for again as the list opens) */
	custom_edition_maps_look_again();
	map_list.map_count = ui_widget_port_multiplayer_maps(&names, &last_used);
	map_list.kind = MAP_KIND_MULTIPLAYER;
	/* (a map's own list uses the combined index and has no format tabs) */
	if (map_own_list(list))
	{
		map_list.step = MAP_STEP_MAPS;
		map_list.chosen = (short)PIN(last_used, 0, MAX(map_list.map_count - 1, 0));
		map_list.first = map_kind_first(map_list.chosen, map_list.map_count, CUSTOM_MAP_LIST_ROWS);
		map_kind_focus(list, map_list.first, map_list.chosen);
		return TRUE;
	}
	if (last_used >= xbox_multiplayer_map_count(map_list.map_count))
	{
		map_list.kind = MAP_KIND_CUSTOM_MULTIPLAYER;
		last_used -= xbox_multiplayer_map_count(map_list.map_count);
		custom_edition_browser_open(&custom_host_browsers[FALSE], FALSE, last_used);
		last_used = custom_host_browsers[FALSE].chosen;
	}
	map_step_open(list, MAP_STEP_MAPS, last_used);
	if (map_kind_mcc(mcc_kind) && (map_list.hosting || mcc_kind == MAP_KIND_MCC_MULTIPLAYER))
	{
		map_list.kind = mcc_kind;
		mcc_host_list.campaign = mcc_kind == MAP_KIND_MCC_SINGLEPLAYER;
		mcc_map_browser_open(&mcc_host_browsers[mcc_host_list.campaign], mcc_host_list.campaign);
		mcc_browser_focus(list, &mcc_host_browsers[mcc_host_list.campaign],
			&mcc_host_list.first, &mcc_host_list.chosen);
	}
	return TRUE;
}

/* the menus' names for the stock maps, in the order of ui.map's mp_map_list
(0 to 18): the Xbox's 13, then Halo PC's six */
static wchar_t const *const stock_map_names[19] =
{
	L"Battle Creek", L"Sidewinder", L"Damnation", L"Rat Race", L"Prisoner", L"Hang 'Em High",
	L"Chill Out", L"Derelict", L"Boarding Action", L"Blood Gulch", L"Wizard", L"Chiron TL34",
	L"Longest", L"Ice Fields", L"Death Island", L"Danger Canyon", L"Infinity", L"Timberland",
	L"Gephyrophobia"
};

static short ce_menu_stock_map(short entry)
{
	static char const *const leaves[] =
	{
		"beavercreek", "sidewinder", "damnation", "ratrace", "prisoner", "hangemhigh",
		"chillout", "carousel", "boardingaction", "bloodgulch", "wizard", "putput",
		"longest", "icefields", "deathisland", "dangercanyon", "infinity", "timberland",
		"gephyrophobia"
	};
	char const *const *names;
	char const *leaf;
	short count = ui_widget_port_multiplayer_maps(&names, NULL);
	short index;

	if (entry < 0 || entry >= count)
		return NONE;
	leaf = strrchr(names[entry], '\\');
	leaf = leaf ? leaf + 1 : names[entry];
	for (index = 0; index < NUMBEROF(leaves); index++)
	{
		if (!_stricmp(leaf, leaves[index]))
			return index;
	}
	return NONE;
}

/* port: a map's own screen has no port string list: the names the
multiplayer maps list gives (the leaf of the level path) */
static void map_screen_row_text(short entry, wchar_t *text)
{
	char const *const *names;
	short last_used;
	short count = ui_widget_port_multiplayer_maps(&names, &last_used);
	char const *name;
	char const *leaf;
	short index;
	short stock = ce_menu_stock_map(entry);

	text[0] = 0;
	if (entry < 0 || entry >= count)
		return;
	if (stock != NONE)
	{
		ustrncpy(text, stock_map_names[stock], ROW_TEXT_LENGTH - 1);
		text[ROW_TEXT_LENGTH - 1] = 0;
		return;
	}
	name = names[entry];
	leaf = strrchr(name, '\\');
	leaf = leaf ? leaf + 1 : name;
	for (index = 0; leaf[index] && index < ROW_TEXT_LENGTH - 1; index++)
		text[index] = (wchar_t)(unsigned char)leaf[index];
	text[index] = 0;
}

static void map_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	short kind = map_list.kind, count, entry;
	boolean own_screen = map_own_list(list);

	if (map_kind_mcc(kind))
	{
		mcc_host_list_update(list);
		return;
	}
	count = map_step_count();
	if (own_screen)
	{
		char const *const *screen_names;
		short screen_last_used;

		count = ui_widget_port_multiplayer_maps(&screen_names, &screen_last_used);
		entry = map_kind_rows_update(list, &map_list.first, count, map_screen_row_text);
	}
	else
		entry = map_kind_rows_update(list, &map_list.first, count, map_list.step == MAP_STEP_DIFFICULTIES ?
			map_difficulty_text : kind == MAP_KIND_SINGLEPLAYER ? map_level_text :
			kind == MAP_KIND_MULTIPLAYER ? multiplayer_map_text :
			kind == MAP_KIND_CUSTOM_SINGLEPLAYER ? custom_campaign_map_text : custom_multiplayer_map_text);
	if (entry != NONE)
		map_list.chosen = entry;
	if (own_screen)
	{
		short stock = ce_menu_stock_map(map_list.chosen);

		visible_set(named(description, "mp_map_right_item", 0), map_list.chosen < count);
		map_description_show(description, stock != NONE ? stock : 19);
	}
	profile_name_show(description);
}

/* "mp level select" (the list's OK): the map chosen, or a level's
difficulties, or the level at the difficulty chosen. FALSE stays on the Map
screen (the gametypes open on TRUE). */
static boolean map_list_choose(struct widget_instance *list, boolean *widget_deleted)
{
	struct custom_edition_map_browser *browser;
	short chosen;

	map_list_update(list);
	chosen = map_list.chosen;

	if (map_kind_mcc(map_list.kind))
		return mcc_host_list_choose(list, widget_deleted);

	if (chosen >= map_step_count())
		return campaign_fail();
	if (map_list.step == MAP_STEP_DIFFICULTIES)
	{
		char const *map_name = map_list.kind == MAP_KIND_SINGLEPLAYER ? main_get_solo_level_name(map_list.level) :
			custom_edition_maps_level_name(map_kind_display_index(map_list.kind, map_list.level, FALSE));

		/* the co-op game set up, then Server Setup in the gametypes' place */
		if (!ui_widget_port_cooperative_level_choose(map_name, chosen))
			return campaign_fail();
		return ui_widget_port_open(list, SERVER_SETUP_NAME, widget_deleted);
	}
	/* (a multiplayer map: the Xbox's, then the Custom Edition ones, in the
	multiplayer maps) */
	if (map_list.kind == MAP_KIND_MULTIPLAYER)
		return forge_sidecar_choose_multiplayer_map(chosen);
	browser = custom_browser(map_list.kind, FALSE);
	if (browser)
	{
		if (custom_edition_browser_enter(browser, chosen))
		{
			map_step_open(list, MAP_STEP_MAPS, browser->chosen);
			ui_play_audio_feedback_sound(SOUND_FORWARD);
			return FALSE;
		}
		if (map_list.kind == MAP_KIND_CUSTOM_MULTIPLAYER)
		{
			short index = custom_edition_browser_map(browser, chosen);

			return index != NONE && forge_sidecar_choose_multiplayer_map(
				(short)(xbox_multiplayer_map_count(map_list.map_count) + index));
		}
	}
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	map_list.level = chosen;
	map_step_open(list, MAP_STEP_DIFFICULTIES, (short)PIN(main_get_difficulty(), 0, NUMBER_OF_GAME_DIFFICULTY_LEVELS - 1));
	return FALSE;
}

/* "port map list back" (B on the list): from the difficulties back to the
level, else out of the Map screen */
static boolean map_list_back(struct widget_instance *list, boolean *widget_deleted)
{
	struct custom_edition_map_browser *custom = custom_browser(map_list.kind, FALSE);

	if (map_kind_mcc(map_list.kind) && mcc_host_list.step == MAP_STEP_DIFFICULTIES)
	{
		mcc_host_list.step = MAP_STEP_MAPS;
		mcc_browser_focus(list, &mcc_host_browsers[mcc_host_list.campaign],
			&mcc_host_list.first, &mcc_host_list.chosen);
		ui_play_audio_feedback_sound(SOUND_BACK);
		return TRUE;
	}
	if (map_kind_mcc(map_list.kind) && mcc_map_browser_back(&mcc_host_browsers[mcc_host_list.campaign]))
	{
		mcc_host_list.first = mcc_host_folder_first[mcc_host_list.campaign];
		mcc_browser_focus(list, &mcc_host_browsers[mcc_host_list.campaign],
			&mcc_host_list.first, &mcc_host_list.chosen);
		ui_play_audio_feedback_sound(SOUND_BACK);
		return TRUE;
	}
	ui_play_audio_feedback_sound(SOUND_BACK);
	if (map_list.step == MAP_STEP_DIFFICULTIES)
	{
		map_step_open(list, MAP_STEP_MAPS, map_list.level);
		return TRUE;
	}
	if (custom && custom_edition_browser_back(custom))
	{
		map_step_open(list, MAP_STEP_MAPS, custom->chosen);
		return TRUE;
	}
	/* (the gametype editor also runs "mp type menu initialize". Only leaving
	the map picker ends setup. Keep the active profile for the next game.) */
	if (network_game_is_splitscreen_local())
	{
		short controller;

		for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
			player_ui_local_player_left_multiplayer_game(controller);
		game_function("shutdown network game", list, NULL, widget_deleted);
	}
	ui_widget_port_go_back(list);
	*widget_deleted = TRUE;
	return TRUE;
}

/* Screens consume B before forwarding events to their list children. */
static boolean mcc_host_back(struct widget_instance *widget, boolean *widget_deleted)
{
	struct widget_instance *list = named(widget, "mp_map_select_list_2", 0);

	if (list)
		return map_list_back(list, widget_deleted);
	ui_play_audio_feedback_sound(SOUND_BACK);
	ui_widget_port_go_back(widget);
	*widget_deleted = TRUE;
	return TRUE;
}

/* the rule chooser also uses gametype_select_screen, with neither profile list */
static struct widget_instance *gametype_profile_list(struct widget_instance *screen)
{
	struct widget_instance *list = named(screen, "gametype_select_list_2", 0);

	return list ? list : named(screen, "playlist_select_list", 0);
}

static boolean gametype_selection_screen(struct widget_instance *screen)
{
	return screen && screen->name &&
		(!strcmp(screen->name, "gametype_select_screen_wrapper") ||
		(!strcmp(screen->name, "gametype_select_screen") && gametype_profile_list(screen)));
}

static boolean gametype_selection_change(struct widget_instance *list, short tab);
static void gametype_selection_draw(struct widget_instance *list, point2d offset);

boolean pc_menu_map_selection_active(struct widget_instance *screen)
{
	return screen && screen->name &&
		(!strcmp(screen->name, "solo_level_select_screen") || !strcmp(screen->name, "mp_map_select_screen") ||
		!strcmp(screen->name, "connected_map_select_wrapper") || !strcmp(screen->name, "forge_edit_maps_screen") ||
		gametype_selection_screen(screen)) &&
		pc_menu_tag(screen->definition_tag_index);
}

static boolean map_selection_difficulty(boolean solo)
{
	return !solo && (map_kind_mcc(map_list.kind) ? mcc_host_list.step : map_list.step) == MAP_STEP_DIFFICULTIES;
}

static boolean player_selection_screen(struct widget_instance *screen)
{
	return screen && screen->name && (!strcmp(screen->name, "color_select_screen") ||
		!strcmp(screen->name, "player_profile_manager_screen") || !strcmp(screen->name, "profile_to_edit_screen") ||
		!strcmp(screen->name, "player_2_profile_screen") ||
		!strcmp(screen->name, "player_profile_screen")) && pc_menu_tag(screen->definition_tag_index);
}

static boolean xbox_card_screen(struct widget_instance *screen)
{
	if (!screen || !screen->name || !menu_xbox_selection())
		return FALSE;
	if (!strcmp(screen->name, "player_profile_manager"))
		screen = screen->focused_child;
	return player_selection_screen(screen) || (pc_menu_map_selection_active(screen) &&
		(gametype_selection_screen(screen) || !map_selection_difficulty(!strcmp(screen->name, "solo_level_select_screen"))));
}

/* the Xbox legends are also the buttons' mouse targets */
static short xbox_selection_prompt_bounds(struct widget_instance *widget, rectangle2d *bounds)
{
	struct widget_instance *bar = widget->parent;
	char const *name;
	short button;

	if (!widget->name || !bar || !bar->name || !bar->parent || !xbox_card_screen(bar->parent->parent))
		return NONE;
	name = bar->name;
	if (strcmp(name, "profile_manager_button_bar") && strcmp(name, "playlist_button_bar") &&
		strcmp(name, "player_2_button_bar") && strcmp(name, "color_select_button_bar") &&
		strcmp(name, "gametype_select_button_bar") && strcmp(name, "solo_level_select_button_bar") &&
		strcmp(name, "mp_map_select_button_bar") && strcmp(name, "forge_browser_button_bar"))
		return NONE;
	if (strstr(widget->name, "button_new"))
		button = BUTTON_Y;
	else if (strstr(widget->name, "button_delete"))
		button = BUTTON_X;
	else
		button = !strcmp(widget->name, "common_button_back") ? BUTTON_B : BUTTON_A;
	switch (button)
	{
	case BUTTON_Y: set_rectangle2d(bounds, 75, 411, 241, 443); break;
	case BUTTON_X: set_rectangle2d(bounds, 247, 411, 359, 443); break;
	case BUTTON_B: set_rectangle2d(bounds, !strcmp(name, "color_select_button_bar") ? 343 : 367, 411, 467, 443); break;
	case BUTTON_A: set_rectangle2d(bounds, 470, 411, 607, 443); break;
	}
	return button;
}

/* other lists share the item tags but keep their original bounds */
void pc_menu_map_selection_hit_bounds(struct widget_instance *widget, rectangle2d *bounds)
{
	struct widget_instance *list = widget->parent;

	if (!list || !list->name || !widget->name)
		return;
	if (strncmp(widget->name, "list_item_", 10))
	{
		if (menu_xbox_selection())
			xbox_selection_prompt_bounds(widget, bounds);
		return;
	}
	if (player_selection_screen(list->parent))
		menu_player_selection_bounds(sibling_index(widget), bounds);
	else if (pc_menu_map_selection_active(list->parent))
	{
		boolean single_header = strcmp(list->name, "mp_map_select_list_2") != 0;

		menu_map_selection_bounds(single_header, !single_header && map_selection_difficulty(FALSE), sibling_index(widget) - 1, bounds);
	}
}

static struct widget_instance *map_selection_list(struct widget_instance *screen, boolean solo)
{
	if (!strcmp(screen->name, "forge_edit_maps_screen"))
		return named(screen, "forge_edit_maps_list", 0);
	if (gametype_selection_screen(screen))
		return gametype_profile_list(screen);
	return named(screen, solo ? "solo_level_select_list" : "mp_map_select_list_2", 0);
}

static boolean map_selection_change(struct widget_instance *screen, boolean category, short tab)
{
	boolean solo = !strcmp(screen->name, "solo_level_select_screen");
	struct widget_instance *list = map_selection_list(screen, solo);
	short previous, kind;

	if (!strcmp(screen->name, "forge_edit_maps_screen"))
		return list && !category && forge_edit_maps_change_tab(list, tab);
	if (gametype_selection_screen(screen))
		return list && !category && gametype_selection_change(list, tab);
	if (!list || map_selection_difficulty(solo) || (category && (solo || !map_list.hosting)))
		return FALSE;
	previous = solo ? level_list.kind : map_list.kind;
	kind = map_kind_tab(previous, category, tab);
	if (kind == previous)
		return TRUE;
	if (solo)
	{
		level_list.kind = kind;
		if (map_kind_mcc(kind))
		{
			mcc_map_browser_open(&mcc_solo_browser, TRUE);
			mcc_browser_focus(list, &mcc_solo_browser, &mcc_solo_list.first, &mcc_solo_list.chosen);
		}
		else if (kind == MAP_KIND_CUSTOM_SINGLEPLAYER)
		{
			custom_edition_browser_open(&custom_solo_browser, TRUE, NONE);
			custom_solo_focus(list);
		}
		else
		{
			level_list.first = level_list.chosen = 0;
			map_kind_focus(list, 0, 0);
		}
		level_list_update(list);
	}
	else
	{
		struct custom_edition_map_browser *browser = custom_browser(kind, FALSE);

		map_list.kind = kind;
		map_list.step = MAP_STEP_MAPS;
		if (map_kind_mcc(kind))
		{
			mcc_host_list.step = MAP_STEP_MAPS;
			mcc_host_list.campaign = kind == MAP_KIND_MCC_SINGLEPLAYER;
			mcc_map_browser_open(&mcc_host_browsers[mcc_host_list.campaign], mcc_host_list.campaign);
			mcc_browser_focus(list, &mcc_host_browsers[mcc_host_list.campaign],
				&mcc_host_list.first, &mcc_host_list.chosen);
		}
		else if (browser)
		{
			custom_edition_browser_open(browser, kind == MAP_KIND_CUSTOM_SINGLEPLAYER, NONE);
			map_step_open(list, MAP_STEP_MAPS, browser->chosen);
		}
		else
			map_step_open(list, MAP_STEP_MAPS, 0);
		map_list_update(list);
	}
	ui_play_audio_feedback_sound(SOUND_CURSOR);
	return TRUE;
}

boolean pc_menu_map_selection_click(struct widget_instance *screen, short x, short y)
{
	short category, tab;
	boolean gametype, categories;

	if (pc_menu_mods_active(screen))
	{
		short page;

		if (menu_mods_community())
			return menu_community_click(x, y);
		page = menu_mods_page(x, y, (short)port_mods_count());
		return page && mods_scroll(screen, page, TRUE, FALSE);
	}

	if (xbox_card_screen(screen))
	{
		short side;

		for (side = 0; side < 2; side++)
		{
			rectangle2d bounds;

			menu_selection_arrow_bounds(side, &bounds);
			if (x >= bounds.x0 && x < bounds.x1 && y >= bounds.y0 && y < bounds.y1)
				return pc_menu_map_selection_scroll(screen, side ? -1 : 1);
		}
	}

	if (!pc_menu_map_selection_active(screen))
		return FALSE;
	if (!strcmp(screen->name, "forge_edit_maps_screen"))
	{
		for (tab = -1; tab <= 2; tab++)
		{
			rectangle2d bounds;

			menu_forge_edit_tab(tab, &bounds);
			if (x >= bounds.x0 && x < bounds.x1 && y >= bounds.y0 && y < bounds.y1)
				return map_selection_change(screen, FALSE, tab);
		}
		return FALSE;
	}
	gametype = gametype_selection_screen(screen);
	categories = !gametype && strcmp(screen->name, "solo_level_select_screen");
	for (category = 0; category <= categories; category++)
	{
		for (tab = -1; tab <= (category ? 2 : 3); tab++)
		{
			rectangle2d bounds;

			menu_map_selection_tab(gametype, category, tab, &bounds);
			if (x >= bounds.x0 && x < bounds.x1 && y >= bounds.y0 && y < bounds.y1)
				return map_selection_change(screen, category, tab);
		}
	}
	return FALSE;
}

/* only the controller can tab past the last map to the buttons */
static boolean map_selection_move(struct widget_instance *screen, short delta, boolean wheel)
{
	boolean solo = !strcmp(screen->name, "solo_level_select_screen");
	boolean forge_edit = !strcmp(screen->name, "forge_edit_maps_screen");
	struct widget_instance *list = map_selection_list(screen, solo);
	short *first, count, chosen, row, *forge_chosen = NULL;

	if (!list)
		return FALSE;
	row = focused_row(list);
	if (row < 1 && !wheel)
		return FALSE;
	if (forge_edit)
	{
		forge_edit_maps_select_state(&first, &forge_chosen, &count);
		chosen = *forge_chosen;
	}
	else if (gametype_selection_screen(screen))
	{
		first = &multiplayer.gametype_first;
		chosen = multiplayer.gametype_chosen;
		count = multiplayer.bank_count;
	}
	else if (solo)
	{
		boolean mcc = map_kind_mcc(level_list.kind);

		first = mcc ? &mcc_solo_list.first : &level_list.first;
		chosen = mcc ? mcc_solo_list.chosen : level_list.chosen;
		count = mcc ? mcc_solo_browser.count : map_kind_count(level_list.kind, 0, TRUE);
	}
	else if (map_kind_mcc(map_list.kind))
	{
		first = &mcc_host_list.first;
		chosen = mcc_host_list.chosen;
		count = mcc_host_list.step == MAP_STEP_DIFFICULTIES ? NUMBER_OF_GAME_DIFFICULTY_LEVELS :
			mcc_host_browsers[mcc_host_list.campaign].count;
	}
	else
	{
		first = &map_list.first;
		chosen = map_list.chosen;
		count = map_step_count();
	}
	if (!count)
		return wheel;
	if (row > 0)
		chosen = *first + row - 1;
	if (!wheel && (chosen + delta < 0 || chosen + delta >= count))
		return FALSE;
	chosen = (short)PIN(chosen + delta, 0, count - 1);
	*first = !gametype_selection_screen(screen) && !forge_edit && map_selection_difficulty(solo) ? 0 :
		map_kind_scroll(*first, chosen, count);
	if (forge_edit)
	{
		*forge_chosen = chosen;
		forge_edit_maps_on_selection_changed();
	}
	map_kind_focus(list, *first, chosen);
	ui_play_audio_feedback_sound(SOUND_CURSOR);
	return TRUE;
}

boolean pc_menu_map_selection_scroll(struct widget_instance *screen, short steps)
{
	if (pc_menu_mods_active(screen))
		return menu_mods_community() ? menu_community_scroll(steps) : mods_scroll(screen, -(long)steps, FALSE, TRUE);
	if (screen && screen->name && !strcmp(screen->name, "player_profile_manager"))
		screen = screen->focused_child;
	if (player_selection_screen(screen))
	{
		struct widget_instance *list = screen->focused_child;
		boolean colors = !strcmp(screen->name, "color_select_screen");
		short *first = colors ? &color_list.first : &profile_list.first;
		short count = colors ? COLOR_COUNT : profile_item_count();
		short *chosen = colors ? &color_list.color : &profile_list.chosen;

		if (!list || !list->child)
			return FALSE;
		/* (a drag starting on the last visible row must still reach the next page) */
		*chosen = (short)PIN(*chosen - steps, 0, count - 1);
		*first = selection_first_visible(*first, *chosen, count, menu_player_selection_rows());
		focus_row(list, *chosen - *first);
		ui_play_audio_feedback_sound(SOUND_CURSOR);
		return TRUE;
	}
	return pc_menu_map_selection_active(screen) && map_selection_move(screen, -steps, TRUE);
}

boolean pc_menu_map_selection_button(struct widget_instance *screen, short button)
{
	if (pc_menu_mods_active(screen))
		return mods_direction(screen, button);
	if ((button == _gamepad_binary_button_dpad_left || button == _gamepad_binary_button_dpad_right) &&
		xbox_card_screen(screen))
		return pc_menu_map_selection_scroll(screen, button == _gamepad_binary_button_dpad_left ? 1 : -1);
	if (!pc_menu_map_selection_active(screen))
		return FALSE;
	switch (button)
	{
	case _gamepad_analog_button_white:
	case _gamepad_analog_button_black:
		return map_selection_change(screen, FALSE, button == _gamepad_analog_button_white ? -1 : 3);
	case _gamepad_analog_button_left_trigger:
	case _gamepad_analog_button_right_trigger:
		return map_selection_change(screen, TRUE, button == _gamepad_analog_button_left_trigger ? -1 : 2);
	case _gamepad_binary_button_dpad_up:
	case _gamepad_binary_button_dpad_down:
		return map_selection_move(screen, button == _gamepad_binary_button_dpad_up ? -1 : 1, FALSE);
	}
	return FALSE;
}

static void map_folder_title(struct map_selection_view *view)
{
	short length = (short)ustrlen(view->title);

	if (length >= 2 && view->title[0] == L'[' && view->title[length - 1] == L']')
	{
		memmove(view->title, view->title + 1, (length - 2) * sizeof(wchar_t));
		view->title[length - 2] = 0;
	}
}

static void map_selection_description(struct map_selection_view *view, short row,
	struct custom_edition_map_browser const *custom)
{
	wchar_t const *words = NULL;
	short index = row == NONE ? NONE : view->pictures[row];

	if (view->browser)
	{
		char author[WORKSHOP_AUTHORS_NAME_SIZE];
		short entry = index;

		index = mcc_map_browser_index(view->browser, entry);
		if (index == NONE)
		{
			map_folder_title(view);
			mcc_folder_help_text(view->browser, entry, view->description, MCC_FOLDER_HELP_LENGTH);
			return;
		}
		words = mcc_maps_description(index);
		if (workshop_authors_get(mcc_maps_item_id(index), author, sizeof(author)))
		{
			wchar_t wide[WORKSHOP_AUTHORS_NAME_SIZE + 1];

			mods_wide_text(author, wide, NUMBEROF(wide));
			text_append(view->publisher, NUMBEROF(view->publisher), L"Publisher: ");
			text_append(view->publisher, NUMBEROF(view->publisher), wide);
		}
		if (view->campaign)
		{
			long profile = player_ui_get_active_player_profile_index(0);
			unsigned flags;
			short marker;

			if (profile == NONE)
				profile = player_ui_get_player1_last_used_profile_index();
			flags = mcc_progress_menu_flags(profile, mcc_maps_level_name(index), system_milliseconds());
			for (marker = 0; marker < NUMBEROF(view->finished); marker++)
				view->finished[marker] = (flags & (1u << (marker + 1))) != 0;
		}
	}
	else if (row == NONE)
		words = L"No maps found in this category.";
	else if (custom && view->first + row < custom->folder_count)
	{
		map_folder_title(view);
		words = L"Open this folder to choose a map.";
	}
	else if (custom)
		words = custom_edition_maps_description(index);
	else
	{
		long tag = tag_loaded('ustr', view->campaign ? "pc\\main_menu\\solo_level_select\\map_data" :
			"pc\\main_menu\\multiplayer_type_select\\mp_map_select\\map_data");

		if (view->solo && index >= 0 && index < NUMBER_OF_SINGLE_PLAYER_LEVELS)
		{
			memcpy(view->finished, campaign.levels[index].finished, sizeof(view->finished));
			if (index == campaign.saved_level)
				index = LEVEL_IN_PROGRESS;
		}
		if (tag != NONE)
			words = unicode_string_list_get_string(tag, index);
	}
	if (words)
		ustrncpy(view->description, words, NUMBEROF(view->description) - 1);
}

static void selection_rows(struct widget_instance *list, struct map_selection_view *view, short chosen)
{
	struct widget_instance *row;
	short rows = menu_map_selection_rows();

	view->port = controller_of(list);
	for (row = list->child; row && view->count < rows; row = row->next)
	{
		struct widget_instance *text;

		if (!row->visible || strncmp(row->name, "list_item_", 10))
			continue;
		text = named(row, "list_item_text", 0);
		if (text)
			view->names[view->count++] = text->parameters.text_box.text;
	}
	view->selected = chosen >= view->first && chosen < view->first + view->count ? chosen - view->first : NONE;
	if (view->selected != NONE && view->names[view->selected])
		ustrncpy(view->title, view->names[view->selected], NUMBEROF(view->title) - 1);
}

static void map_selection_draw_list(struct widget_instance *list, point2d offset, boolean solo)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	short row;
	struct map_selection_view view = { 0 };
	short kind = solo ? level_list.kind : map_list.kind;
	short chosen = solo ? level_list.chosen : map_list.chosen;
	struct custom_edition_map_browser *custom = custom_browser(kind, solo);
	boolean cards = menu_xbox_selection();

	view.solo = solo;
	view.campaign = map_kind_singleplayer(kind);
	view.hosting = !solo && map_list.hosting;
	view.first = solo ? level_list.first : map_list.first;
	view.format = kind == MAP_KIND_SINGLEPLAYER || kind == MAP_KIND_MULTIPLAYER ? P2P_MAP_XBOX : P2P_MAP_CE;
	if (map_kind_mcc(kind))
	{
		view.format = P2P_MAP_MCC;
		view.browser = solo ? &mcc_solo_browser : &mcc_host_browsers[mcc_host_list.campaign];
		view.first = solo ? mcc_solo_list.first : mcc_host_list.first;
		chosen = solo ? mcc_solo_list.chosen : mcc_host_list.chosen;
	}
	visible_set(named(description, solo ? "replay_level_right_item" : "mp_map_right_item", 0), FALSE);
	if (map_selection_difficulty(solo))
	{
		menu_map_difficulty_draw(chosen, offset);
		return;
	}
	if (cards)
		visible_set(named(description, "current_profile_name", 0), FALSE);
	selection_rows(list, &view, chosen);
	for (row = 0; row < view.count; row++)
	{
		short entry = view.first + row;

		if (solo && kind == MAP_KIND_SINGLEPLAYER &&
			(entry >= NUMBER_OF_SINGLE_PLAYER_LEVELS || !campaign.levels[entry].available))
			entry = LEVEL_UNAVAILABLE;
		/* A folder can show its first map's preview without selecting it. */
		if (custom && entry < custom->folder_count)
			view.pictures[row] = custom_edition_maps_display_index_of(custom->campaign, custom->entries[entry]);
		else
			view.pictures[row] = map_kind_display_index(kind, entry, solo);
	}
	if (!cards || !view.count)
		map_selection_description(&view, view.selected, custom);
	menu_map_selection_draw(&view, offset);
	if (cards)
	{
		for (row = 0; row < view.count; row++)
		{
			view.description[0] = view.publisher[0] = 0;
			memset(view.finished, 0, sizeof(view.finished));
			map_selection_description(&view, row, custom);
			menu_map_card_draw(&view, row, offset);
		}
	}
}

/* port: draws Forge Edit Maps through OpenCE's shared map selection renderer */
static void forge_edit_maps_draw_list(struct widget_instance *list, point2d offset)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct map_selection_view view = { 0 };
	short *first = NULL, *chosen = NULL, count = 0, row;
	boolean cards = menu_xbox_selection();

	visible_set(named(description, "replay_level_right_item", 0), FALSE);
	if (cards)
		visible_set(named(description, "current_profile_name", 0), FALSE);
	forge_edit_maps_select_state(&first, &chosen, &count);
	view.forge_edit = TRUE;
	view.bank = forge_edit_maps_tab();
	view.first = *first;
	selection_rows(list, &view, *chosen);
	for (row = 0; row < view.count; row++)
		forge_edit_maps_entry_visual((short)(view.first + row), &view.pictures[row], &view.formats[row]);
	if (!cards || !view.count)
	{
		forge_edit_maps_entry_description(
			view.selected == NONE ? NONE : (short)(view.first + view.selected),
			view.description,
			NUMBEROF(view.description));
	}
	menu_map_selection_draw(&view, offset);
	if (cards)
	{
		for (row = 0; row < view.count; row++)
		{
			view.description[0] = 0;
			forge_edit_maps_entry_description((short)(view.first + row), view.description, NUMBEROF(view.description));
			menu_map_card_draw(&view, row, offset);
		}
	}
}

static void player_selection_draw(struct widget_instance *list, point2d offset, boolean profiles)
{
	struct player_selection_view view = { 0 };
	struct widget_instance *row;
	short first = profiles ? profile_list.first : color_list.first;
	short i, rows = menu_player_selection_rows();
	boolean cards = rows == XBOX_SELECTION_CARDS;

	view.profiles = profiles;
	view.selected = (profiles ? profile_list.chosen : color_list.color) - first;
	for (row = list->child; row && view.count < rows; row = row->next)
	{
		struct widget_instance *text;
		short index = first + view.count;

		if (!row->visible || strncmp(row->name, "list_item_", 10))
			break;
		text = named(row, "list_item_text", 0);
		view.names[view.count] = text ? text->parameters.text_box.text : NULL;
		if (!profiles)
			view.colors[view.count] = index;
		else if (index < profile_list.count)
			view.colors[view.count] = (short)PIN(profile_list.profiles[index].primary_color_index, 0, COLOR_COUNT - 1);
		else
			view.colors[view.count] = NONE;
		view.count++;
	}
	for (i = 0; profiles && i < view.count && first + i < profile_list.count; i++)
	{
		struct widget_instance *description = list->parameters.list.extended_description;
		struct player_profile *chosen = &profile_list.profiles[first + i];
		short level, difficulty;

		if (!cards && i != view.selected)
			continue;
		view.controls[i] = ui_widget_port_editor_text(named(description, "joystick_controls", 0),
			chosen->controller_settings.invert_look ? 1 : 0);
		view.level[i] = ui_widget_port_editor_text(named(description, "current_level", 0),
			(short)PIN(chosen->last_single_player_map_played, 0, NUMBER_OF_SINGLE_PLAYER_LEVELS - 1));
		player_profile_get_highest_completed_solo_level(chosen, &level, &difficulty);
		if (level != NONE)
			view.difficulty[i] = ui_widget_port_editor_text(named(description, "skill_level", 0), difficulty);
	}
	if (cards)
		visible_set(named(list->parameters.list.extended_description, "current_profile_name", 0), FALSE);
	menu_player_selection_draw(&view, offset);
}

boolean pc_menu_map_selection_draw(struct widget_instance *widget, point2d offset)
{
	struct widget_instance *parent = widget->parent;

	if (community_download_screen(widget))
	{
		menu_community_join_draw(widget, offset, controller_of(widget));
		return TRUE;
	}
	if (!parent || !widget->name)
		return FALSE;
	if (pc_menu_mods_active(parent))
	{
		if (!strcmp(widget->name, "mods_list"))
			mods_draw(widget, offset);
		else if (!strcmp(widget->name, "header_mods"))
			return menu_mods_header(offset);
		return TRUE;
	}
	if (!strncmp(widget->name, "list_item_", 10))
		return pc_menu_map_selection_active(parent->parent) || player_selection_screen(parent->parent);
	if (player_selection_screen(parent))
	{
		if (!strcmp(parent->name, "profile_to_edit_screen") && !strcmp(widget->name, "header_select_profile"))
			return menu_selection_header(widget->name, offset);
		if (widget->child && widget->child->name && !strcmp(widget->child->name, "list_item_0"))
			player_selection_draw(widget, offset, strcmp(parent->name, "color_select_screen") != 0);
		return !strcmp(widget->name, "sel_list_desc_bkd");
	}
	if (!pc_menu_map_selection_active(parent))
		return FALSE;
	if (!strcmp(widget->name, "header_select_map") && map_selection_difficulty(FALSE))
	{
		menu_map_difficulty_header(offset);
		return TRUE;
	}
	if (!strcmp(widget->name, "sel_list_desc_bkd") || (menu_xbox_selection() && menu_selection_header(widget->name, offset)))
		return TRUE;
	if (!strcmp(widget->name, "gametype_select_list_2") || !strcmp(widget->name, "playlist_select_list"))
		gametype_selection_draw(widget, offset);
	else if (!strcmp(widget->name, "solo_level_select_list") || !strcmp(widget->name, "mp_map_select_list_2"))
		map_selection_draw_list(widget, offset, !strcmp(widget->name, "solo_level_select_list"));
	else if (!strcmp(widget->name, "forge_edit_maps_list"))
		forge_edit_maps_draw_list(widget, offset);
	return FALSE;
}

/* (the gametype editor's: Server Setup's copy of the game's gametype) */
static void gametype_setup_begin(void);
static void gametype_setup_end(void);
static boolean gametype_setup_apply(void);
static void gametype_setup_type(wchar_t *text);

/* ---- the gametype list: its spinner's bank (STANDARD: the Xbox's built-in
ones, OPENCE: OpenCE's built-in ones, game_modes.c, CUSTOM: those saved) in
its first row, then the bank's gametypes */

enum
{
	GAMETYPE_BANK_STANDARD = 0,
	GAMETYPE_BANK_OPENCE,
	GAMETYPE_BANK_CUSTOM,
	NUMBER_OF_GAMETYPE_BANKS
};

/* a gametype's bank */
static short gametype_bank(long profile_index)
{
	struct game_variant variant;
	struct game_variant_options options;

	if (!((unsigned long)profile_index & PLAYLIST_READ_ONLY_BIT))
		return GAMETYPE_BANK_CUSTOM;
	if (playlist_profile_get(profile_index, &variant) && playlist_profile_get_options(profile_index, &options) &&
		game_modes_variant_is_opence(&variant, &options))
	{
		return GAMETYPE_BANK_OPENCE;
	}
	return GAMETYPE_BANK_STANDARD;
}

static void gametype_bank_read(short bank)
{
	short index;

	multiplayer.bank_shown = bank;
	memset(multiplayer.rules_entry, 0xFF, sizeof(multiplayer.rules_entry));
	multiplayer.bank_count = 0;
	for (index = 0; index < multiplayer.gametype_count; index++)
	{
		if (gametype_bank(multiplayer.gametypes[index]) == bank)
			multiplayer.bank[multiplayer.bank_count++] = index;
	}
	multiplayer.gametype_first = 0;
	multiplayer.gametype_chosen = 0;
}

#define GAME_VARIANT_DESCRIPTIONS "ui\\shell\\strings\\game_variant_descriptions"
/* the Xbox's built-in gametypes (playlist_profile.c), whose descriptions follow the ten generic ones */
#define NUMBER_OF_XBOX_GAMETYPES 26

/* the gametype picture's frames, as the Xbox's own code has them (ui_widget_game_data_input_functions.c's
multiplayer_game_bitmap_frame): not the game engines' order */
enum
{
	GAMETYPE_FRAME_CTF,
	GAMETYPE_FRAME_KING,
	GAMETYPE_FRAME_SLAYER,
	GAMETYPE_FRAME_ODDBALL,
	GAMETYPE_FRAME_RACE,
	GAMETYPE_FRAME_UNKNOWN
};

static short gametype_picture_frame(long engine)
{
	switch (engine)
	{
	case game_engine_ctf: return GAMETYPE_FRAME_CTF;
	case game_engine_king: return GAMETYPE_FRAME_KING;
	case game_engine_slayer: return GAMETYPE_FRAME_SLAYER;
	case game_engine_oddball: return GAMETYPE_FRAME_ODDBALL;
	case game_engine_race: return GAMETYPE_FRAME_RACE;
	}
	return GAMETYPE_FRAME_UNKNOWN;
}

/* the gametype's description from the tag: a built-in one's own, else its game engine's and teams' */
static boolean gametype_description_text(struct game_variant const *variant, wchar_t *text, short size)
{
	long tag_index = tag_loaded('ustr', GAME_VARIANT_DESCRIPTIONS);
	wchar_t const *string;
	long string_index;

	if (tag_index == NONE)
		return FALSE;
	if ((variant->flags & 1) && (variant->flags >> 8) < NUMBER_OF_XBOX_GAMETYPES)
	{
		string_index = 10 + (variant->flags >> 8);
	}
	else
	{
		switch (variant->game_engine_index)
		{
		case game_engine_ctf: string_index = 0; break;
		case game_engine_slayer: string_index = 2; break;
		case game_engine_oddball: string_index = 4; break;
		case game_engine_king: string_index = 6; break;
		case game_engine_race: string_index = 8; break;
		default: return FALSE;
		}
		string_index += variant->universal_variant.teams ? 1 : 0;
	}
	string = unicode_string_list_get_string(tag_index, (short)string_index);
	if (!string || string == (wchar_t const *)-1)
		return FALSE;
	ustrncpy(text, string, size - 1);
	text[size - 1] = 0;
	return TRUE;
}

/* a gametype's kind and rules, for the description beside a list: its game
engine's name (or its OpenCE gametype's), teams, and what wins */
static void gametype_rules_text(long profile_index, wchar_t *text, short size)
{
	struct game_variant variant;
	struct game_variant_options options;
	wchar_t const *kind;
	long engine;

	text[0] = 0;
	if (!playlist_profile_get(profile_index, &variant))
		return;
	if (!playlist_profile_get_options(profile_index, &options))
		game_variant_options_default(&variant, &options);
	/* port: the tag's description (OpenCE's gametypes have none: theirs follows) */
	if (!game_modes_variant_is_opence(&variant, &options) && gametype_description_text(&variant, text, size))
		return;
	engine = PIN(variant.game_engine_index, 0, 5);
	kind = game_modes_variant_kind_name(&variant, &options);
	switch (game_modes_variant_mode(&variant, &options))
	{
	case _game_mode_infection:
		if (options.time_limit > 0)
			usnprintf(text, size - 1, L"%s\r\nTeams\r\nRound time: %d min", kind, options.time_limit);
		else
			usnprintf(text, size - 1, L"%s\r\nTeams\r\nUntil no human is left", kind);
		break;
	case _game_mode_gun_game:
		usnprintf(text, size - 1, L"%s\r\nFree for all\r\nA kill with each weapon", kind);
		break;
	case _game_mode_headhunter:
	{
		wchar_t const *players = variant.universal_variant.teams ? L"Teams" : L"Free for all";

		if (variant.universal_variant.score_to_win > 0)
			usnprintf(text, size - 1, L"%s\r\n%s\r\nSkulls to win: %ld", kind, players,
				variant.universal_variant.score_to_win);
		else
			usnprintf(text, size - 1, L"%s\r\n%s\r\nNo skull limit", kind, players);
		break;
	}
	default:
		usnprintf(text, size - 1, L"%s\r\n%s\r\nScore to win: %ld", kind ? kind : engine_names[engine],
			variant.universal_variant.teams ? L"Teams" : L"Free for all", variant.universal_variant.score_to_win);
		break;
	}
	text[size - 1] = 0;
}

/* only the PC selector replaces the bank spinner and scroll buttons with tabs */
static boolean gametype_selection_list(struct widget_instance *list)
{
	return list->name && (!strcmp(list->name, "gametype_select_list_2") ||
		!strcmp(list->name, "playlist_select_list")) && pc_menu_tag(list->definition_tag_index);
}

static boolean gametype_list_scrolls(struct widget_instance *list)
{
	return multiplayer.bank_count > GAMETYPE_ROWS && !gametype_selection_list(list) &&
		named(list, "list_item_0_chooser_spinner", 0) != NULL;
}

/* ui_widget.c: whether the row is one of the gametype list's scroll rows right now */
boolean pc_menu_gametype_scroll_row(struct widget_instance *row)
{
	/* port: by place, not name: the second row's definition is named list_item_0 */
	return row && row->parent && gametype_list_scrolls(row->parent) &&
		(sibling_index(row) == 1 || sibling_index(row) == GAMETYPE_ROWS);
}


/* -1: the focus is on the up row, 1: on the down row, 0: neither */
static short gametype_scroll_focused(struct widget_instance *list)
{
	short row = focused_row(list);

	if (!gametype_list_scrolls(list) || row == NONE)
		return 0;
	return row == 1 ? -1 : row == GAMETYPE_ROWS ? 1 : 0;
}

static void gametype_page(short direction)
{
	short count = (short)(GAMETYPE_ROWS - 2);
	short first = (short)PIN(multiplayer.gametype_first + direction * count, 0,
		MAX(0, multiplayer.bank_count - count));

	if (first != multiplayer.gametype_first)
	{
		multiplayer.gametype_first = first;
		ui_play_audio_feedback_sound(SOUND_CURSOR);
	}
}

/* ui_widget.c: a click on a scroll row: the up row pages back, the down row pages on */
void pc_menu_gametype_scroll_click(struct widget_instance *row)
{
	if (!pc_menu_gametype_scroll_row(row))
		return;
	gametype_page((short)(sibling_index(row) == 1 ? -1 : 1));
}

/* "mp profiles list initialize": on the gametype used last */
static boolean gametype_list_initialize(struct widget_instance *list)
{
	struct widget_instance *spinner;
	short last, index;

	multiplayer.gametype_count = ui_widget_port_gametypes(multiplayer.gametypes, MAXIMUM_GAMETYPES, &last);
	gametype_bank_read(multiplayer.gametype_count ? gametype_bank(multiplayer.gametypes[last]) : GAMETYPE_BANK_STANDARD);
	for (index = 0; index < multiplayer.bank_count; index++)
	{
		if (multiplayer.bank[index] == last)
			multiplayer.gametype_chosen = index;
	}
	if (gametype_selection_list(list))
	{
		memset(multiplayer.gametype_frames, 0xFF, sizeof(multiplayer.gametype_frames));
		multiplayer.gametype_first = map_kind_first(multiplayer.gametype_chosen,
			multiplayer.bank_count, menu_map_selection_rows());
		map_kind_focus(list, multiplayer.gametype_first, multiplayer.gametype_chosen);
		return TRUE;
	}
	spinner = named(list, "list_item_0_chooser_spinner", 0);
	{
		/* port: with scroll rows, 8 gametypes a page, from the second row */
		boolean scrolls = gametype_list_scrolls(list);
		short count = scrolls ? (short)(GAMETYPE_ROWS - 2) : GAMETYPE_ROWS;

		multiplayer.gametype_first = (short)PIN(multiplayer.gametype_chosen - count / 2, 0,
			MAX(0, multiplayer.bank_count - count));
		if (spinner)
			spinner->parameters.list.selected_index = multiplayer.bank_shown;
		focus_row(list, (short)((scrolls ? 2 : 1) + multiplayer.gametype_chosen - multiplayer.gametype_first));
	}
	return TRUE;
}

/* a gametype's name, in a row's text (the name's own buffer is longer:
playlist_profile_get_display_name fills MAX_GAMENAME characters) */
static void gametype_display_name(long profile_index, wchar_t *text)
{
	wchar_t name[MAX_GAMENAME];

	text[0] = 0;
	if (playlist_profile_get_display_name(profile_index, name))
	{
		ustrncpy(text, name, ROW_TEXT_LENGTH - 1);
		text[ROW_TEXT_LENGTH - 1] = 0;
	}
}

static void gametype_name(short item, wchar_t *text)
{
	text[0] = 0;
	if (item >= 0 && item < multiplayer.bank_count)
		gametype_display_name(multiplayer.gametypes[multiplayer.bank[item]], text);
}

static boolean gametype_selection_change(struct widget_instance *list, short tab)
{
	short bank = tab < 0 ? (multiplayer.bank_shown + NUMBER_OF_GAMETYPE_BANKS - 1) % NUMBER_OF_GAMETYPE_BANKS :
		tab >= NUMBER_OF_GAMETYPE_BANKS ? (multiplayer.bank_shown + 1) % NUMBER_OF_GAMETYPE_BANKS : tab;

	if (bank != multiplayer.bank_shown)
	{
		gametype_bank_read(bank);
		focus_row(list, multiplayer.bank_count ? 1 : NONE);
		ui_play_audio_feedback_sound(SOUND_CURSOR);
	}
	return TRUE;
}

/* the tag's line breaks within each rule are for the original narrow text box */
static void gametype_selection_rules(struct map_selection_view *view, wchar_t const *name, wchar_t const *rules)
{
	short used = 0;
	size_t title = name ? ustrlen(name) : 0;

	if (title && title < GAMETYPE_DESCRIPTION_LENGTH && rules[title] == L'\r' &&
		!memcmp(name, rules, title * sizeof(wchar_t)))
		rules += title;
	while (*rules && used < NUMBEROF(view->description) - 3)
	{
		wchar_t c = *rules++;

		view->description[used++] = c;
		if ((c == L'.' && *rules && *rules <= L' ') ||
			(c == L'\n' && view->bank == GAMETYPE_BANK_OPENCE))
		{
			view->description[used++] = L'\n';
			view->description[used++] = L'\n';
		}
	}
	view->description[used] = 0;
}

/* reading a saved variant can open a file, so keep its picture for this
visit and read the rules only when the selection changes */
static void gametype_selection_draw(struct widget_instance *list, point2d offset)
{
	struct map_selection_view view = { 0 };
	short chosen = multiplayer.gametype_chosen;
	short rows = menu_map_selection_rows();
	boolean cards = rows == XBOX_SELECTION_CARDS;
	short row;

	view.gametype = TRUE;
	view.bank = multiplayer.bank_shown;
	view.first = multiplayer.gametype_first;
	selection_rows(list, &view, chosen);
	view.count = MIN(view.count, multiplayer.bank_count - view.first);
	for (row = 0; row < view.count; row++)
	{
		short slot = multiplayer.bank[view.first + row];

		if (multiplayer.gametype_frames[slot] == NONE && (rows < GAMETYPE_ROWS || row == view.selected))
		{
			struct game_variant variant;

			multiplayer.gametype_frames[slot] = playlist_profile_get(multiplayer.gametypes[slot], &variant) ?
				gametype_picture_frame(variant.game_engine_index) : GAMETYPE_FRAME_UNKNOWN;
		}
		view.pictures[row] = multiplayer.gametype_frames[slot];
	}
	if (view.selected < 0 || view.selected >= view.count)
	{
		view.selected = NONE;
		ustrncpy(view.description, L"No gametypes in this category.", NUMBEROF(view.description) - 1);
		menu_map_selection_draw(&view, offset);
		return;
	}
	if (cards)
		menu_map_selection_draw(&view, offset);
	for (row = cards ? 0 : view.selected; row < view.count; row++)
	{
		short entry = view.first + row;
		short slot = entry % XBOX_SELECTION_CARDS;
		long profile = multiplayer.gametypes[multiplayer.bank[entry]];

		if (multiplayer.rules_entry[slot] != entry)
		{
			gametype_rules_text(profile, multiplayer.rules[slot], GAMETYPE_DESCRIPTION_LENGTH);
			multiplayer.rules_entry[slot] = entry;
		}
		view.locked = !strcmp(list->name, "playlist_select_list") && ((unsigned long)profile & PLAYLIST_READ_ONLY_BIT) != 0;
		gametype_selection_rules(&view, view.names[row], multiplayer.rules[slot]);
		if (!cards)
		{
			menu_map_selection_draw(&view, offset);
			return;
		}
		menu_map_card_draw(&view, row, offset);
	}
}

/* "gt select list update": the bank shown, its rows (from the second), and
the gametype chosen: its name, picture and rules */
static void gametype_list_update(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct widget_instance *spinner;
	struct widget_instance *row;
	struct widget_instance *widget;
	short row_index = 0, focused = NONE, scroll_focus = 0, count, lead;
	boolean scrolls;

	if (gametype_selection_list(list))
	{
		short entry = map_kind_rows_update(list, &multiplayer.gametype_first, multiplayer.bank_count, gametype_name);

		if (entry != NONE)
			multiplayer.gametype_chosen = entry;
		visible_set(named(description, "gametype_right_item", 0), FALSE);
		profile_name_show(description);
		return;
	}
	spinner = named(list, "list_item_0_chooser_spinner", 0);
	if (spinner && spinner->parameters.list.selected_index != multiplayer.bank_shown)
		gametype_bank_read((short)PIN(spinner->parameters.list.selected_index, 0, NUMBER_OF_GAMETYPE_BANKS - 1));
	/* port: too many gametypes for the rows: the first and last rows scroll, the 8 between hold gametypes */
	scrolls = gametype_list_scrolls(list);
	lead = scrolls ? 1 : 0;
	count = scrolls ? (short)(GAMETYPE_ROWS - 2) : (short)MIN(multiplayer.bank_count, GAMETYPE_ROWS);
	multiplayer.gametype_first = (short)PIN(multiplayer.gametype_first, 0, MAX(0, multiplayer.bank_count - count));
	for (row = list->child; row; row = row->next, row_index++)
	{
		if (row != list->focused_child || row_index < 1 || row_index > GAMETYPE_ROWS)
			continue;
		if (scrolls && row_index == 1)
			scroll_focus = -1;
		else if (scrolls && row_index == GAMETYPE_ROWS)
			scroll_focus = 1;
		else if (row_index - 1 - lead < count)
			focused = (short)(row_index - 1 - lead);
	}
	if (scrolls)
	{
		/* (the d-pad onto a scroll row pages by one and goes back onto the gametype row; the pointer's
		click pages in gametype_choose) */
		if (scroll_focus > 0 && multiplayer.gametype_first + count < multiplayer.bank_count && list_scrolls_at_end())
		{
			multiplayer.gametype_first++;
			ui_play_audio_feedback_sound(SOUND_CURSOR);
			focus_row(list, (short)(lead + count));
			focused = (short)(count - 1);
		}
		else if (scroll_focus < 0 && multiplayer.gametype_first > 0 && list_scrolls_at_end())
		{
			multiplayer.gametype_first--;
			ui_play_audio_feedback_sound(SOUND_CURSOR);
			focus_row(list, (short)(1 + lead));
			focused = 0;
		}
	}
	else if (focused == count - 1 && multiplayer.gametype_first + count < multiplayer.bank_count &&
		list_scrolls_at_end())
	{
		multiplayer.gametype_first++;
		ui_play_audio_feedback_sound(SOUND_CURSOR);
		focus_row(list, (short)focused);
		focused--;
	}
	else if (focused == 0 && multiplayer.gametype_first > 0 && list_scrolls_at_end())
	{
		multiplayer.gametype_first--;
		ui_play_audio_feedback_sound(SOUND_CURSOR);
		focus_row(list, 2);
		focused++;
	}
	if (focused != NONE)
		multiplayer.gametype_chosen = (short)(multiplayer.gametype_first + focused);
	for (row = list->child, row_index = 0; row; row = row->next, row_index++)
	{
		wchar_t text[ROW_TEXT_LENGTH];
		short slot = (short)(row_index - 1 - lead);
		boolean is_scroll = scrolls && (row_index == 1 || row_index == GAMETYPE_ROWS);

		if (row_index < 1 || row_index > GAMETYPE_ROWS)
			continue;
		row->visible = is_scroll || (slot >= 0 && slot < count);
		/* (every row at the same left: the last was 5 units left of the others) */
		row->horizontal_offset = 20;
		gametype_name((short)(multiplayer.gametype_first + slot), text);
		text_set(named(row, "list_item_text", 0), is_scroll ? L"" : text);
		visible_set(named(row, "list_item_text", 0), !is_scroll);
		if (row->animation.number_of_sprite_frames == 2 || row->animation.number_of_sprite_frames == 3)
		{
			row->animation.current_frame_index =
				(!is_scroll && (short)(multiplayer.gametype_first + slot) == multiplayer.gametype_chosen) ? 1 : 0;
		}
		if (named(row, "list_item_arrows", 0))
			named(row, "list_item_arrows", 0)->visible = row == list->focused_child && !is_scroll;
		scroll_button_set(row, "scroll_up_button", is_scroll && row_index == 1, multiplayer.gametype_first > 0);
		scroll_button_set(row, "scroll_down_button", is_scroll && row_index == GAMETYPE_ROWS,
			multiplayer.gametype_first + count < multiplayer.bank_count);
	}
	visible_set(named(description, "locked_gametype_icon", 0), FALSE);
	visible_set(named(description, "gametype_right_item", 0), multiplayer.bank_count > 0);
	if (multiplayer.gametype_chosen < multiplayer.bank_count)
	{
		struct game_variant variant;
		wchar_t text[GAMETYPE_DESCRIPTION_LENGTH];

		gametype_name(multiplayer.gametype_chosen, text);
		text_set(named(description, "gametype_right_name", 0), text);
		if (playlist_profile_get(multiplayer.gametypes[multiplayer.bank[multiplayer.gametype_chosen]], &variant))
		{
			long engine = PIN(variant.game_engine_index, 0, 5);

			if ((widget = named(description, "gametype_right_pic", 0)) != NULL)
				widget->animation.current_frame_index = gametype_picture_frame(engine);
			gametype_rules_text(multiplayer.gametypes[multiplayer.bank[multiplayer.gametype_chosen]], text,
				NUMBEROF(text));
			text_set_length(named(description, "gametype_right_data", 0), text, GAMETYPE_DESCRIPTION_LENGTH);
		}
	}
	profile_name_show(description);
}

/* "mp profile set for game" */
static boolean gametype_choose(struct widget_instance *list)
{
	short scroll;

	gametype_list_update(list);
	/* port: A or a click on a scroll row pages the list; nothing is chosen (FALSE: the screen stays) */
	scroll = gametype_scroll_focused(list);
	if (scroll)
	{
		gametype_page(scroll);
		return FALSE;
	}
	gametype_setup_end();
	if (multiplayer.gametype_chosen >= multiplayer.bank_count)
		return campaign_fail();
	return ui_widget_port_gametype_choose(multiplayer.gametypes[multiplayer.bank[multiplayer.gametype_chosen]]);
}

/* ---- the server settings */

static void game_name_done(char const *text)
{
	short index;

	for (index = 0; text[index] && index < NUMBEROF(multiplayer.game_name) - 1; index++)
		multiplayer.game_name[index] = (wchar_t)(unsigned char)text[index];
	multiplayer.game_name[index] = 0;
}

/* Whether a network game is co-op: a campaign level or a Custom Edition
campaign map, with no game engine (set up by
ui_widget_port_cooperative_level_choose). A Custom Edition map this machine
has not is taken to be one: co-op is the only game with no game engine. */
static boolean game_cooperative(struct network_game const *game)
{
	if (game && mcc_level_name(game->map.name))
		return !game->variant.game_engine_index &&
			(mcc_maps_level_campaign(game->map.name) || mcc_maps_find(game->map.name) == NONE);
	return game && !game->variant.game_engine_index &&
		(custom_edition_maps_level_campaign(game->map.name) ||
		(custom_edition_level_name(game->map.name) && custom_edition_maps_display_index(game->map.name) == NONE));
}

/* the same, for the game this machine is hosting */
static boolean hosting_cooperative(void)
{
	void *server = global_network_game_server_get();

	return server && game_cooperative(network_game_server_get_game(server));
}

/* Server Setup's gametype rows, which co-op hides */
static char const *const server_settings_gametype_rows[] =
{
	"op_game_type", "op_player_options", "op_item_options", "op_vehicle_options", "op_indicator_options",
	"op_team_options",
};

/* the most players a co-op game hosted starts with (maximum_players') */
#define COOPERATIVE_DEFAULT_PLAYERS 16
/* Server Setup's help for co-op's options' rows (CO-OP OPTIONS, VOICE AND
VOTING), PASSWORD's and MAP SHARING's (its help_strings,
tools/port_settings.py) */
#define COOPERATIVE_OPTIONS_HELP 12
#define COOPERATIVE_VOICE_OPTIONS_HELP 13
#define SERVER_PASSWORD_HELP 14
#define MAP_SHARE_OPTIONS_HELP 15
/* (LISTING's PUBLIC on a machine with a publisher key: server_master.c) */
#define SERVER_LISTING_PUBLISHER_HELP 16
#define SPLIT_SCREEN_NAME_HELP 17

/* whether this machine has a publisher key (read as Server Setup opens) */
static boolean server_settings_publisher;
enum { SERVER_SETTINGS_VISIBLE_ROWS = 9 };
static short server_settings_first_row;

/* co-op's EXTRA ENEMIES' choices (network.coop_enemies_mode's values, as
gametype_options' coop_extra_enemies_spinner has them, in this order): its
amount's row is the choice's */
enum
{
	_cooperative_enemies_per_player,
	_cooperative_enemies_multiplier,
	_cooperative_enemies_none,
	NUMBER_OF_COOPERATIVE_ENEMIES_MODES
};

/* co-op's FRIENDLY FIRE's choices (network.coop_friendly_fire's values, as
gametype_options' coop_friendly_fire_spinner and server_start have them, in
this order) */
static short const cooperative_friendly_fire_modes[] =
{
	_friendly_fire_off, _friendly_fire_on, _friendly_fire_shields_only, _friendly_fire_explosives_only
};

/* the most players Server Setup shows and sets: the multiplayer game's, or
the co-op game's (COOPERATIVE_DEFAULT_PLAYERS the first time in each game
hosted: multiplayer_host) */
static short *server_settings_maximum_players_index(void)
{
	short index;

	if (!hosting_cooperative())
		return &multiplayer.maximum_players_index;
	if (!multiplayer.cooperative_maximum_players_set)
	{
		multiplayer.cooperative_maximum_players_index = NUMBEROF(maximum_players) - 1;
		for (index = 0; index < NUMBEROF(maximum_players); index++)
		{
			if (maximum_players[index] == COOPERATIVE_DEFAULT_PLAYERS)
				multiplayer.cooperative_maximum_players_index = index;
		}
		multiplayer.cooperative_maximum_players_set = TRUE;
	}
	return &multiplayer.cooperative_maximum_players_index;
}

/* Server Setup's LISTING, PRIVATE: the multiplayer game's (as
network.host_public started it), or co-op's, saved in network.coop_public */
static boolean server_settings_private(void)
{
	return hosting_cooperative() ? !config_boolean("network.coop_public") : multiplayer.game_private;
}

static void server_settings_private_set(boolean private_game)
{
	if (!hosting_cooperative())
		multiplayer.game_private = private_game;
	else if (private_game != server_settings_private() &&
		!config_write("network.coop_public", private_game ? "false" : "true"))
	{
		platform_log("menus: could not write network.coop_public to config.toml");
	}
}

static void setting_options_each(struct widget_instance *list, boolean save);

/* "server settings init": the game's name (player 1's, else the one given
last), the most players, the gametype's copy (once: the screen is made
again on coming back from an option's screen) */
static boolean server_settings_initialize(struct widget_instance *list)
{
	struct widget_instance *spinner = named(list, "max_players_spinner", 0);

	server_settings_first_row = 0;
	/* (co-op has no gametype to edit) */
	if (!hosting_cooperative())
		gametype_setup_begin();
	if (!multiplayer.game_name[0] && player_ui_get_active_player_profile_index(0) != NONE)
	{
		struct player_profile profile;

		player_ui_get_active_player_profile(0, &profile);
		ustrncpy(multiplayer.game_name, profile.player_name, NUMBEROF(multiplayer.game_name) - 1);
	}
	if (spinner)
		spinner->parameters.list.selected_index = *server_settings_maximum_players_index();
	/* (PUBLIC or PRIVATE: this game's; the screen is made again on coming
	back from an option's screen) */
	if ((spinner = named(list, "listing_spinner", 0)) != NULL)
		spinner->parameters.list.selected_index = server_settings_private() ? 1 : 0;
	p2p_set_hosting_public(multiplayer.mode == _multiplayer_mode_host_internet && !server_settings_private());
	{
		unsigned char public_key[SERVER_MASTER_PUBLIC_KEY_SIZE];
		char key_id[2 * SERVER_MASTER_KEY_ID_SIZE + 1];

		server_settings_publisher = server_master_publisher(public_key, key_id) != 0;
	}
	return TRUE;
}

static void wide_to_text(wchar_t const *wide, char *text, short size)
{
	short index;

	for (index = 0; wide[index] && index < size - 1; index++)
		text[index] = wide[index] < 0x80 ? (char)wide[index] : '?';
	text[index] = 0;
}

/* Keep the native row art, text and hit area together as the focus moves.
Offscreen options stay in the list so the d-pad, wheel and touch can reach them. */
static void server_settings_place_rows(struct widget_instance *list)
{
	enum { row_pitch = 30, first_top = 73 };
	struct widget_instance *row;
	short count = 0, focused = NONE, index = 0;

	for (row = list->child; row && row->next; row = row->next)
	{
		if (!row->visible)
			continue;
		if (row == list->focused_child)
			focused = count;
		count++;
	}
	if (focused != NONE)
		server_settings_first_row = PIN(server_settings_first_row,
			focused - SERVER_SETTINGS_VISIBLE_ROWS + 1, focused);
	server_settings_first_row = (short)PIN(server_settings_first_row, 0, MAX(0, count - SERVER_SETTINGS_VISIBLE_ROWS));
	for (row = list->child; row && row->next; row = row->next)
	{
		short place;

		if (!row->visible)
			continue;
		place = index++ - server_settings_first_row;
		row->vertical_offset = place >= 0 && place < SERVER_SETTINGS_VISIBLE_ROWS ? (short)(first_top + place * row_pitch) : -480;
	}
	visible_set(named(list->parent, "scroll_up_arrow", 0), server_settings_first_row > 0);
	visible_set(named(list->parent, "scroll_down_arrow", 0), server_settings_first_row + SERVER_SETTINGS_VISIBLE_ROWS < count);
}

/* A click on a scroll arrow focuses the next option beyond the visible rows. */
struct widget_instance *pc_menu_setup_scroll_target(struct widget_instance *arrow)
{
	struct widget_instance *list, *row;
	short index = 0, wanted;

	if (!arrow->parent || strcmp(arrow->parent->name, "server_settings_screen"))
		return NULL;
	if (!strcmp(arrow->name, "scroll_up_arrow"))
		wanted = server_settings_first_row - 1;
	else if (!strcmp(arrow->name, "scroll_down_arrow"))
		wanted = server_settings_first_row + SERVER_SETTINGS_VISIBLE_ROWS;
	else
		return NULL;
	if (!pc_menu_tag(arrow->definition_tag_index))
		return NULL;
	list = named(arrow->parent, "options_menu", 0);
	for (row = list ? list->child : NULL; row && row->next; row = row->next)
	{
		if (row->visible && index++ == wanted)
			return row;
	}
	return NULL;
}

/* "server settings update" */
static void server_settings_update(struct widget_instance *list)
{
	struct widget_instance *spinner = named(list, "max_players_spinner", 0);
	struct widget_instance *row = named(list, "op_server_name", 0);
	char text[TEXT_FIELD_LENGTH];
	boolean local = multiplayer.mode == _multiplayer_mode_split_screen;

	visible_set(named(list, "op_max_players", 0), !local);
	visible_set(named(list, "op_invite", 0), !local);
	visible_set(named(list, "op_map_share_options", 0), !local);
	if (spinner && !local)
		*server_settings_maximum_players_index() = (short)PIN(spinner->parameters.list.selected_index, 0,
			NUMBEROF(maximum_players) - 1);
	wide_to_text(multiplayer.game_name, text, sizeof(text));
	text_field_show(named(list, "server_name_value", 0), text, text_field_editing(row));
	if (multiplayer.mode != _multiplayer_mode_host_internet)
		snprintf(text, sizeof(text), "NONE: A LAN GAME");
	else if (!config_boolean("network.online"))
		snprintf(text, sizeof(text), "INTERNET PLAY IS OFF (SETTINGS)");
	else if (!p2p_invite_link(text, sizeof(text)))
		snprintf(text, sizeof(text), "MADE WHEN THE GAME STARTS");
	text_field_show(named(list, "invite_value", 0), text, FALSE);
	{
		wchar_t type[ROW_TEXT_LENGTH];

		gametype_setup_type(type);
		text_set(named(list, "game_type_value", 0), type);
	}
	settings_help(list);
	{
		boolean cooperative = hosting_cooperative();
		short row;

		for (row = 0; row < NUMBEROF(server_settings_gametype_rows); row++)
			visible_set(named(list, server_settings_gametype_rows[row], 0), !cooperative);
		/* co-op's options in their place, rows opening their screens
		(tools/port_settings.py's COOP_SETUP_SCREENS), each its help */
		{
			struct widget_instance *help = list->parameters.list.extended_description;

			visible_set(named(list, "op_coop_options", 0), cooperative);
			visible_set(named(list, "op_voice_options", 0), cooperative);
			if (local && help && list->focused_child == named(list, "op_server_name", 0))
				help->parameters.text_box.string_list_index = SPLIT_SCREEN_NAME_HELP;
			else if (help && list->focused_child == named(list, "op_coop_options", 0))
				help->parameters.text_box.string_list_index = COOPERATIVE_OPTIONS_HELP;
			else if (help && list->focused_child == named(list, "op_voice_options", 0))
				help->parameters.text_box.string_list_index = COOPERATIVE_VOICE_OPTIONS_HELP;
			/* (MAP SHARING's, any game's: map_share.c) */
			else if (help && list->focused_child == named(list, "op_map_share_options", 0))
				help->parameters.text_box.string_list_index = MAP_SHARE_OPTIONS_HELP;
		}
	}
	/* LISTING (an internet game's): PUBLIC, listed in everyone's server
	browser, or PRIVATE, for this game. Its help is its choice's */
	visible_set(named(list, "op_listing", 0), multiplayer.mode == _multiplayer_mode_host_internet &&
		config_boolean("network.online") && config_boolean("network.public_lobby"));
	if ((spinner = named(list, "listing_spinner", 0)) != NULL && named(list, "op_listing", 0) &&
		named(list, "op_listing", 0)->visible)
	{
		boolean public = spinner->parameters.list.selected_index == 0;
		struct widget_instance *help = list->parameters.list.extended_description;

		server_settings_private_set(!public);
		p2p_set_hosting_public(public);
		/* (PUBLIC: through the brokers, and the master servers too with a
		publisher key) */
		if (help && list->focused_child == named(list, "op_listing", 0))
		{
			help->parameters.text_box.string_list_index = public && server_settings_publisher ?
				SERVER_LISTING_PUBLISHER_HELP : (short)(10 + spinner->parameters.list.selected_index);
		}
	}
	/* PASSWORD (a PUBLIC internet game's): its stars, NONE if it has none */
	row = named(list, "op_password", 0);
	visible_set(row, named(list, "op_listing", 0) && named(list, "op_listing", 0)->visible &&
		!server_settings_private());
	if (row && !row->visible && text_field_editing(row))
		text_field_end(FALSE);
	if (row && row->visible)
	{
		struct widget_instance *help = list->parameters.list.extended_description;
		short index;

		for (index = 0; multiplayer.game_password[index] && index < (short)sizeof(text) - 1; index++)
			text[index] = '*';
		text[index] = 0;
		text_field_show(named(list, "password_value", 0), index ? text : "NONE", text_field_editing(row));
		if (help && list->focused_child == row)
			help->parameters.text_box.string_list_index = SERVER_PASSWORD_HELP;
	}
	server_settings_place_rows(list);
}

static void server_password_done(char const *text)
{
	snprintf(multiplayer.game_password, sizeof(multiplayer.game_password), "%s", text);
}

/* "ss edit server password" (its row's A: begins, or ends) */
static boolean server_password_edit(struct widget_instance *row)
{
	if (text_field_editing(row))
	{
		text_field_end(TRUE);
		return TRUE;
	}
	text_field_begin_masked(row, multiplayer.game_password, PASSWORD_LENGTH, server_password_done);
	return TRUE;
}

/* "ss edit server name" (its row's A: begins, or ends) */
static boolean server_name_edit(struct widget_instance *row)
{
	char text[TEXT_FIELD_LENGTH];

	if (text_field_editing(row))
	{
		text_field_end(TRUE);
		return TRUE;
	}
	wide_to_text(multiplayer.game_name, text, sizeof(text));
	text_field_begin(row, text, NUMBEROF(multiplayer.game_name) - 1, game_name_done);
	return TRUE;
}

/* "ss copy invite" */
static boolean invite_copy(void)
{
	char link[TEXT_FIELD_LENGTH];

	if (!p2p_invite_link(link, sizeof(link)))
		return campaign_fail();
	platform_clipboard_set(link);
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	return TRUE;
}

/* "ss start game": the settings given the server, then the lobby */
/* the co-op game's settings, as CO-OP OPTIONS left them in config.toml
(network.coop_friendly_fire, in cooperative_friendly_fire_modes' order,
network.coop_player_collisions and network.coop_ally_friendly_fire), given
the game's server: Server Setup's START, and a dedicated server's co-op
entry (server_director.c's server_apply_entry) */
void ui_widget_port_cooperative_settings_apply(void)
{
	static char const *const friendly_fire_names[] = { "off", "on", "shields_only", "explosives_only" };
	char const *friendly_fire = config_string("network.coop_friendly_fire");
	short index;

	multiplayer.cooperative_friendly_fire = _friendly_fire_on;
	for (index = 0; friendly_fire && index < (short)NUMBEROF(friendly_fire_names); index++)
	{
		if (!strcmp(friendly_fire, friendly_fire_names[index]))
			multiplayer.cooperative_friendly_fire = cooperative_friendly_fire_modes[index];
	}
	multiplayer.cooperative_no_player_collisions = !config_boolean("network.coop_player_collisions");
	network_game_server_port_set_cooperative_friendly_fire(multiplayer.cooperative_friendly_fire);
	network_game_server_port_set_cooperative_player_collisions(!multiplayer.cooperative_no_player_collisions);
	network_game_server_port_set_cooperative_ally_friendly_fire(config_boolean("network.coop_ally_friendly_fire"));
}

static boolean server_start(void)
{
	if (text_field_editing(NULL))
		text_field_end(TRUE);
	/* (a LAN game's player limit must not keep a local controller or bot out) */
	network_game_server_port_set_settings(multiplayer.game_name,
		multiplayer.mode == _multiplayer_mode_split_screen ? HALO_PORT_MAXIMUM_NETWORK_PLAYERS :
		maximum_players[PIN(*server_settings_maximum_players_index(), 0, NUMBEROF(maximum_players) - 1)]);
	/* (its listing's password: a PUBLIC internet game's, else none) */
	p2p_set_hosting_password(multiplayer.mode == _multiplayer_mode_host_internet && !server_settings_private() ?
		multiplayer.game_password : NULL);
	/* the gametype as Server Setup's options left it (co-op keeps its own,
	and its FRIENDLY FIRE) */
	if (hosting_cooperative())
	{
		gametype_setup_end();
		ui_widget_port_cooperative_settings_apply();
	}
	else if (!gametype_setup_apply())
		return campaign_fail();
	return global_network_game_server_get() != NULL;
}

/* ---- the browser (Join Game > Server Browser, LAN, Direct Link): the
games found on the LAN, or (Direct Link) from internet play's peers
(reached by an invite link, the clipboard, or Discord) */

static boolean game_from_peer(struct advertised_game const *game)
{
	unsigned long address;

	return p2p_peer_address(game->xnaddr + 2, &address) != 0;
}

/* (network_test.c's probe) whether the client's advertised game at the
index is a peer's (game_from_peer) */
boolean menu_advertised_game_from_peer(long index)
{
	void *client = global_network_game_client_get();
	struct advertised_game *games = client ? network_game_client_get_available_games(client) : NULL;

	return games && index >= 0 && index < MAXIMUM_ADVERTISED_GAMES && game_from_peer(&games[index]);
}

static boolean advertised_in_progress(struct advertised_game *game)
{
	return network_game_client_advertised_game_in_progress(global_network_game_client_get(), game);
}

static short browser_row_index(struct widget_instance *row)
{
	return row && !strncmp(row->name, "server_item_", 12) ? (short)(atoi(row->name + 12) - 1) : NONE;
}

/* ui_widget.c: unavailable campaign levels */
boolean pc_menu_text_color(struct widget_instance *widget, real_argb_color *color)
{
	short campaign_row, level;
	unsigned long rgba;

	if (widget->parent && widget->parent->parent && !strcmp(widget->name, "list_item_text") &&
		!strcmp(widget->parent->parent->name, "solo_level_select_list") &&
		!strncmp(widget->parent->name, "list_item_", 10) && level_list.kind == MAP_KIND_SINGLEPLAYER)
	{
		campaign_row = (short)atoi(widget->parent->name + 10);
		if (campaign_row > 0 && campaign_row < MAXIMUM_ROWS)
		{
			level = (short)(level_list.first + campaign_row - 1);
			if (level >= 0 && level < NUMBER_OF_SINGLE_PLAYER_LEVELS && !campaign.levels[level].available)
			{
				rgba = 0x0C3D70FFUL;
				color->red = (real)((rgba >> 24) & 0xFF) / 255.0f;
				color->green = (real)((rgba >> 16) & 0xFF) / 255.0f;
				color->blue = (real)((rgba >> 8) & 0xFF) / 255.0f;
				return TRUE;
			}
		}
	}
	return FALSE;
}

/* a bar of buttons' focus, off one hidden: on its first one shown */
static void focus_off_hidden(struct widget_instance *bar)
{
	struct widget_instance *button;
	short button_index = 0;

	for (button = bar && bar->focused_child && !bar->focused_child->visible ? bar->child : NULL; button;
		button = button->next, button_index++)
	{
		if (button->visible)
		{
			bar->focused_child = button;
			bar->parameters.list.selected_index = button_index;
			break;
		}
	}
}

/* Move focus off a row whose game disappeared. */
static void browser_focus(struct widget_instance *list)
{
	char const *const choices[] = { "server_item_1", "join_game_button_bar" };
	struct widget_instance *focused = list->focused_child;
	short index;

	focus_off_hidden(named(list, "join_game_button_bar", 0));
	if (focused && focused->visible && !focused->disabled)
		return;
	for (index = 0; index < NUMBEROF(choices); index++)
	{
		struct widget_instance *child;
		short child_index = 0;

		for (child = list->child; child; child = child->next, child_index++)
		{
			if (!strcmp(child->name, choices[index]) && child->visible)
			{
				list->focused_child = child;
				list->parameters.list.selected_index = child_index;
				return;
			}
		}
	}
}

static void lobby_browser_begin(void);

/* "gamespy screen init": the mode's title and parts; the games' client */
static boolean browser_initialize(struct widget_instance *screen, struct event_record *event,
	boolean *widget_deleted)
{
	char const *const titles[] = { "header_server_browser", "header_lan", "header_direct_link" };
	struct widget_instance *list = named(screen, "join_game_items_list", 0);
	struct widget_instance *button = named(screen, "button_clipboard", 0);
	boolean direct = multiplayer.mode == _multiplayer_mode_direct_link;
	short index;

	/* (opening the system link screen directly defaults to LAN) */
	if (!strcmp(screen->name, "server_browser_screen"))
		multiplayer.mode = _multiplayer_mode_server_browser;
	else if (!direct)
		multiplayer.mode = _multiplayer_mode_lan;
	server_browser_initialize(screen);
	visible_set(named(screen, "header_internet", 0), FALSE);
	for (index = 0; index < NUMBEROF(titles); index++)
		visible_set(named(screen, titles[index], 0), index == multiplayer.mode);
	visible_set(named(screen, "button_refresh", 0), multiplayer.mode == _multiplayer_mode_server_browser);
	visible_set(button, multiplayer.mode == _multiplayer_mode_direct_link);
#ifndef HALO_WEB
	if (button && multiplayer.mode == _multiplayer_mode_lan)
	{
		visible_set(button, TRUE);
		button->parameters.text_box.string_list_index = 1;
	}
#endif
	if (list)
	{
		struct widget_instance *surface = named(list, "browser_surface", 0);

		if (surface)
			surface->disabled = TRUE;
		browser_focus(list);
	}
	lobby_browser_begin();
	return ui_widget_port_browse(screen, event, widget_deleted);
}

/* a scenario's name without its path */
static char const *scenario_name(char const *path)
{
	char const *name = strrchr(path, '\\');

	return name ? name + 1 : path;
}

/* the campaign level whose scenario a path or name is (a network co-op
game's map), else NONE */
static short campaign_level_of(char const *map_name)
{
	short level;

	if (mcc_level_name(map_name))
		return NONE;

	/* (a Custom Edition map, custom_maps\a30, is never one) */
	if (custom_edition_level_name(map_name))
		return NONE;
	for (level = 0; level < NUMBER_OF_SINGLE_PLAYER_LEVELS; level++)
	{
		if (!_stricmp(scenario_name(main_get_solo_level_name(level)), scenario_name(map_name)))
			return level;
	}
	return NONE;
}

/* a game's type as the browsers and lobby show it: its engine's name, or
CO-OP for one with none (network co-op: ui_widget_port_cooperative_level_choose) */
static wchar_t const *game_type_name(long engine_type)
{
	return engine_type == 0 ? L"CO-OP" : engine_names[PIN(engine_type, 0, 5)];
}

/* ... or its OpenCE gametype's kind (its advertisement's or listing's:
game_modes.h), "HC" for Hardcore in the browsers' narrow column */
static wchar_t const *game_kind_name(long engine_type, byte kind, boolean abbreviated)
{
	wchar_t const *name = game_modes_kind_name(engine_type, kind, abbreviated);

	return name ? name : game_type_name(engine_type);
}

/* an advertised (LAN, Direct Link) game's kind */
static byte advertised_game_kind(struct advertised_game *game)
{
	return network_game_client_advertised_game_kind(global_network_game_client_get(), game);
}

/* a map's name as the menus show it (a campaign level's too, hosted as
network co-op; its scenario's name, if not one of theirs), from its
scenario's path or name */
static void map_display_name(char const *map_name, wchar_t *text)
{
	char const *const *names;
	short index;
	short count = xbox_multiplayer_map_count(ui_widget_port_multiplayer_maps(&names, NULL));

	if (mcc_level_name(map_name))
	{
		short mcc_index = mcc_maps_find(map_name);

		if (mcc_index != NONE)
			ustrncpy(text, mcc_maps_name(mcc_index), ROW_TEXT_LENGTH - 1);
		else
		{
			for (index = 0; map_name[index] && index < ROW_TEXT_LENGTH - 1; index++)
				text[index] = (wchar_t)(unsigned char)map_name[index];
			text[index] = 0;
		}
		text[ROW_TEXT_LENGTH - 1] = 0;
		return;
	}

	/* (a Custom Edition map's, if this machine has it: custom_edition_maps.c) */
	if (custom_edition_level_name(map_name))
	{
		short display_index = custom_edition_maps_display_index(map_name);
		wchar_t const *name = display_index != NONE ? custom_edition_maps_name(display_index) : NULL;

		if (name)
		{
			ustrncpy(text, name, ROW_TEXT_LENGTH - 1);
			text[ROW_TEXT_LENGTH - 1] = 0;
			return;
		}
		map_name = scenario_name(map_name);
		count = 0;
	}
	for (index = 0; index < count; index++)
	{
		if (!_stricmp(scenario_name(names[index]), scenario_name(map_name)))
		{
			string_get("pc\\main_menu\\mp_map_list", index, text);
			return;
		}
	}
	if ((index = campaign_level_of(map_name)) != NONE)
	{
		string_get("pc\\main_menu\\map_list", index, text);
		return;
	}
	for (index = 0; map_name[index] && index < ROW_TEXT_LENGTH - 1; index++)
		text[index] = (wchar_t)(unsigned char)map_name[index];
	text[index] = 0;
}

/* (what Discord shows: discord_presence.c) */
void menus_map_display_name(char const *map_name, wchar_t *text, short size)
{
	wchar_t name[ROW_TEXT_LENGTH];

	if (mcc_maps_playing_title(map_name, text, size)) return;
	map_display_name(map_name, name);
	ustrncpy(text, name, size - 1);
	text[size - 1] = 0;
}

/* ---- Join Game > Server Browser: internet play's public games (their
hosts' listings, p2p_lobby.c: the brokers' player-hosted games and the
master servers' dedicated servers, master_list.c). Joining one joins its
invite (as Direct Link's PASTE LINK). Once the tunnel connects, ask that
host for its game and open the lobby before the next widget update.

The category below the rows, the Filters screen and the column titles
choose and sort the games (network.browser_*). A game of an incompatible
version is shown greyed, NEWER or OLDER, and is not joined. The line below the rows
says where the chosen game was listed and, while it is joined, how the join
goes (p2p_join_progress); the error panel covers the list when nothing can
be listed */

#define LOBBY_BROWSER_GAMES 256
/* milliseconds: a host not reached in this long is given up (p2p's own
wait is longer) */
#define LOBBY_BROWSER_JOIN_TIMEOUT 30000
#define BROWSER_MAP_HINT_LIFETIME 300000
/* how long the browser looks before it says it found none, and shows a
join that failed; and before it says nothing answers */
#define LOBBY_BROWSER_LOOK_TIME 6000
#define LOBBY_BROWSER_FAILED_TIME 8000
#define LOBBY_BROWSER_UNREACHABLE_TIME 15000
/* the longest the line below the rows says it is refreshing */
#define LOBBY_BROWSER_REFRESH_TIME 10000
/* the line below the rows: two rows' worth */
#define TICKER_TEXT_LENGTH (ROW_TEXT_LENGTH * 2)
/* the browser's words (tools/port_settings.py's BROWSER_WORDS, in order) */
#define BROWSER_WORDS "pc\\main_menu\\multiplayer_type_select\\join_game\\browser_words"
enum
{
	_browser_word_asking,
	_browser_word_answered,
	_browser_word_connected,
	_browser_word_no_answer,
	_browser_word_no_route,
	_browser_word_refused_full,
	_browser_word_refused_closed,
	_browser_word_refused_banned,
	_browser_word_refused_password,
	_browser_word_refused_version,
	_browser_word_refused_token,
	_browser_word_strict_nat,
	_browser_word_online_off,
	_browser_word_lobby_off,
	_browser_word_looking,
	_browser_word_newer_games,
	_browser_word_none_found,
	_browser_word_none_match,
	_browser_word_masters_down,
	_browser_word_joining,
	_browser_word_newer,
	_browser_word_older,
	_browser_word_failed,
	_browser_word_live,
	_browser_word_closed,
	_browser_word_error_online_off,
	_browser_word_error_unreachable,
	_browser_word_refused_name,
	_browser_word_refused_vpn,
	_browser_word_refused_vpn_blocked,
	_browser_word_refused_link,
	_browser_word_refused_link_age,
	_browser_word_refused_link_in_use,
	_browser_word_refused_vpn_master,
	_browser_word_refused_address_full,
	_browser_word_refreshing,
	_browser_word_no_favourites,
	_browser_word_favourites_full,
	_browser_word_favourites_failed,
};

/* the words p2p_join_progress gives a join that failed, and the browser's
for each */
static struct
{
	char const *reason;
	short word;
} const join_failures[] =
{
	{ "no_answer", _browser_word_no_answer },
	{ "no_route", _browser_word_no_route },
	{ "full", _browser_word_refused_full },
	{ "closed", _browser_word_refused_closed },
	{ "banned", _browser_word_refused_banned },
	{ "name", _browser_word_refused_name },
	{ "vpn", _browser_word_refused_vpn },
	{ "vpn_blocked", _browser_word_refused_vpn_blocked },
	{ "link", _browser_word_refused_link },
	{ "link_age", _browser_word_refused_link_age },
	{ "link_in_use", _browser_word_refused_link_in_use },
	{ "vpn_master", _browser_word_refused_vpn_master },
	{ "address_full", _browser_word_refused_address_full },
	{ "password", _browser_word_refused_password },
	{ "version", _browser_word_refused_version },
	{ "token", _browser_word_refused_token },
};

static struct
{
	char const *name;
	short order;
} const sort_headers[] =
{
	{ "browser_server_name", P2P_LOBBY_SORT_NAME },
	{ "browser_map", P2P_LOBBY_SORT_MAP },
	{ "browser_type", P2P_LOBBY_SORT_TYPE },
	{ "browser_players", P2P_LOBBY_SORT_PLAYERS },
	{ "browser_bots", P2P_LOBBY_SORT_BOTS },
	{ "browser_ping", P2P_LOBBY_SORT_PING },
};

static struct
{
	char const *setting;
	wchar_t const *label;
} const browser_sources[NUMBER_OF_P2P_LOBBY_SOURCES] =
{
	{ "all", L"ALL GAMES" },
	{ "favourites", L"FAVOURITES" },
	{ "bots", L"BOTS" },
	{ "humans", L"HUMANS ONLY" },
	{ "dedicated", L"DEDICATED" },
	{ "players", L"P2P GAMES" },
	{ "coop", L"CO-OP" },
};

/* A legacy listing only names the map. Keep its format for a short time
after leaving the preview, even though closing the browser clears the list. */
struct browser_map_hint
{
	byte key[P2P_LISTING_KEY_HASH_SIZE];
	char map[P2P_LISTING_MAP_SIZE + 1];
	byte format;
	unsigned long learned;
};

static struct
{
	struct p2p_listing games[LOBBY_BROWSER_GAMES];
	struct p2p_local_game local[MAXIMUM_ADVERTISED_GAMES];
	/* A system link machine gets a new identifier each time OpenCE starts. */
	char local_favourites[4097];
	struct browser_view view;
	/* the games shown (of those found), the first on the rows, the one last
	focused (Join's) */
	short count, found, first, chosen;
	/* the game to follow when toggling its star moves it to another row */
	char changed_favourite[2 * P2P_LISTING_KEY_HASH_SIZE + 1];
	/* whether it has shown a game (the first has the focus) */
	boolean shown;
	unsigned long begin_time;
	/* the order (network.browser_sort's); the source the tab showed */
	short order;
	boolean reverse;
	short source;
	/* the error panel was shown since the browser opened */
	boolean error_shown;
	/* The selected listing can move or disappear while its invite connects. */
	boolean joining;
	unsigned long search_address, search_attempt;
	struct browser_map_hint selected_map;
	struct browser_map_hint hints[16];
	short next_hint;
	unsigned char identifier[6];
	char name[P2P_LISTING_NAME_SIZE + 1];
	unsigned long join_time;
	short controller;
	/* whether the game joined is a dedicated server's (the lobby's line) */
	boolean joining_dedicated;
	/* A host can refuse the join after the browser closes. */
	boolean refusal_watched;
	/* the last that failed, when, and why (a _browser_word_*) */
	char failed_name[P2P_LISTING_NAME_SIZE + 1];
	unsigned long failed_time;
	short failed_word;
	/* a game with a password chosen: the password screen's (its own copy:
	the rows' are read again each frame), and a join it began, which the
	browser takes up again as it comes back */
	struct p2p_listing password_game;
	boolean password_joined;
} lobby_browser;

/* whether the game this machine joined last is a dedicated server's: its
advertisement's flag, or its listing's (the lobby's line, lobby_update) */
static boolean lobby_joined_dedicated;

static void lobby_dedicated_set(struct advertised_game *game, boolean listed)
{
	void *client = global_network_game_client_get();

	lobby_joined_dedicated = listed ||
		(game && client && network_game_client_advertised_game_dedicated(client, game));
}

/* one of the browser's words, of up to length characters */
static void browser_word(short word, wchar_t *text, short length)
{
	words_get(BROWSER_WORDS, word, text, length);
}

/* the word appended to the text (of size characters) */
static void text_append(wchar_t *text, short size, wchar_t const *word)
{
	size_t length = ustrlen(text);

	if ((short)length < size - 1)
		usnprintf(text + length, size - 1 - length, L"%s", word);
	text[size - 1] = 0;
}

/* the row of the browser's chosen game, NONE if it is not on the rows */
static short browser_chosen_row(void)
{
	short row = lobby_browser.chosen - lobby_browser.first;

	return lobby_browser.chosen < lobby_browser.count && row >= 0 && row < BROWSER_ROWS ? row : NONE;
}

/* the word of a join's failure (p2p_join_progress's reason), NONE if none */
static short join_failure_word(char const *reason)
{
	short index;

	for (index = 0; index < NUMBEROF(join_failures); index++)
	{
		if (!strcmp(reason, join_failures[index].reason))
			return join_failures[index].word;
	}
	return NONE;
}

static void lobby_browser_begin(void)
{
	int reverse;

	lobby_browser.count = 0;
	lobby_browser.found = 0;
	lobby_browser.first = 0;
	lobby_browser.chosen = 0;
	lobby_browser.shown = FALSE;
	lobby_browser.changed_favourite[0] = 0;
	lobby_browser.error_shown = FALSE;
	lobby_browser.source = P2P_LOBBY_SOURCE_ALL;
	if (multiplayer.mode == _multiplayer_mode_server_browser)
	{
		short i;
		char const *source = config_string("network.browser_source");

		for (i = 0; i < NUMBEROF(browser_sources); i++)
			if (!strcmp(source, browser_sources[i].setting))
				lobby_browser.source = i;
	}
	lobby_browser.order = (short)p2p_lobby_sort_parse(config_string("network.browser_sort"), &reverse);
	lobby_browser.reverse = reverse != 0;
	/* (going on with the join the password screen began) */
	lobby_browser.joining = multiplayer.mode == _multiplayer_mode_server_browser && lobby_browser.password_joined;
	lobby_browser.password_joined = FALSE;
	lobby_browser.begin_time = system_milliseconds();
	if (multiplayer.mode != _multiplayer_mode_server_browser)
	{
		lobby_browser.failed_time = 0;
		return;
	}
	/* (the host's game refused the join posted last time: why, now) */
	if (lobby_browser.refusal_watched)
	{
		char reason[16];
		int stage;
		short word;

		lobby_browser.refusal_watched = FALSE;
		p2p_join_progress(&stage, reason, sizeof(reason));
		word = stage == P2P_JOIN_FAILED ? join_failure_word(reason) : NONE;
		if (word != NONE)
		{
			csmemcpy(lobby_browser.failed_name, lobby_browser.name, sizeof(lobby_browser.failed_name));
			lobby_browser.failed_word = word;
			lobby_browser.failed_time = lobby_browser.begin_time ? lobby_browser.begin_time : 1;
		}
	}
	p2p_lobby_browse(TRUE);
}

static void browser_stop_join(void)
{
	if (lobby_browser.search_address)
	{
		network_game_client_direct_stop();
		lobby_browser.search_address = 0;
	}
	lobby_browser.joining = FALSE;
}

/* "gamespy screen dispose" */
static void lobby_browser_end(void)
{
	menu_map_previews_dispose(MENU_PREVIEW_BROWSER);
	browser_stop_join();
	if (multiplayer.mode == _multiplayer_mode_server_browser)
		p2p_lobby_browse(FALSE);
}

static void text_to_wide(char const *text, wchar_t *wide, short size)
{
	short index;

	for (index = 0; text[index] && index < size - 1; index++)
		wide[index] = (wchar_t)(unsigned char)text[index];
	wide[index] = 0;
}

/* a master server's region label as shown, in capitals (EU, NA-E) */
static void region_to_wide(char const *region, wchar_t *wide, short size)
{
	short index;

	text_to_wide(region, wide, size);
	for (index = 0; wide[index]; index++)
	{
		if (wide[index] >= 'a' && wide[index] <= 'z')
			wide[index] = (wchar_t)(wide[index] - 'a' + 'A');
	}
}

/* the games whose names are valid, as a host keeps the names of the
machines and players that join it (network_game_server_clean_name): each
name cleaned (player_name_clean), and a game whose name has nothing left
that names it left out; returns how many are left */
static short lobby_browser_valid_games(struct p2p_listing *games, short count, int policy)
{
	short read;
	short written = 0;

	for (read = 0; read < count; read++)
	{
		wchar_t name[P2P_LISTING_NAME_SIZE + 1];
		short index;

		/* (a master can also list a player-hosted game) */
		if ((policy == _master_listings_masters && !games[read].master) ||
			(policy == _master_listings_brokers && games[read].master))
		{
			continue;
		}
		if (games[read].network_version == 0x4635 ||
			games[read].network_version == 0x4636 ||
			(games[read].kind & ~0x80) == 0x46)
		{
			continue;
		}
		text_to_wide(games[read].name, name, NUMBEROF(name));
		if (!player_name_clean(name, NUMBEROF(name)))
			continue;
		/* (ASCII still: the listing's names are) */
		for (index = 0; name[index]; index++)
			games[read].name[index] = (char)name[index];
		games[read].name[index] = 0;
		if (written != read)
			games[written] = games[read];
		written++;
	}
	return written;
}

/* a CE file name can identify a local map. An MCC display title alone
cannot identify a Workshop item, even if it matches an Xbox scenario */
static char const *browser_map_level(char const *map, int format)
{
	if (format == P2P_MAP_CE)
	{
		short index = custom_edition_maps_find_name(map);

		return index == NONE ? NULL : custom_edition_maps_level_name(index);
	}
	if (format == P2P_MAP_MCC)
		return NULL;
	return map;
}

/* the internet listing can end in the middle of a name. Only use a
complete CE filename for a picture, never a remembered format or title */
static char const *browser_ce_preview(char const *map, int format)
{
	return format == P2P_MAP_CE && strlen(map) < P2P_LISTING_MAP_SIZE ? map : NULL;
}

static int lobby_browser_map_state(char const *map, int format)
{
	char const *level = browser_map_level(map, format);

	if (level && (format == P2P_MAP_CE || menu_map_display_index(level) != NONE))
		return P2P_LOBBY_MAP_INSTALLED;
	if ((format == P2P_MAP_CE || custom_edition_level_name(map)) && config_boolean("network.map_download"))
		return P2P_LOBBY_MAP_DOWNLOADABLE;
	return P2P_LOBBY_MAP_MISSING;
}

static char const *browser_favourites(void)
{
	return multiplayer.mode == _multiplayer_mode_server_browser ?
		config_string("network.browser_favourites") : lobby_browser.local_favourites;
}

static void lobby_browser_choices(struct p2p_lobby_choices *choices)
{
	static char const *const engines[] = { "any", "ctf", "slayer", "oddball", "king", "race" };
	char const *maps = config_string("network.browser_maps");
	char const *engine = config_string("network.browser_gametype");
	short index;

	choices->source = lobby_browser.source;
	choices->favourites = browser_favourites();
	choices->show_empty = config_boolean("network.browser_show_empty");
	choices->show_full = config_boolean("network.browser_show_full");
	choices->engine_type = 0;
	for (index = 0; index < NUMBEROF(engines); index++)
	{
		if (!strcmp(engine, engines[index]))
			choices->engine_type = index;
	}
	choices->maps = !strcmp(maps, "no") ? P2P_LOBBY_MAPS_NO :
		!strcmp(maps, "downloadable") ? P2P_LOBBY_MAPS_DOWNLOADABLE : P2P_LOBBY_MAPS_YES;
}

/* A host broadcasts at most once per 250 ms and echoes just one searcher's
nonce. A search from a temporary port also gets its own reply on older hosts. */
static struct advertised_game *lobby_browser_joined_game(void)
{
	struct network_game_client *client = global_network_game_client_get();
	struct advertised_game *games;
	unsigned long address, now;
	short index;

	if (!client || !p2p_joined_listed_host() || !p2p_peer_address(lobby_browser.identifier, &address))
		return NULL;
	/* The tunnel returns a socket address. The game's transport uses host order. */
	address = SWAP4(address);
	now = system_milliseconds();
	if (lobby_browser.search_address != address &&
		(!lobby_browser.search_attempt || now - lobby_browser.search_attempt >= 1000))
	{
		lobby_browser.search_attempt = now;
		lobby_browser.search_address = network_game_client_direct_start(address) ? address : 0;
	}
	if (lobby_browser.search_address == address)
		network_game_client_direct_poll(client);

	/* Both reply paths populate the same list. Ignore earlier searches and
	advertisements from another connection, even if the identifier matches. */
	games = network_game_client_get_available_games(client);
	for (index = 0; games && index < MAXIMUM_ADVERTISED_GAMES; index++)
	{
		if (network_game_client_advertised_game_is_valid(&games[index]) &&
			(long)(games[index].update_time - lobby_browser.join_time) >= 0 &&
			network_game_client_advertised_game_address(index) == address &&
			!memcmp(games[index].xnaddr + 2, lobby_browser.identifier, sizeof(lobby_browser.identifier)))
		{
			return &games[index];
		}
	}
	return NULL;
}

/* the focus on a game's row (0 to BROWSER_ROWS - 1) */
static void lobby_browser_focus_row(struct widget_instance *list, short row)
{
	struct widget_instance *child;
	short child_index = 0;
	char name[16];

	sprintf(name, "server_item_%d", row + 1);
	for (child = list->child; child; child = child->next, child_index++)
	{
		if (!strcmp(child->name, name))
		{
			list->focused_child = child;
			list->parameters.list.selected_index = child_index;
			return;
		}
	}
}

/* the list and the title, hidden under a panel (their backgrounds let
them through) */
static void browser_list_show(struct widget_instance *screen, boolean shown)
{
	visible_set(named(screen, "join_game_items_list", 0), shown);
	visible_set(named(screen, "header_join_game", 0), shown);
}

/* the error panel over the list, with its words (NONE: hidden, the focus
back on the list) */
static void lobby_browser_error(struct widget_instance *screen, short word)
{
	struct widget_instance *panel = named(screen, "gamespy_error_fullscreen", 0);
	struct widget_instance *list = named(screen, "join_game_items_list", 0);

	if (!panel)
		return;
	if (word != NONE)
	{
		wchar_t text[TICKER_TEXT_LENGTH];
		long tag_index = tag_loaded('ustr', BROWSER_WORDS);
		wchar_t const *string = tag_index != NONE ? unicode_string_list_get_string(tag_index, word) : NULL;

		/* (its line breaks kept: the panel's text is a box) */
		ustrncpy(text, string ? string : L"", NUMBEROF(text) - 1);
		text[NUMBEROF(text) - 1] = 0;
		text_set_length(named(panel, "error_words", 0), text, TICKER_TEXT_LENGTH);
		visible_set(named(panel, "error_text_box", 0), FALSE);
		lobby_browser.error_shown = TRUE;
		ui_play_audio_feedback_sound(SOUND_ERROR);
	}
	panel->visible = word != NONE;
	browser_list_show(screen, word == NONE);
	if (word != NONE)
		screen->focused_child = panel;
	else if (list && screen->focused_child == panel)
		screen->focused_child = list;
}

/* the Filters screen over the list (filters_show) or not: shown, it shows
the settings; its OK writes those changed ("gamespy update filter
settings"), and CANCEL or B leaves them */
static boolean setting_shown_load(struct widget_instance *spinner, struct pc_menu_setting *setting)
{
	(void)setting;
	return setting_load(spinner);
}

static void filters_show(struct widget_instance *screen, boolean show, boolean save)
{
	struct widget_instance *filters = named(screen, "filters_screen", 0);
	struct widget_instance *list = named(screen, "join_game_items_list", 0);

	if (!filters)
		return;
	if (show)
		settings_each(filters, setting_shown_load);
	else if (save && filters->visible)
		settings_each(filters, setting_changed_save);
	filters->visible = show;
	browser_list_show(screen, !show);
	if (show)
		screen->focused_child = filters;
	else if (list && screen->focused_child == filters)
		screen->focused_child = list;
}

/* "gamespy back handler" (B) and "gamespy dismiss error/filters": a panel
over the server browser closed, if one is shown; FALSE if none is */
static boolean browser_panel_close(struct widget_instance *widget)
{
	struct widget_instance *screen = screen_of(widget);
	struct widget_instance *filters = named(screen, "filters_screen", 0);
	struct widget_instance *panel = named(screen, "gamespy_error_fullscreen", 0);

	if (filters && filters->visible)
	{
		filters_show(screen, FALSE, FALSE);
		return TRUE;
	}
	if (panel && panel->visible)
	{
		lobby_browser_error(screen, NONE);
		return TRUE;
	}
	return FALSE;
}

/* Filters' help: its row's, for the value shown (the PC version's
cap_filter_options: empty and full servers' NO and YES, the game type's,
and missing maps' NO, YES and the port's IF DOWNLOADABLE) */
static void filters_help(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	static struct
	{
		char const *row;
		short first;
		boolean by_value;
	} const helps[] =
	{
		{ "op_empty_servers", 0, TRUE },
		{ "op_full_servers", 2, TRUE },
		{ "op_game_type", 5, FALSE },
		{ "op_installed_maps", 9, TRUE },
	};
	struct widget_instance *row = list->focused_child;
	short index;

	if (strcmp(list->name, "filters_options_menu"))
		return;
	for (index = 0; row && description && index < NUMBEROF(helps); index++)
	{
		struct widget_instance *spinner;

		if (strcmp(row->name, helps[index].row))
			continue;
		for (spinner = row->child; spinner && spinner->type != 2 /* spinner */; spinner = spinner->next)
			;
		description->parameters.text_box.string_list_index = (short)(helps[index].first +
			(helps[index].by_value && spinner ? spinner->parameters.list.selected_index : 0));
	}
}

/* "gamespy select header": the list sorted by the column chosen; the one
it is sorted by, the other way (network.browser_sort) */
static boolean lobby_browser_sort_choose(struct widget_instance *header)
{
	char text[32];
	short index;

	for (index = 0; index < NUMBEROF(sort_headers); index++)
	{
		if (strcmp(header->name, sort_headers[index].name))
			continue;
		lobby_browser.reverse = sort_headers[index].order == lobby_browser.order ? !lobby_browser.reverse : FALSE;
		lobby_browser.order = sort_headers[index].order;
		lobby_browser.first = lobby_browser.chosen = 0;
		p2p_lobby_sort_text(lobby_browser.order, lobby_browser.reverse, text, sizeof(text));
		config_write("network.browser_sort", text);
		ui_play_audio_feedback_sound(SOUND_CURSOR);
		return TRUE;
	}
	return TRUE;
}

/* whether a game's ping cell shows dots: its host timed with no ping yet,
or timed again after Refresh (a known ping stays while the two-minute probe
runs) */
static boolean browser_ping_dots(struct p2p_listing const *game)
{
	return game->probing && (game->ping < 0 || game->refreshing);
}

static void browser_ping_text(struct p2p_listing const *game, unsigned long now, wchar_t *text, short length)
{
	static wchar_t const dots[3][4] = { L".", L"..", L"..." };

	if (game->failed)
		browser_word(_browser_word_failed, text, length);
	else if (browser_ping_dots(game))
		ustrncpy(text, dots[(now / 300) % 3], length - 1);
	else if (game->ping >= 0)
		usnprintf(text, length - 1, L"%d ms", game->ping);
	else if (game->master && game->region[0])
		region_to_wide(game->region, text, length);
	else if (!game->open)
		browser_word(_browser_word_closed, text, length);
	else if (game->in_progress)
		browser_word(_browser_word_live, text, length);
	else
		usnprintf(text, length - 1, L"-");
}

/* whether a game Refresh asked to be timed again still waits for its ping */
static boolean browser_refreshing(void)
{
	short index;

	for (index = 0; index < lobby_browser.count; index++)
	{
		if (lobby_browser.games[index].refreshing)
			return TRUE;
	}
	return FALSE;
}

/* ---------- server list navigation and display */

static void browser_choose(struct widget_instance *list, short index, boolean focus)
{
	short row;

	if (index < 0 || index >= lobby_browser.count)
		return;
	lobby_browser.chosen = index;
	row = index % BROWSER_ROWS;
	lobby_browser.first = index - row;
	if (focus)
		lobby_browser_focus_row(list, row);
}

static void browser_favourite(struct widget_instance *widget)
{
	short row = browser_row_index(widget);
	short index = lobby_browser.first + row;
	struct p2p_listing const *game;
	char saved[4097];
	short error = NONE;

	if (row < 0 || row >= BROWSER_ROWS || index >= lobby_browser.count || lobby_browser.joining)
		return;
	game = &lobby_browser.games[index];
	if (!p2p_listing_toggle_favourite(game, browser_favourites(), saved, sizeof(saved)))
		error = _browser_word_favourites_full;
	else if (game->local)
		snprintf(lobby_browser.local_favourites, sizeof(lobby_browser.local_favourites), "%s", saved);
	else if (!config_write("network.browser_favourites", saved))
		error = _browser_word_favourites_failed;
	if (error != NONE)
	{
		csmemcpy(lobby_browser.failed_name, game->name, sizeof(lobby_browser.failed_name));
		lobby_browser.failed_time = system_milliseconds();
		lobby_browser.failed_word = error;
		ui_play_audio_feedback_sound(SOUND_ERROR);
		return;
	}
	lobby_browser.failed_time = 0;
	csmemcpy(lobby_browser.changed_favourite, game->favourite_id, sizeof(game->favourite_id));
	ui_play_audio_feedback_sound(SOUND_CURSOR);
}

boolean pc_menu_browser_star_click(struct widget_instance *widget, short x)
{
	short left = lobby_browser.view.margin;

	if (x < left || x >= left + BROWSER_STAR_WIDTH ||
		!widget->name || browser_row_index(widget) == NONE || !pc_menu_tag(widget->definition_tag_index) ||
		!widget->parent || !widget->parent->name || strcmp(widget->parent->name, "join_game_items_list"))
	{
		return FALSE;
	}
	browser_favourite(widget);
	return TRUE;
}

static boolean browser_change_page(struct widget_instance *list, boolean source, short direction, boolean focus)
{
	if (source)
	{
		short count = NUMBEROF(browser_sources);

		do
		{
			lobby_browser.source = (lobby_browser.source + count + direction) % count;
		} while (multiplayer.mode != _multiplayer_mode_server_browser &&
			(lobby_browser.source == P2P_LOBBY_SOURCE_BOTS || lobby_browser.source == P2P_LOBBY_SOURCE_HUMANS));
		if (multiplayer.mode == _multiplayer_mode_server_browser)
			config_write("network.browser_source", browser_sources[lobby_browser.source].setting);
		lobby_browser.first = lobby_browser.chosen = 0;
		/* (the first match gets focus after the next filter pass) */
		if (focus)
			lobby_browser.shown = FALSE;
	}
	else
	{
		short first = lobby_browser.first + direction * BROWSER_ROWS;

		if (first < 0 || first >= lobby_browser.count)
			return TRUE;
		browser_choose(list, first, focus);
	}
	ui_play_audio_feedback_sound(SOUND_CURSOR);
	return TRUE;
}

static boolean browser_page(struct widget_instance *widget, struct event_record *event)
{
	boolean row = browser_row_index(widget) != NONE;
	struct widget_instance *list = row ? widget->parent : widget->parent->parent;
	short direction = strstr(widget->name, "_prev") ? -1 : 1;

	if (row)
	{
		if (event->type == 1)
			direction = event->data.stick.x < 0 ? -1 : 1;
		else
			direction = event->data.button.index == _gamepad_binary_button_dpad_left ? -1 : 1;
	}
	return browser_change_page(list, !strncmp(widget->name, "browser_source_", 15), direction, row);
}

static boolean browser_controller_button(struct widget_instance *screen, short button, short controller,
	boolean *widget_deleted)
{
	struct widget_instance *list = screen->focused_child;
	struct widget_instance *refresh;

	if (lobby_browser.joining || !list || !list->visible || list->disabled ||
		!list->name || strcmp(list->name, "join_game_items_list"))
		return FALSE;
	switch (button)
	{
	case _gamepad_analog_button_white:
	case _gamepad_analog_button_black:
		return browser_change_page(list, TRUE, button == _gamepad_analog_button_white ? -1 : 1, TRUE);
	case _gamepad_analog_button_left_trigger:
	case _gamepad_analog_button_right_trigger:
		return browser_change_page(list, FALSE, button == _gamepad_analog_button_left_trigger ? -1 : 1, TRUE);
	case _gamepad_analog_button_x:
		refresh = named(list, "button_refresh", 0);
		return refresh && refresh->visible && !refresh->disabled &&
			ui_widget_port_dispatch_event(refresh, BUTTON_A, controller, widget_deleted);
	}
	return FALSE;
}

void pc_menu_widget_set_size(long tag, short width, short height);

static void browser_layout(struct widget_instance *list, struct browser_view *view)
{
	struct widget_instance *bar, *button;
	short margin = 22 - (short)PIN((halo_screen_ui_offset_current() - 64) * 33 / 42, 0, 33);
	short width = 640 - 2 * margin;
	short i;

	view->margin = margin;
	view->header_focus = view->nav_focus = view->sorted = NONE;
	view->ascending = (lobby_browser.order == P2P_LOBBY_SORT_NAME || lobby_browser.order == P2P_LOBBY_SORT_MAP ||
		lobby_browser.order == P2P_LOBBY_SORT_TYPE || lobby_browser.order == P2P_LOBBY_SORT_PING) != lobby_browser.reverse;
	bar = named(list, "join_game_header", 0);
	for (i = 0, button = bar ? bar->child : NULL; button && i < NUMBEROF(sort_headers); button = button->next, i++)
	{
		short left = menu_browser_edge(i, margin);

		button->horizontal_offset = left;
		pc_menu_widget_set_size(button->definition_tag_index, menu_browser_edge(i + 1, margin) - left, 27);
		if (sort_headers[i].order == lobby_browser.order)
			view->sorted = i;
		if (list->focused_child == bar && bar->focused_child == button)
			view->header_focus = i;
	}
	bar = named(list, "browser_navigation", 0);
	for (i = 0, button = bar ? bar->child : NULL; button; button = button->next, i++)
	{
		short x = i < 2 ? margin + 20 + i * 124 : 640 - margin - 104 + (i - 2) * 84;

		button->horizontal_offset = i == 1 ? margin + 36 : x - 16;
		if (i == 1)
			pc_menu_widget_set_size(button->definition_tag_index, 124, 28);
		if (list->focused_child == bar && bar->focused_child == button)
			view->nav_focus = i;
	}
	bar = named(list, "join_game_button_bar", 0);
	/* Refresh and the connection button share the first position. */
	for (i = 0, button = bar ? bar->child : NULL; button; button = button->next, i++)
		button->horizontal_offset = i < 2 ? margin : 640 - margin - 128 - (4 - i) * 136;
	for (button = list->child; button; button = button->next)
	{
		i = browser_row_index(button);
		if (i == NONE)
			continue;
		button->horizontal_offset = margin;
		pc_menu_widget_set_size(button->definition_tag_index, width, menu_browser_row_top(i + 1) - menu_browser_row_top(i));
		button->visible = lobby_browser.first + i < lobby_browser.count;
	}
}

/* The two local lists share discovery. A game reached through a tunnel
belongs to Direct Link. Keep the full level for the preview and filters,
and sort by the same map title the player sees. */
static short browser_local_games(struct p2p_listing *list)
{
	void *client = global_network_game_client_get();
	struct advertised_game *games = client ? network_game_client_get_available_games(client) : NULL;
	boolean direct = multiplayer.mode == _multiplayer_mode_direct_link;
	short index, count = 0;

	for (index = 0; games && index < MAXIMUM_ADVERTISED_GAMES; index++)
	{
		struct advertised_game *game = &games[index];
		struct p2p_listing *listing = &list[count];
		struct p2p_local_game *local = &lobby_browser.local[index];
		byte const *id = game->xnaddr + 2;
		wchar_t title[ROW_TEXT_LENGTH];

		if (!network_lobby_listing(index, local, listing) || game_from_peer(game) != direct ||
			(!direct && (listing->kind & ~0x80) == 0x46))
		{
			continue;
		}
		csmemcpy(local->key_id, game->key_id, sizeof(local->key_id));
		csmemcpy(listing->identifier, id, sizeof(listing->identifier));
		snprintf(listing->favourite_id, sizeof(listing->favourite_id), "%02x%02x%02x%02x%02x%02x",
			id[0], id[1], id[2], id[3], id[4], id[5]);
		wide_to_text(local->name, listing->name, sizeof(listing->name));
		map_display_name(local->level, title);
		wide_to_text(title, listing->map, sizeof(listing->map));
		listing->ping = direct ? (short)p2p_peer_ping(id) : NONE;
		count++;
	}
	return count;
}

static void browser_population(struct browser_view *view, struct p2p_listing const *games, short count)
{
	short i;

	view->count = count;
	view->players = view->bots = 0;
	view->games_reporting_bots = 0;
	for (i = 0; i < count; i++)
	{
		view->players += games[i].player_count;
		if (games[i].bot_count < 0)
			continue;
		view->games_reporting_bots++;
		view->bots += games[i].bot_count;
	}
}

static struct browser_map_hint *browser_find_hint(byte const *key)
{
	short i;

	for (i = 0; i < NUMBEROF(lobby_browser.hints); i++)
	{
		struct browser_map_hint *hint = &lobby_browser.hints[i];

		if (hint->format && !memcmp(hint->key, key, sizeof(hint->key)))
			return hint;
	}
	return NULL;
}

/* A host can rotate while the invite connects. Older hosts list the
scenario's leaf or the first 32 characters of an MCC title in ASCII. */
static boolean browser_map_matches(char const *map, char const *level)
{
	wchar_t const *title;
	short i;

	if (!map[0] || !level[0])
		return FALSE;
	if (!strcmp(map, scenario_name(level)))
		return TRUE;
	if (!mcc_level_name(level))
		return FALSE;
	title = mcc_server_map_title(level);
	if (!title)
		return FALSE;
	for (i = 0; i < P2P_LISTING_MAP_SIZE && title[i]; i++)
	{
		if (map[i] != player_name_character_ascii(title[i]))
			return FALSE;
	}
	return !map[i];
}

static void browser_remember_map(char const *level, unsigned long now)
{
	struct browser_map_hint *selected = &lobby_browser.selected_map;
	struct browser_map_hint *hint;

	hint = browser_find_hint(selected->key);
	if (!browser_map_matches(selected->map, level))
	{
		if (hint)
			hint->format = P2P_MAP_UNKNOWN;
		return;
	}
	if (!hint)
	{
		hint = &lobby_browser.hints[lobby_browser.next_hint++];
		if (lobby_browser.next_hint == NUMBEROF(lobby_browser.hints))
			lobby_browser.next_hint = 0;
	}
	*hint = *selected;
	hint->format = (byte)network_lobby_map_format(level);
	hint->learned = now;
}

/* Only the glyph uses a remembered format. It says nothing about which
local file to load or whether the player has the map. */
static byte browser_map_format(struct p2p_listing const *game, unsigned long now)
{
	struct browser_map_hint *hint;

	if (game->local)
		return game->map_format;
	hint = browser_find_hint(game->key_hash);
	if (hint)
	{
		if (!game->map_format && !strcmp(hint->map, game->map) && now - hint->learned < BROWSER_MAP_HINT_LIFETIME)
			return hint->format;
		hint->format = P2P_MAP_UNKNOWN;
	}
	return game->map_format;
}

static void browser_show_row(struct browser_row *row, struct p2p_listing const *game, unsigned long now)
{
	if (game->local)
		ustrncpy(row->name, game->local->name, NUMBEROF(row->name) - 1);
	else
		text_to_wide(game->name, row->name, NUMBEROF(row->name));
	row->map_format = browser_map_format(game, now);
	if (game->local)
		map_display_name(game->local->level, row->map);
	else if (game->map_format == P2P_MAP_CE || game->map_format == P2P_MAP_MCC)
		text_to_wide(game->map, row->map, NUMBEROF(row->map));
	else
		map_display_name(game->map, row->map);
	row->mode = game_kind_name(game->engine_type, game->kind, TRUE);
	row->players = game->player_count;
	row->maximum = game->maximum_player_count;
	row->bots = (short)game->bot_count;
	row->locked = game->locked;
	row->dedicated = game->dedicated;
	row->favourite = game->favourite;
	row->grey = !HALO_PORT_NETWORK_VERSION_PLAYS(game->network_version, FALSE);
	row->marked = TRUE;
	if (lobby_browser.joining && !memcmp(game->identifier, lobby_browser.identifier, 6))
		browser_word(_browser_word_joining, row->ping, NUMBEROF(row->ping));
	else if (row->grey)
		browser_word(game->network_version > HALO_PORT_NETWORK_VERSION ? _browser_word_newer : _browser_word_older,
			row->ping, NUMBEROF(row->ping));
	else
	{
		row->marked = game->failed || (game->ping >= 90 && !browser_ping_dots(game));
		browser_ping_text(game, now, row->ping, NUMBEROF(row->ping));
	}
}

static void browser_details(struct browser_view *view, unsigned long now, int stage, boolean masters_down)
{
	short length = NUMBEROF(view->notice);
	boolean internet = multiplayer.mode == _multiplayer_mode_server_browser;
	wchar_t text[32];

	view->notice[0] = view->reason[0] = 0;
	if (lobby_browser.joining)
	{
		short word = stage == P2P_JOIN_CONNECTED ? _browser_word_connected :
			stage == P2P_JOIN_ANSWERED ? _browser_word_answered : _browser_word_asking;

		text_to_wide(lobby_browser.name, view->notice, length);
		browser_word(word, view->reason, length);
		usnprintf(text, NUMBEROF(text), L" %lu s", (now - lobby_browser.join_time) / 1000);
		text_append(view->reason, length, text);
	}
	else if (lobby_browser.failed_time && now - lobby_browser.failed_time < LOBBY_BROWSER_FAILED_TIME)
	{
		text_to_wide(lobby_browser.failed_name, view->notice, length);
		browser_word(lobby_browser.failed_word, view->reason, length);
	}
	else if (!internet && view->selected == NONE)
	{
		if (lobby_browser.source == P2P_LOBBY_SOURCE_FAVOURITES)
			browser_word(_browser_word_no_favourites, view->notice, length);
		else if (lobby_browser.found)
			browser_word(_browser_word_none_match, view->notice, length);
		else
			ustrncpy(view->notice, multiplayer.mode == _multiplayer_mode_direct_link ?
				L"Copy an invite link and PASTE LINK, or accept a Discord invite" :
				L"Looking for games on your LAN...", length - 1);
	}
	else if (internet && !config_boolean("network.online"))
		browser_word(_browser_word_online_off, view->notice, length);
	else if (internet && !config_boolean("network.public_lobby"))
		browser_word(_browser_word_lobby_off, view->notice, length);
	else if (internet && now - lobby_browser.begin_time < LOBBY_BROWSER_REFRESH_TIME && browser_refreshing())
		browser_word(_browser_word_refreshing, view->notice, length);
	else if (view->selected == NONE)
	{
		int newer = p2p_lobby_newer_games();

		if (now - lobby_browser.begin_time < LOBBY_BROWSER_LOOK_TIME)
			browser_word(_browser_word_looking, view->notice, length);
		else if (lobby_browser.source == P2P_LOBBY_SOURCE_FAVOURITES)
			browser_word(_browser_word_no_favourites, view->notice, length);
		else if (newer)
		{
			browser_word(_browser_word_newer_games, view->notice, length);
			usnprintf(text, NUMBEROF(text), L" %d", newer);
			text_append(view->notice, length, text);
		}
		else
			browser_word(lobby_browser.found ? _browser_word_none_match : _browser_word_none_found, view->notice, length);
		if (masters_down)
			browser_word(_browser_word_masters_down, view->reason, length);
	}
	else
	{
		struct p2p_listing const *game = &lobby_browser.games[lobby_browser.chosen];

		if (masters_down)
			browser_word(_browser_word_masters_down, view->reason, length);
		view->map = game->local ? game->local->level : browser_map_level(game->map, game->map_format);
		view->ce_map = game->local ? menu_ce_preview_name(view->map) :
			browser_ce_preview(game->map, game->map_format);
		view->mode = !game->engine_type ? L"CO-OP CAMPAIGN" :
			game->engine_type == 1 && !game->kind ? L"CAPTURE THE FLAG" :
			game->engine_type == 2 && !game->kind && game->has_teams ? L"TEAM SLAYER" :
			game_kind_name(game->engine_type, game->kind, FALSE);
		view->status = p2p_listing_full(game) ? L"Game full" :
			!game->open ? L"Closed" : game->locked ? L"Password required" :
			game->in_progress ? L"Game in progress" : L"Waiting for players";
	}
}

static void lobby_browser_update(struct widget_instance *list)
{
	struct browser_view *view = &lobby_browser.view;
	struct widget_instance *screen = screen_of(list);
	short focused = browser_row_index(list->focused_child);
	unsigned long now = system_milliseconds();
	struct p2p_lobby_choices choices;
	int join_stage = P2P_JOIN_NONE;
	int masters, masters_answered, masters_asked;
	boolean internet = multiplayer.mode == _multiplayer_mode_server_browser;
	int policy = internet ? master_list_policy() : 0;
	boolean masters_down;
	short index;

	if (internet)
		lobby_browser.found = lobby_browser_valid_games(lobby_browser.games,
			(short)p2p_lobby_games(lobby_browser.games, LOBBY_BROWSER_GAMES), policy);
	else
		lobby_browser.found = browser_local_games(lobby_browser.games);
	lobby_browser_choices(&choices);
	lobby_browser.count = (short)p2p_lobby_filter(lobby_browser.games, lobby_browser.found, &choices,
		lobby_browser_map_state);
	p2p_lobby_sort(lobby_browser.games, lobby_browser.count, lobby_browser.order, lobby_browser.reverse);
	if (internet)
		p2p_lobby_shown(lobby_browser.games, lobby_browser.count);
	if (!lobby_browser.count)
		lobby_browser.chosen = lobby_browser.first = 0;
	else if (!lobby_browser.shown)
	{
		lobby_browser.shown = TRUE;
		browser_choose(list, 0, TRUE);
	}
	else if (lobby_browser.chosen >= lobby_browser.count || lobby_browser.first + focused >= lobby_browser.count)
		browser_choose(list, lobby_browser.count - 1, focused != NONE);
	else if (focused != NONE && !ui_widget_port_hover_focused())
		lobby_browser.chosen = (short)(lobby_browser.first + focused);
	if (lobby_browser.changed_favourite[0])
	{
		for (index = 0; index < lobby_browser.count; index++)
		{
			if (!strcmp(lobby_browser.games[index].favourite_id, lobby_browser.changed_favourite))
			{
				browser_choose(list, index, TRUE);
				break;
			}
		}
		lobby_browser.changed_favourite[0] = 0;
	}
	browser_layout(list, view);
	browser_population(view, lobby_browser.games, lobby_browser.count);
	view->first = lobby_browser.first;
	view->selected = browser_chosen_row();
	view->focused = browser_row_index(list->focused_child);
	view->hovered = ui_widget_port_hover_focused() ? focused : NONE;
	view->source = browser_sources[lobby_browser.source].label;
	for (index = 0; index < BROWSER_ROWS && view->first + index < view->count; index++)
		browser_show_row(&view->rows[index], &lobby_browser.games[view->first + index], now);
	browser_focus(list);
	if (!internet)
	{
		browser_details(view, now, P2P_JOIN_NONE, FALSE);
		return;
	}
	if (lobby_browser.joining)
	{
		char reason[16];

		p2p_join_progress(&join_stage, reason, sizeof(reason));
		if (now - lobby_browser.join_time > LOBBY_BROWSER_JOIN_TIMEOUT || join_stage == P2P_JOIN_FAILED)
		{
			short word = join_stage == P2P_JOIN_FAILED ? join_failure_word(reason) : NONE;

			if (word == NONE)
				word = join_stage == P2P_JOIN_ANSWERED ? _browser_word_no_route : _browser_word_no_answer;
			if (word == _browser_word_no_route && p2p_nat_strict())
				word = _browser_word_strict_nat;
			p2p_lobby_mark_failed(lobby_browser.identifier);
			csmemcpy(lobby_browser.failed_name, lobby_browser.name, sizeof(lobby_browser.failed_name));
			lobby_browser.failed_time = now ? now : 1;
			lobby_browser.failed_word = word;
			browser_stop_join();
			platform_log("menus: server browser join failed after %lu ms (%s)", now - lobby_browser.join_time,
				join_stage == P2P_JOIN_CONNECTED ? "connected, no matching game advertisement" :
				join_stage == P2P_JOIN_FAILED ? reason : "host not reached");
			ui_play_audio_feedback_sound(SOUND_ERROR);
		}
	}
	/* the master servers: none answered while the brokers do is told on the
	line; nothing answering at all, and internet play off, on the panel */
	if (!lobby_browser.error_shown && !config_boolean("network.online"))
		lobby_browser_error(screen, _browser_word_error_online_off);
	master_list_counts(&masters, &masters_answered, &masters_asked);
	masters_down = policy != _master_listings_brokers && masters > 0 && masters_asked >= masters &&
		!masters_answered;
	if (!lobby_browser.error_shown && !lobby_browser.found && config_boolean("network.online") &&
		config_boolean("network.public_lobby") && now - lobby_browser.begin_time > LOBBY_BROWSER_UNREACHABLE_TIME)
	{
		boolean brokers = policy != _master_listings_masters && p2p_lobby_brokers_reached();
		boolean masters_reached = policy != _master_listings_brokers && masters > 0 && !masters_down;

		if (!brokers && !masters_reached)
			lobby_browser_error(screen, _browser_word_error_unreachable);
	}
	browser_details(view, now, join_stage, masters_down);
}

/* Keep the chosen host while the list refreshes. pc_menu_join_update
opens its lobby once the host replies. */
static boolean lobby_browser_join(struct p2p_listing const *game, short controller)
{
	if (!p2p_join_listing(game))
		return FALSE;
	csmemcpy(lobby_browser.identifier, game->identifier, sizeof(lobby_browser.identifier));
	csmemcpy(lobby_browser.name, game->name, sizeof(lobby_browser.name));
	csmemcpy(lobby_browser.selected_map.key, game->key_hash, sizeof(game->key_hash));
	csmemcpy(lobby_browser.selected_map.map, game->map, sizeof(game->map));
	if (game->map_format)
		lobby_browser.selected_map.map[0] = 0;
	lobby_browser.search_attempt = 0;
	lobby_browser.joining = TRUE;
	lobby_browser.refusal_watched = FALSE;
	lobby_browser.failed_time = 0;
	lobby_browser.joining_dedicated = game->dedicated != 0;
	lobby_browser.join_time = system_milliseconds();
	lobby_browser.controller = controller;
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	return TRUE;
}

static void preview_reset(void)
{
	network_preview_reset();
	csmemset(&multiplayer.preview_pages, 0, sizeof(multiplayer.preview_pages));
	multiplayer.preview = NULL;
}

/* (player 1 joins locally before the others pick their profiles here) */
static boolean preview_open(struct widget_instance *widget, struct advertised_game const *game,
	short controller, unsigned long direct_address, boolean *widget_deleted)
{
	if (!multiplayer_player(controller))
		return FALSE;
	preview_reset();
	csmemcpy(multiplayer.preview_key_id, game->key_id, sizeof(multiplayer.preview_key_id));
	csmemcpy(multiplayer.preview_xnaddr, game->xnaddr, sizeof(multiplayer.preview_xnaddr));
	if (!ui_widget_port_open(widget, PREVIEW_NAME, widget_deleted))
		return FALSE;
	multiplayer.preview_address = direct_address;
	return TRUE;
}

/* A search may have reused the slot since the player chose this row. */
static struct advertised_game *browser_local_game(struct p2p_listing const *listing)
{
	void *client = global_network_game_client_get();
	struct advertised_game *games = client ? network_game_client_get_available_games(client) : NULL;
	struct p2p_local_game const *local = listing->local;
	struct advertised_game *game;

	if (!games || !local || local->index < 0 || local->index >= MAXIMUM_ADVERTISED_GAMES)
		return NULL;
	game = &games[local->index];
	if (!network_game_client_advertised_game_is_valid(game) ||
		memcmp(game->key_id, local->key_id, sizeof(local->key_id)) ||
		memcmp(game->xnaddr + 2, listing->identifier, sizeof(listing->identifier)) ||
		game_from_peer(game) != (multiplayer.mode == _multiplayer_mode_direct_link))
	{
		return NULL;
	}
	return game;
}

static boolean browser_join_game(struct widget_instance *widget, short controller, struct advertised_game *game,
	boolean dedicated, boolean *widget_deleted)
{
	if (!game)
		return campaign_fail();
	lobby_dedicated_set(game, dedicated);
	if (advertised_in_progress(game))
	{
		/* The preview keeps the search alive until JOIN GAME or BACK. */
		unsigned long address = lobby_browser.search_address;

		lobby_browser.search_address = 0;
		if (preview_open(widget, game, controller, address, widget_deleted))
			return TRUE;
		if (address)
			network_game_client_direct_stop();
		return FALSE;
	}
	if (!game->open)
		return campaign_fail();
	if (!multiplayer_player(controller))
		return FALSE;
	return ui_widget_port_join(widget, game, LOBBY_NAME, 0, widget_deleted);
}

static boolean lobby_browser_select(struct widget_instance *widget, short controller, short row,
	boolean *widget_deleted)
{
	struct p2p_listing const *game;
	short index;

	if (multiplayer.mode == _multiplayer_mode_server_browser && !strcmp(widget->name, "button_refresh"))
	{
		p2p_lobby_refresh();
		lobby_browser.begin_time = system_milliseconds();
		ui_play_audio_feedback_sound(SOUND_FORWARD);
		return TRUE;
	}
	if (strstr(widget->name, "button_filters"))
	{
		filters_show(screen_of(widget), TRUE, FALSE);
		ui_play_audio_feedback_sound(SOUND_FORWARD);
		return TRUE;
	}
	if (row == NONE && !strstr(widget->name, "button_join"))
		return TRUE;
	if (lobby_browser.joining)
		return TRUE;
	index = row != NONE ? (short)(lobby_browser.first + row) : lobby_browser.chosen;
	if (index >= lobby_browser.count)
		return campaign_fail();
	game = &lobby_browser.games[index];
	if (multiplayer.mode != _multiplayer_mode_server_browser)
		return browser_join_game(widget, controller, browser_local_game(game), FALSE, widget_deleted);
	if (!HALO_PORT_NETWORK_VERSION_PLAYS(game->network_version, FALSE))
	{
		network_game_client_tell_version(game->network_version, TRUE);
		return campaign_fail();
	}
	if (!game->open || !config_boolean("network.online"))
		return campaign_fail();
	/* (a game with a password: its screen asks for it, then joins) */
	if (game->locked)
	{
		lobby_browser.password_game = *game;
		lobby_browser.controller = controller;
		return ui_widget_port_open(widget, PASSWORD_NAME, widget_deleted);
	}
	return lobby_browser_join(game, controller) || campaign_fail();
}

/* ---- the server browser's password screen (a game with a password
chosen: lobby_browser_select, tools/port_settings.py): its password typed at
once, shown as stars; JOIN GAME, or Enter, joins the game with it if it is
the game's (the browser, back again, goes on with the join), else its help
says it is not and the typing begins again */

/* its help's lines (tools/port_settings.py's) */
enum
{
	_password_help_ask = 1,
	_password_help_wrong,
	_password_help_failed,
};

static struct
{
	char text[PASSWORD_LENGTH + 1];
	short help;
} password_screen;

static void password_screen_done(char const *text)
{
	snprintf(password_screen.text, sizeof(password_screen.text), "%s", text);
}

/* "port password init" */
static boolean password_screen_initialize(struct widget_instance *list)
{
	struct widget_instance *row = named(list, "op_password", 0);

	password_screen.text[0] = 0;
	password_screen.help = _password_help_ask;
	if (row)
		text_field_begin_masked(row, "", PASSWORD_LENGTH, password_screen_done);
	return TRUE;
}

/* "port password update" */
static void password_screen_update(struct widget_instance *list)
{
	struct widget_instance *help = list->parameters.list.extended_description;
	char stars[PASSWORD_LENGTH + 1];
	short index;

	for (index = 0; password_screen.text[index] && index < PASSWORD_LENGTH; index++)
		stars[index] = '*';
	stars[index] = 0;
	text_field_show(named(list, "password_value", 0), stars, text_field_editing(named(list, "op_password", 0)));
	if (help)
		help->parameters.text_box.string_list_index = password_screen.help;
}

/* "port password join" (JOIN GAME, and Enter: password_screen_edit) */
static boolean password_screen_join(struct widget_instance *widget, boolean *widget_deleted)
{
	struct p2p_listing game = lobby_browser.password_game;
	struct widget_instance *row = named(screen_of(widget), "op_password", 0);

	if (text_field_editing(NULL))
		text_field_end(TRUE);
	if (!p2p_listing_unlock(&game, password_screen.text))
	{
		password_screen.help = _password_help_wrong;
		password_screen.text[0] = 0;
		if (row)
			text_field_begin_masked(row, "", PASSWORD_LENGTH, password_screen_done);
		return campaign_fail();
	}
	if (!lobby_browser_join(&game, lobby_browser.controller))
	{
		password_screen.help = _password_help_failed;
		return campaign_fail();
	}
	password_screen.text[0] = 0;
	lobby_browser.password_joined = TRUE;
	ui_widget_port_go_back(widget);
	*widget_deleted = TRUE;
	return TRUE;
}

/* "port password back" (B, Escape): back to the browser at once, though the
password is being typed */
static boolean password_screen_back(struct widget_instance *widget, boolean *widget_deleted)
{
	if (text_field_editing(NULL))
		text_field_end(FALSE);
	password_screen.text[0] = 0;
	ui_widget_port_go_back(widget);
	*widget_deleted = TRUE;
	return TRUE;
}

/* "port password edit" (the field's row's A: the typing begins; Enter, its
end, joins) */
static boolean password_screen_edit(struct widget_instance *row, boolean *widget_deleted)
{
	if (text_field_editing(row))
		return password_screen_join(row, widget_deleted);
	text_field_begin_masked(row, password_screen.text, PASSWORD_LENGTH, password_screen_done);
	return TRUE;
}

/* ---- the LAN browser's Connect by IP prompt */

static struct
{
	char text[TEXT_FIELD_LENGTH];
	const wchar_t *status;
	unsigned long address, started;
	short controller;
} lan_direct;

static void lan_direct_save(const char *text)
{
	snprintf(lan_direct.text, sizeof(lan_direct.text), "%s", text);
}

static void lan_direct_edit(struct widget_instance *screen)
{
	struct widget_instance *row = named(screen, "lan_direct_ip", 0);

	if (row)
		text_field_begin(row, lan_direct.text, sizeof(lan_direct.text) - 1, lan_direct_save);
}

static void lan_direct_dispose(struct widget_instance *screen)
{
	struct widget_instance *row = named(screen, "lan_direct_ip", 0);

	if (row && text_field_editing(row))
		text_field_end(FALSE);
	if (lan_direct.address)
	{
		network_game_client_direct_stop();
		lan_direct.address = 0;
	}
}

static boolean lan_direct_submit(struct widget_instance *screen)
{
	unsigned long address;

	if (lan_direct.address)
		return TRUE;
	if (text_field_editing(NULL))
		text_field_end(TRUE);
	if (!halo_parse_unicast_ipv4(lan_direct.text, &address))
		lan_direct.status = L"Enter an IPv4 address.";
	else if (!network_game_client_direct_start(address))
		lan_direct.status = L"Could not send to that address.";
	else
	{
		lan_direct.address = address;
		lan_direct.started = system_milliseconds();
		lan_direct.status = L"Looking for a game...";
		return TRUE;
	}
	lan_direct_edit(screen);
	return campaign_fail();
}

/* opening the preview or lobby replaces this screen before the UI walks it */
boolean pc_menu_join_update(struct widget_instance *screen)
{
	struct widget_instance *row;

	if (!screen->name)
		return FALSE;
	if (lobby_browser.joining && !strcmp(screen->name, "server_browser_screen"))
	{
		struct advertised_game *game = lobby_browser_joined_game();
		boolean deleted = FALSE;

		if (!game)
			return FALSE;
		browser_remember_map(game->map_name, system_milliseconds());
		lobby_browser.joining = FALSE;
		lobby_browser.refusal_watched = TRUE;
		browser_join_game(screen, lobby_browser.controller, game, lobby_browser.joining_dedicated, &deleted);
		browser_stop_join();
		return deleted;
	}
	if (strcmp(screen->name, "lan_direct_screen"))
		return FALSE;
	if (lan_direct.address)
	{
		struct advertised_game *game = (void *)network_game_client_direct_poll(global_network_game_client_get());

		if (game)
		{
			boolean deleted = FALSE;
			unsigned long address = lan_direct.address;

			lobby_dedicated_set(game, FALSE);
			if (game->open && advertised_in_progress(game))
			{
				/* (the preview keeps probing after the prompt is deleted) */
				lan_direct.address = 0;
				if (preview_open(screen, game, lan_direct.controller, address, &deleted))
					return TRUE;
				network_game_client_direct_stop();
			}
			else
			{
				lan_direct_dispose(screen);
				if (game->open && multiplayer_player(lan_direct.controller) &&
					ui_widget_port_join(screen, game, LOBBY_NAME, address, &deleted))
					return TRUE;
			}
			lan_direct.status = game->open ? L"Could not join this game." : L"This game is not open for joining.";
			lan_direct_edit(screen);
		}
		else if (system_milliseconds() - lan_direct.started >= 4000)
		{
			lan_direct_dispose(screen);
			lan_direct.status = L"No game answered.";
			lan_direct_edit(screen);
		}
	}
	row = named(screen, "lan_direct_ip", 0);
	text_field_show(row, lan_direct.text, row && text_field_editing(row));
	text_set(named(screen, "lan_direct_status", 0), lan_direct.status);
	return FALSE;
}

/* "direct ip connect go" (Direct Link's PASTE LINK): the invite
link on the clipboard reached, its game then in the list */
static boolean direct_link_from_clipboard(void)
{
	char text[TEXT_FIELD_LENGTH];
	char *link = text;
	size_t length;

	if (!platform_clipboard_get(text, sizeof(text)))
		text[0] = 0;
	while (*link == ' ' || *link == '\t' || *link == '\r' || *link == '\n')
		link++;
	for (length = strlen(link); length && (link[length - 1] == ' ' || link[length - 1] == '\t' ||
		link[length - 1] == '\r' || link[length - 1] == '\n'); length--)
		link[length - 1] = 0;
	if (!*link || !p2p_join_invite(link))
	{
		platform_log("menus: the clipboard has no invite link");
		return campaign_fail();
	}
	return TRUE;
}

/* "gamespy select item" (a row: chooses its game, or joins it once chosen)
and "gamespy select button" (Join) */
static boolean browser_select(struct widget_instance *widget, struct event_record *event, short controller,
	boolean *widget_deleted)
{
	short row = browser_row_index(widget);

	/* (a row not chosen, clicked after the pointer passed over it: chosen,
	as Custom Edition's; a click on it chosen, a double click, A or JOIN
	joins its game) */
	if (row != NONE && row != browser_chosen_row())
	{
		lobby_browser.chosen = (short)(lobby_browser.first + row);
		ui_play_audio_feedback_sound(SOUND_CURSOR);
		return TRUE;
	}
	return lobby_browser_select(widget, controller, row, widget_deleted);
}

/* "player profile save changes" (Settings' OK, the profile being edited):
saved if it has changes, as the Xbox's (the saving screen follows); if it
has none (the settings' own screens write theirs to config.toml as their OK
is chosen), editing ends and the previous screen comes back, as CANCEL
(the Xbox's called that a failure, and closed every screen) */
static boolean profile_save_changes(struct widget_instance *widget, boolean *widget_deleted)
{
	if (player_ui_edit_profile_is_dirty())
	{
		if (player_ui_save_profile())
			return TRUE;
		platform_log("menus: could not save the profile's changes");
		return campaign_fail();
	}
	player_ui_end_editing_profile();
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	ui_widget_port_go_back(widget);
	*widget_deleted = TRUE;
	return TRUE;
}

/* "port profile settings save" (Gamepads' OK in a single-player campaign:
menu_tags.c's pause_settings_patch): the profile saved at once, not on
Settings' OK, so that the campaign's next save of the player's profile
keeps it; saving makes it the player's own (player_ui_save_profile), and it
is edited again from what was saved, for Settings to go on with */
static boolean profile_settings_save(struct widget_instance *widget)
{
	long index;
	short controller;

	settings_each(screen_of(widget), setting_changed_save);
	if (!player_ui_get_edit_player_profile() || !player_ui_edit_profile_is_dirty())
		return TRUE;
	/* (saving ends the edit and releases the controller that opened Settings) */
	index = player_ui_get_edit_profile_index();
	controller = mcc_ui_settings_controller();
	if (!player_ui_save_profile())
	{
		platform_log("menus: could not save the profile's changes");
		return campaign_fail();
	}
	player_ui_begin_editing_profile(index);
	mcc_ui_settings_profile_reopen(controller, index);
	return TRUE;
}

/* "port pause end game" (the in-game pause menu's END GAME, the host's:
menu_tags.c's pause_patch): the game ends as its time limit would, its
players staying for the next (the carnage report, then the host's PICK GAME) */
static boolean pause_end_game(void)
{
	if (!global_network_game_server_get() || !game_engine_running())
		return campaign_fail();
	game_engine_end_game();
	return TRUE;
}

/* "port coop friendly fire" (network co-op's pause menu's FRIENDLY FIRE,
menu_tags.c): switches this machine's own friendly fire, from now on */
static boolean coop_friendly_fire_change(void)
{
	char const *choice = config_boolean("network.coop_own_friendly_fire") ? "false" : "true";

	if (!config_write("network.coop_own_friendly_fire", choice))
		platform_log("menus: could not write network.coop_own_friendly_fire to config.toml");
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	return TRUE;
}

/* "port coop friendly fire text": the button's text, ON or OFF */
static void coop_friendly_fire_text(struct widget_instance *button)
{
	button->parameters.text_box.string_list_index = config_boolean("network.coop_own_friendly_fire") ? 0 : 1;
}

/* ---- the lobby: the game's players (up to the port's 128), its map and
gametype, the countdown */

static struct network_player *lobby_players[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
static short lobby_player_count;

/* split screen: up to 4 players on this machine. In the lobby, a controller
not playing presses START to join ("port lobby join"), then chooses a
profile (its screen, "port lobby player choose"); ADD PLAYER ("port lobby
add player") gives one gamepad its own controller first (as it shares
player 1's: pc_menu_split_players). A player's B leaves the game alone ("port
lobby leave"; the machine's last leaves it). In game, a player's pause menu's
QUIT is theirs (the Xbox's "mp game player quit") */
static struct
{
	/* ADD PLAYER chosen: one gamepad is the new player's */
	boolean adding;
	/* the controller choosing its profile, NONE if none */
	short controller;
} lobby_join = { FALSE, NONE };

/* the client's player of the controller on this machine, NULL if none */
static struct network_player *lobby_local_player(short controller)
{
	void *client = global_network_game_client_get();
	struct network_game *game = client ? network_game_client_get_game(client) : NULL;
	short machine_index = network_game_client_get_local_machine_index();
	short index;

	for (index = 0; game && machine_index != NONE && index < HALO_PORT_MAXIMUM_NETWORK_PLAYERS; index++)
	{
		struct network_player *player = &game->players[index];

		if (network_player_is_valid(player) && (short)player->machine_index == machine_index &&
			(short)player->controller_index == controller)
		{
			return player;
		}
	}
	return NULL;
}

/* whether the controller plays (or is to: joined, not yet added) */
static boolean lobby_controller_playing(short controller)
{
	return player_ui_local_player_wants_to_play_multiplayer(controller) || lobby_local_player(controller);
}

/* this machine's players in the network game (or to be) */
static short lobby_local_player_count(void)
{
	short controller, count = 0;

	if (!global_network_game_client_get())
		return 0;
	for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
		count += lobby_controller_playing(controller) ? 1 : 0;
	return count;
}

/* (xinput_sdl.c) whether this machine has, or is adding, a second player: co-op,
or split screen in a network game (a player who quit keeps their part of the
screen until the game ends). Then one gamepad is its own controller, not
sharing player 1's with the keyboard */
unsigned char pc_menu_split_players(void)
{
	return player_spawn_count >= 2 || lobby_join.adding || lobby_join.controller != NONE ||
		lobby_local_player_count() >= 2 || players_port_local_player_count() >= 2;
}

/* the lobby's widget that has the focus (the one a press goes to) */
static struct widget_instance *focused_leaf(struct widget_instance *widget)
{
	while (widget->parent)
		widget = widget->parent;
	while (widget->focused_child)
		widget = widget->focused_child;
	return widget;
}

/* (xinput_sdl.c) debug.virtual_gamepad_script's clock starts (the first
time: the lobby opening) */
extern void halo_virtual_gamepads_start(void);

/* "port lobby open" (the lobby made, or come back to): no player being added */
static boolean lobby_join_reset(void)
{
	halo_virtual_gamepads_start();
	lobby_join.adding = FALSE;
	lobby_join.controller = NONE;
	return TRUE;
}

/* "port lobby add player" (ADD PLAYER, and player 1's Y): its 4-way screen
opens ("port join4 open"). That screen is player 1's, whose START ends it,
and a screen a press opens is the presser's: another controller's press asks
player 1's Y instead (FALSE: nothing opens for it) */
static boolean lobby_add_player(short controller)
{
	if (lobby_local_player_count() >= MAXIMUM_LOCAL_PLAYERS)
		return campaign_fail();
	if (controller > 0)
	{
		event_manager_post_button(0, BUTTON_Y);
		return FALSE;
	}
	lobby_join.adding = TRUE;
	return TRUE;
}

/* "port lobby join" (START): a controller not playing joins, choosing its
profile next (FALSE: no profile screen); a player's START is the focused
button's */
static boolean lobby_join_start(struct widget_instance *widget, short controller, boolean *widget_deleted)
{
	void *client = global_network_game_client_get();
	struct network_game *game = client ? network_game_client_get_game(client) : NULL;
	short state_data;

	if (lobby_controller_playing(controller))
	{
		ui_widget_port_dispatch_event(focused_leaf(widget), BUTTON_START, controller, widget_deleted);
		return FALSE;
	}
	if (!game || network_game_client_get_state(client, &state_data) != _client_state_pregame)
		return campaign_fail();
	if (lobby_player_count >= game->maximum_players)
	{
		display_error_text_deferred(L"The game is full.", NONE);
		return campaign_fail();
	}
	/* (the 4-way screen opens as player 1's, with this controller joining:
lobby_add_player) */
	lobby_join.controller = controller;
	event_manager_post_button(0, BUTTON_Y);
	return FALSE;
}

/* "port lobby leave" (B): a player leaves the game, the machine's last
leaving it (TRUE: back from the lobby); a controller not playing cancels
ADD PLAYER */
static boolean lobby_leave(struct widget_instance *widget, struct event_record *event, short controller,
	boolean *widget_deleted)
{
	if (!lobby_controller_playing(controller))
	{
		lobby_join_reset();
		return FALSE;
	}
	return ui_widget_port_unjoin_player(widget, event, widget_deleted);
}

/* "port lobby player list initialize": on the joining controller's profile,
else the first no other player of this machine has */
static boolean lobby_player_list_initialize(struct widget_instance *list)
{
	long mine = lobby_join.controller != NONE ? player_ui_get_active_player_profile_index(lobby_join.controller) : NONE;
	short index, controller;

	profile_list_read(TRUE);
	profile_list.chosen = 0;
	for (index = profile_list.count - 1; index >= 0; index--)
	{
		boolean taken = FALSE;

		for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
		{
			taken |= controller != lobby_join.controller && lobby_controller_playing(controller) &&
				player_ui_get_active_player_profile_index(controller) == profile_list.indices[index];
		}
		if (!taken)
			profile_list.chosen = index;
	}
	for (index = 0; index < profile_list.count && mine != NONE; index++)
	{
		if (profile_list.indices[index] == mine)
			profile_list.chosen = index;
	}
	profile_list_focus(list);
	return TRUE;
}

/* "port lobby player choose": the joining controller's player on the profile
chosen (the lobby's "net splitscreen prejoin players" adds them) */
static boolean lobby_player_choose(void)
{
	short controller = lobby_join.controller;

	if (controller == NONE || profile_list.chosen >= profile_list.count ||
		!ui_widget_port_multiplayer_player(controller, profile_list.indices[profile_list.chosen]))
	{
		return campaign_fail();
	}
	return TRUE;
}

/* the lobby's line under its players: how another player joins */
static void lobby_join_help(struct widget_instance *list)
{
	struct widget_instance *help = named(screen_of(list), "lobby_join_help", 0);
	wchar_t const *text = L"";
	short controller;

	if (lobby_join.adding)
	{
		text = L"New player: press START.";
	}
	else if (lobby_local_player_count() < MAXIMUM_LOCAL_PLAYERS)
	{
		for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
		{
			if (input_has_gamepad(controller) && !lobby_controller_playing(controller))
				text = L"Another controller: START joins.";
		}
	}
	text_set(help, text);
}

/* a missing Custom Edition or MCC map must not borrow the picture
of a stock map with the same scenario name */
short menu_map_display_index(char const *map_name)
{
	char const *const *names;
	short count, index;

	if (mcc_level_name(map_name))
	{
		index = mcc_maps_find(map_name);
		return index == NONE ? NONE : MCC_MAPS_FIRST_DISPLAY_INDEX + index;
	}
	index = custom_edition_maps_display_index(map_name);
	if (index != NONE || custom_edition_level_name(map_name))
		return index;
	count = xbox_multiplayer_map_count(ui_widget_port_multiplayer_maps(&names, NULL));
	for (index = 0; index < count; index++)
	{
		if (!_stricmp(scenario_name(names[index]), scenario_name(map_name)))
			return index;
	}
	return NONE;
}

/* the publisher line in the lobby's small font */
static struct
{
	long font;
	short width;
} lobby_data_box = { NONE, 0 };

#define LOBBY_LINE_CHARACTERS 18

/* ---------- the Steam Workshop (Settings > Network Setup > STEAM WORKSHOP:
the host's port/android/host/steam_downloads.c through steam_screen.c,
tools/port_settings.py's _steam_workshop; from Halo Content Evolved's):
rows op_steam_<n> of a name and a state (steam_name, steam_state), the
chosen row's details (steam_details_name, steam_details_text, measured as
the Mods screen's are) and the chosen Workshop item's preview, over
steam_picture (a text box: drawn by
steam_picture_draw, from menu_functions_text_box_drawn) */

#define STEAM_ROWS 11
/* (as many as steam_details_text holds above the picture: more, and the last
is cut short with "..." rather than lost under the box's edge) */
#define STEAM_DETAILS_LINES 6
#define STEAM_TEXTURE 256

/* the text boxes measured, in the Mods screen's places (one screen is shown
at a time) */
static char const *const steam_text_box_names[NUMBER_OF_MOD_TEXT_BOXES] = { "steam_details_name",
	"steam_details_text", "steam_name" };

static struct
{
	short list_shown;
	char shown[MOD_DETAILS_LENGTH];
	char row_shown[STEAM_ROWS][2 * ROW_TEXT_LENGTH + 16];
	/* the picture's texture (a Workshop item's preview), and which */
	struct bitmap_data *picture;
	unsigned long long preview_key;
	/* the kind of text being typed (the host's; 0: none), in a text field
	on the row it was asked for on, and the field's caption */
	int typing;
	struct widget_instance *typing_row;
	char caption[64];
	/* the password's field opened as the account was passed on, before the
	host asked for it (steam_choose): its asking, when it comes, let go */
	boolean password_early;
	unsigned long password_early_at;
	/* the row chosen as last passed to the host: one the host chose since
	(a page's first item, as the page comes) is focused */
	short chosen_set;
} steam_screen;

static struct widget_instance *steam_row(struct widget_instance *widget)
{
	for (; widget; widget = widget->parent)
	{
		if (widget->name && !strncmp(widget->name, "op_steam_", 9))
			return widget;
	}
	return NULL;
}

static short steam_row_place(struct widget_instance *row)
{
	short place = row ? (short)(steam_screen_first() + atoi(row->name + 9) - 1) : NONE;

	return place >= 0 && place < steam_screen_count() ? place : NONE;
}

static void steam_text_cancel(void);

/* "port steam init" and "port steam close" */
static boolean steam_screen_reset(boolean opening)
{
	short index;

	steam_text_cancel();
	if (opening)
		steam_screen_open();
	else
		steam_screen_close();
	steam_screen.list_shown = NONE;
	steam_screen.shown[0] = 0;
	csmemset(steam_screen.row_shown, 0, sizeof(steam_screen.row_shown));
	for (index = 0; index < NUMBER_OF_MOD_TEXT_BOXES; index++)
	{
		mods_screen.fonts[index] = NONE;
		mods_screen.widths[index] = 0;
	}
	return TRUE;
}

/* a text the host asked for, typed in a text field on its row (the
system's keyboard on Android, text_field_open): A or Enter passes it on
(steam_text_done), B cancels (steam_text_cancel); a password's shown as
stars, and wiped once passed on */
static void steam_text_done(char const *text)
{
	int kind = steam_screen.typing;

	steam_screen.typing = 0;
	steam_screen.typing_row = NULL;
	(void)text;
	/* (text_field.text, which this wipes) */
	steam_screen_text_typed(kind, text_field.text, TRUE);
	csmemset(text_field.before, 0, sizeof(text_field.before));
}

static void steam_text_cancel(void)
{
	int kind = steam_screen.typing;

	if (!kind)
		return;
	steam_screen.typing = 0;
	steam_screen.typing_row = NULL;
	if (text_field_editing(NULL))
		text_field_end(FALSE);
	csmemset(text_field.text, 0, sizeof(text_field.text));
	csmemset(text_field.before, 0, sizeof(text_field.before));
	steam_screen_text_typed(kind, text_field.text, FALSE);
}

/* (a field let go of elsewhere: cancelled; else one opened, on the row
focused, if the host wants something typed) */
static void steam_text_update(struct widget_instance *focused)
{
	char initial[64];
	int secret = 0;
	int kind;

	if (steam_screen.typing && (!text_field_editing(steam_screen.typing_row) || !steam_screen.typing_row->visible))
		steam_text_cancel();
	kind = 0;
	/* (the host's asking comes a frame or more after the account, and is
	the first it asks for then; given up on after a few seconds) */
	if (steam_screen.password_early)
	{
		kind = steam_screen_text_wanted(initial, (int)sizeof(initial), &secret);
		csmemset(initial, 0, sizeof(initial));
		if (kind || system_milliseconds() - steam_screen.password_early_at > 5000)
			steam_screen.password_early = FALSE;
		if (kind == STEAM_TEXT_PASSWORD)
			kind = 0;
	}
	if (steam_screen.typing || text_field_editing(NULL) || !focused)
		return;
	if (!kind)
		kind = steam_screen_text_wanted(initial, (int)sizeof(initial), &secret);
	if (!kind)
		return;
	steam_screen_text_caption(kind, steam_screen.caption, (int)sizeof(steam_screen.caption));
	steam_screen.typing = kind;
	steam_screen.typing_row = focused;
	text_field_open(focused, initial, (short)(sizeof(initial) - 1), steam_text_done, secret ? TRUE : FALSE);
	csmemset(initial, 0, sizeof(initial));
}

/* "port steam update": the model's rows, as the Mods screen's; the MCC
catalog read again when the model put files in mcc_maps */
static void steam_update(struct widget_instance *list)
{
	struct widget_instance *row;
	struct widget_instance *focused;
	struct widget_instance *details = list->parameters.list.extended_description;
	short first;
	short chosen;
	short count;
	short focused_index;

	if (steam_screen_poll())
		mcc_maps_rescan();
	first = (short)steam_screen_first();
	chosen = (short)steam_screen_chosen();
	count = (short)steam_screen_count();
	/* (a list opened, or a row the host chose: that row focused) */
	if (steam_screen.list_shown != steam_screen_view() || chosen != steam_screen.chosen_set)
	{
		steam_screen.list_shown = (short)steam_screen_view();
		if (chosen < first || chosen >= first + STEAM_ROWS)
			first = (short)PIN(chosen - STEAM_ROWS / 2, 0, MAX(count - STEAM_ROWS, 0));
		focus_row(list, count ? (short)(chosen - first) : NONE);
		csmemset(steam_screen.row_shown, 0, sizeof(steam_screen.row_shown));
	}
	focused = steam_row(list->focused_child);
	focused_index = focused ? (short)(atoi(focused->name + 9) - 1) : NONE;
	if (focused_index == STEAM_ROWS - 1 && first + STEAM_ROWS < count && list_scrolls_at_end())
	{
		first++;
		focus_row(list, --focused_index);
	}
	else if (focused_index == 0 && first > 0 && list_scrolls_at_end())
	{
		first--;
		focus_row(list, ++focused_index);
	}
	if (first > 0 && first + STEAM_ROWS > count)
		first = (short)MAX(0, count - STEAM_ROWS);
	if (focused_index != NONE && first + focused_index < count)
		chosen = (short)(first + focused_index);
	steam_screen_set_first(first);
	steam_screen_set_chosen(chosen);
	steam_screen.chosen_set = chosen;
	steam_text_update(focused);
	for (row = list->child; row; row = row->next)
	{
		short place;
		short row_index;
		char name[ROW_TEXT_LENGTH];
		char state[ROW_TEXT_LENGTH];
		char shown[sizeof(steam_screen.row_shown[0])];

		if (!row->name || strncmp(row->name, "op_steam_", 9))
			continue;
		row->animation.current_frame_index = row == focused ? 1 : 0;
		place = steam_row_place(row);
		row->visible = place != NONE;
		if (place == NONE)
		{
			if (row == focused)
				focus_row(list, count ? (short)(count - 1 - first) : NONE);
			continue;
		}
		row_index = (short)PIN(atoi(row->name + 9) - 1, 0, STEAM_ROWS - 1);
		/* (the row being typed on: the text field, until it is done) */
		if (steam_screen.typing && row == steam_screen.typing_row)
		{
			wchar_t wide[ROW_TEXT_LENGTH];

			text_field_show(named(row, "steam_name", 0), "", TRUE);
			mods_wide_text("A: DONE", wide, ROW_TEXT_LENGTH);
			text_set(named(row, "steam_state", 0), wide);
			steam_screen.row_shown[row_index][0] = 0;
			continue;
		}
		steam_screen_row(place, name, sizeof(name), state, sizeof(state));
		snprintf(shown, sizeof(shown), "%s|%s|%ld", name, state, mods_screen.fonts[_mod_row_name]);
		if (strcmp(shown, steam_screen.row_shown[row_index]))
		{
			char shortened[MOD_DETAILS_LENGTH];
			wchar_t wide[ROW_TEXT_LENGTH];

			if (mods_text_fits(_mod_row_name, name, strlen(name)))
				snprintf(shortened, sizeof(shortened), "%s", name);
			else
				mods_text_shorten(_mod_row_name, name, strlen(name), shortened, sizeof(shortened));
			mods_wide_text(shortened, wide, ROW_TEXT_LENGTH);
			text_set(named(row, "steam_name", 0), wide);
			mods_wide_text(state, wide, ROW_TEXT_LENGTH);
			text_set(named(row, "steam_state", 0), wide);
			snprintf(steam_screen.row_shown[row_index], sizeof(steam_screen.row_shown[0]), "%s", shown);
		}
	}
	if (details)
	{
		char title[MOD_DETAILS_LENGTH];
		char text[MOD_DETAILS_LENGTH];
		char author[WORKSHOP_AUTHORS_NAME_SIZE];
		char wrapped[MOD_DETAILS_LENGTH];
		char shown[sizeof(steam_screen.shown)];
		wchar_t wide[MOD_DETAILS_LENGTH];

		steam_screen_details(count ? chosen : NONE, title, sizeof(title), text, sizeof(text), author, sizeof(author));
		if (steam_screen.typing)
		{
			snprintf(title, sizeof(title), "%s", steam_screen.caption);
			snprintf(text, sizeof(text), "Type it, then press A or Enter. B cancels.");
			author[0] = 0;
		}
		/* (made again only when what they show, or its fonts, change: the author before the texts, whose ends this
		may cut) */
		snprintf(shown, sizeof(shown), "%ld %d %ld %d|%s|%s|%s", mods_screen.fonts[_mod_details_name],
			mods_screen.widths[_mod_details_name], mods_screen.fonts[_mod_details_text],
			mods_screen.widths[_mod_details_text], author, title, text);
		if (strcmp(shown, steam_screen.shown))
		{
			snprintf(steam_screen.shown, sizeof(steam_screen.shown), "%s", shown);
			wrapped[0] = 0;
			mods_wrap(title, wrapped, sizeof(wrapped), _mod_details_name, 2, 0);
			mods_wide_text(wrapped, wide, NUMBEROF(wide));
			text_set_length(named(details, "steam_details_name", 0), wide, NUMBEROF(wide));
			wrapped[0] = 0;
			/* (an item's author, its publisher, under its description, which is cut short to leave its two lines) */
			if (author[0])
			{
				short lines = mods_wrap(text, wrapped, sizeof(wrapped), _mod_details_text, STEAM_DETAILS_LINES - 2, 0);
				char heading[sizeof(author) + 16];

				snprintf(heading, sizeof(heading), "Publisher\n%s", author);
				mods_wrap(heading, wrapped, sizeof(wrapped), _mod_details_text, lines + 2, lines);
			}
			else
				mods_wrap(text, wrapped, sizeof(wrapped), _mod_details_text, STEAM_DETAILS_LINES, 0);
			mods_wide_text(wrapped, wide, NUMBEROF(wide));
			text_set_length(named(details, "steam_details_text", 0), wide, NUMBEROF(wide));
		}
	}
}

/* "port steam choose" (A on a row) */
static boolean steam_choose(struct widget_instance *widget)
{
	short place = steam_row_place(steam_row(widget));

	if (steam_screen.typing)
	{
		struct widget_instance *row = steam_screen.typing_row;

		ui_play_audio_feedback_sound(SOUND_FORWARD);
		if (!text_field_editing(NULL))
			return TRUE;
		/* (an empty account, password or code: Android's keyboard brought
		back, which a tap on the row asks for once it has been closed;
		passed on, it would be ignored and the sign-in left) */
		if (!text_field.text[0] && steam_screen.typing != STEAM_TEXT_SEARCH)
		{
			platform_text_field(TRUE, text_field.masked);
			return TRUE;
		}
		/* (A on the field: what was typed passed on; after the account, the
		password's field opened in the same frame, which the host asks for
		next: a keyboard hidden and asked for again a frame or two later is
		not shown by Android) */
		if (steam_screen.typing == STEAM_TEXT_ACCOUNT)
		{
			text_field_end(TRUE);
			steam_screen_text_caption(STEAM_TEXT_PASSWORD, steam_screen.caption, (int)sizeof(steam_screen.caption));
			steam_screen.typing = STEAM_TEXT_PASSWORD;
			steam_screen.typing_row = row;
			steam_screen.password_early = TRUE;
			steam_screen.password_early_at = system_milliseconds();
			text_field_open(row, "", 63, steam_text_done, TRUE);
			return TRUE;
		}
		text_field_end(TRUE);
		return TRUE;
	}
	if (place == NONE)
		place = (short)steam_screen_chosen();
	steam_screen_set_chosen(place);
	steam_screen.chosen_set = place;
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	steam_screen_choose(place);
	return TRUE;
}

/* "port steam back" (B, and BACK): a sign-in under way cancelled, a list
left for the hub, else away */
static boolean steam_back(struct widget_instance *widget, boolean *widget_deleted)
{
	ui_play_audio_feedback_sound(SOUND_BACK);
	if (steam_screen.typing)
	{
		steam_text_cancel();
		return TRUE;
	}
	if (steam_screen_back())
		return TRUE;
	ui_widget_port_go_back(widget);
	*widget_deleted = TRUE;
	return TRUE;
}

/* the texture of what steam_picture shows: the chosen Workshop item's
preview, copied in once for each item chosen; NULL for none */
static struct bitmap_data *steam_picture_texture(void)
{
	unsigned long long key = 0;

	if (!steam_screen_picture(&key, NULL))
		return NULL;
	if (!steam_screen.picture)
	{
		steam_screen.picture = bitmap_2d_new(STEAM_TEXTURE, STEAM_TEXTURE, 0, 11 /* a8r8g8b8 */);
		if (steam_screen.picture && !rasterizer_bitmap_new(steam_screen.picture))
		{
			bitmap_delete(steam_screen.picture);
			steam_screen.picture = NULL;
		}
		if (!steam_screen.picture)
			return NULL;
		steam_screen.preview_key = 0;
	}
	if (steam_screen.preview_key != key)
	{
		if (steam_screen_picture(&key, (unsigned int *)steam_screen.picture->base_address) != STEAM_PICTURE_SIDE)
			return NULL;
		rasterizer_bitmap_changed(steam_screen.picture);
		steam_screen.preview_key = key;
	}
	return steam_screen.picture;
}

/* (steam_picture's text box drawn: the picture over its bounds) */
static void steam_picture_draw(rectangle2d const *bounds)
{
	struct bitmap_data *picture = steam_picture_texture();
	rectangle2d source;

	if (!picture)
		return;
	source.x0 = source.y0 = 0;
	source.x1 = source.y1 = STEAM_TEXTURE;
	draw_bitmap_in_rect(picture, bounds, &source, NULL, 0xFFFFFFFFUL, NULL, TRUE);
}

/* ui_widget.c's: a text box drawn, at the bounds its text was drawn in
(its font and justification still set): a lobby row's player talking in
voice chat (or muted) has a speaker just left of their name
(port/linux/game/network_voice.c) */
/* Only the PC join screen reuses this Xbox-authored label in a wider panel.
 * Supply its parent's horizontal bounds; the feature owns mixed-run layout. */
void pc_menu_widget_text_bounds(long tag, rectangle2d *bounds, short *text_offset);

/* The compact pause footer has room after SELECT, but little before CANCEL.
 * Recover its spare gap and balance the added width around its center. Full-size
 * legends instead have spare space on their left. Shift the whole widget so
 * its text and mouse target follow the keycap. */
short menu_functions_glyph_offset(struct widget_instance *widget)
{
    struct widget_instance *sibling;
    char const *name, *leaf;
    rectangle2d bounds;
    short text_offset, extra = 0, balance = 0, width, button, accept_x = 0, label_end = 0, gap = 0;
    boolean compact;
    if (!widget->parent || !menu_button_glyph_keyboard_active(controller_of(widget))) return 0;
    if (menu_button_glyph_key_width(0) <= 0) return 0;
    if (mcc_pause_owns(widget->parent->definition_tag_index))
        return mcc_pause_key_offset(widget->parent->definition_tag_index,
            widget->definition_tag_index, menu_button_glyph_compact_key_width(0), menu_button_glyph_compact_key_width(1));
    name = tag_get_name(widget->parent->definition_tag_index);
    leaf = name ? strrchr(name, '\\') : NULL;
    if (!leaf || (strcmp(leaf, "\\button_key") && strcmp(leaf, "\\button_key_options") &&
        strcmp(leaf, "\\mp_button_key") && strcmp(leaf, "\\button_key_sm") &&
        strcmp(leaf, "\\confirm_buttons"))) return 0;
    compact = !strcmp(leaf, "\\button_key_sm");
    /* Confirmation legends use confirm_buttons while containing the same
     * small face-button slots as the pause footer. Match their authored slots. */
    for (sibling = widget->parent->child; sibling; sibling = sibling->next)
    {
        name = tag_get_name(sibling->definition_tag_index);
        leaf = name ? strrchr(name, '\\') : NULL;
        if (leaf && !strcmp(leaf, "\\a_butn_sm")) compact = TRUE;
    }
    if (compact)
    {
        /* These groups have varying authored gaps. Recover spare
         * space or add missing space, keeping eight units after CANCEL. */
        for (sibling = widget->parent->child; sibling; sibling = sibling->next)
        {
            name = tag_get_name(sibling->definition_tag_index);
            leaf = name ? strrchr(name, '\\') : NULL;
            if (leaf && !strcmp(leaf, "\\a_butn_sm")) accept_x = sibling->horizontal_offset;
        }
        for (sibling = widget->parent->child; sibling; sibling = sibling->next)
        {
            name = tag_get_name(sibling->definition_tag_index);
            leaf = name ? strrchr(name, '\\') : NULL;
            if (!leaf || leaf[1] != '=' || sibling->horizontal_offset >= accept_x) continue;
            pc_menu_widget_text_bounds(sibling->definition_tag_index, &bounds, &text_offset);
            label_end = MAX(label_end, sibling->horizontal_offset + bounds.x1);
        }
        if (label_end) gap = accept_x - label_end - 8;
    }
    for (sibling = widget->parent->child; sibling; sibling = sibling->next)
    {
        name = tag_get_name(sibling->definition_tag_index);
        leaf = name ? strrchr(name, '\\') : NULL;
        if (!leaf) continue;
        button = (!strcmp(leaf, "\\a_butn") || !strcmp(leaf, "\\a_butn_sm")) ? 0 :
            (!strcmp(leaf, "\\b_butn") || !strcmp(leaf, "\\b_butn_sm")) ? 1 :
            (!strcmp(leaf, "\\x_butn") || !strcmp(leaf, "\\x_butn_sm")) ? 2 :
            (!strcmp(leaf, "\\y_butn") || !strcmp(leaf, "\\y_butn_sm")) ? 3 : NONE;
        if (button == NONE) continue;
        width = compact ? menu_button_glyph_compact_key_width(button) : menu_button_glyph_key_width(button);
        pc_menu_widget_text_bounds(sibling->definition_tag_index, &bounds, &text_offset);
        width = MAX(0, width - (bounds.x1 - bounds.x0));
        /* Compact footers are B/CANCEL followed by A/SELECT (or A/OK).
         * Balance the extra width on both ends around the authored center. */
        if (compact && button == 0) width -= gap;
        if (compact) balance += button == 0 ? width : button == 1 ? -width : 0;
        if (compact ? button != 0 || sibling->horizontal_offset > widget->horizontal_offset :
            sibling->horizontal_offset <= widget->horizontal_offset) continue;
        extra += width;
    }
    return compact ? extra - balance / 2 : -extra;
}

/* MCC's generated footer icons carry their button identity in the parent. */
short menu_functions_glyph_button(struct widget_instance *widget, short native)
{
    if (native == NONE && widget->parent)
        return mcc_pause_key_button(widget->parent->definition_tag_index, widget->definition_tag_index);
    return native;
}

static boolean join4_text(struct widget_instance *widget, rectangle2d const *bounds);
static void join4_footer(struct widget_instance *widget, rectangle2d const *bounds);

/* the list gives focus to the row. Only its first child is the label */
static boolean menu_option_label(struct widget_instance *widget, rectangle2d const *bounds)
{
	struct widget_instance *parent = widget->parent, *list = parent->parent;
	rectangle2d label, row;
	real_rectangle2d capitals;
	short ignored;
	real middle, y;

	if (!list || parent->child != widget || strncmp(parent->name, "op_", 3) ||
		!list->name || !strstr(list->name, "_menu") || !pc_menu_tag(widget->definition_tag_index))
		return FALSE;
	/* (the text offset moves only the top of the box. Its bottom
	still gives the row origin, even for Display's shorter rows) */
	pc_menu_widget_text_bounds(widget->definition_tag_index, &label, &ignored);
	pc_menu_widget_text_bounds(parent->definition_tag_index, &row, &ignored);
	middle = bounds->y1 - label.y1 - widget->vertical_offset + (row.y0 + row.y1) * 0.5f;
	rasterizer_unicode_string_ink_bounds(bounds, L"H", &capitals);
	y = middle - (capitals.y0 + capitals.y1) * 0.5f;
	if (list->focused_child == parent)
		menu_draw_selected_text(bounds, widget->parameters.text_box.text, 1.0f, 0, y);
	else
		rasterizer_draw_unicode_string_offset(bounds, widget->parameters.text_box.text, 0, y);
	return TRUE;
}

boolean menu_functions_glyph_text(struct widget_instance *widget, rectangle2d const *bounds,
	struct widget_instance const *message)
{
	struct widget_instance *parent = widget->parent;

	if (!parent || !parent->name)
		return FALSE;
	/* (display_error puts the error code in the first text box and
	places the dismiss label to the right of the dialog) */
	if (parent->parent && parent->parent->widget_is_error_dialog && widget->name &&
		!strcmp(widget->name, "=dismiss") && parent->child && parent->child->type == 1)
	{
		short code = parent->child->parameters.text_box.string_list_index;
		rectangle2d footer = *bounds;

		/* Port messages borrow a saved-game error code. Only the current
		   message box identifies one. */
		if (parent->child != message && code != _error_network_server_shut_down && code != _error_network_connection_lost)
			return FALSE;
		/* (only 240 units of the padded panel are visible) */
		footer.x0 += parent->child->horizontal_offset - widget->horizontal_offset;
		footer.x1 = footer.x0 + 240;
		footer.y1 -= 2;
		if (!menu_error_prompt(footer, parent->child == message))
			return FALSE;
		ui_widget_port_button_target(widget, &footer, BUTTON_A);
		return TRUE;
	}
	if (menu_option_label(widget, bounds))
		return TRUE;
	if (parent->focused_child == widget && (!strcmp(parent->name, "profile_edit_select_list") ||
		!strcmp(parent->name, "multiplayer_type_select_list")) && pc_menu_tag(widget->definition_tag_index))
	{
		menu_draw_selected_text(bounds, widget->parameters.text_box.text, 1.0f, 0, 0);
		return TRUE;
	}
	return !strncmp(parent->name, "join4_qtr_", 10) && pc_menu_tag(parent->definition_tag_index) &&
		join4_text(widget, bounds);
}

static boolean map_vote_draw(struct widget_instance *widget, rectangle2d const *bounds);
static void lobby_draw(struct widget_instance *surface, rectangle2d const *bounds);

void menu_functions_text_box_drawn(struct widget_instance *widget, rectangle2d const *bounds)
{
	short row;

	/* (a map can supply widgets with the same names as the port's menus) */
	if (pc_menu_tag(widget->definition_tag_index))
	{
		if (widget->name && !strcmp(widget->name, "join4_hint"))
		{
			join4_footer(widget, bounds);
			return;
		}
		if (widget->name && !strcmp(widget->name, "browser_surface"))
		{
			menu_browser_draw(bounds, &lobby_browser.view, controller_of(widget));
			return;
		}
		if (widget->name && (!strcmp(widget->name, "lobby_surface") || !strcmp(widget->name, "preview_surface")))
		{
			lobby_draw(widget, bounds);
			return;
		}
		if (map_vote_draw(widget, bounds))
			return;
	}

	/* (the Steam Workshop's picture) */
	if (widget->name && !strcmp(widget->name, "steam_picture"))
	{
		steam_picture_draw(bounds);
		return;
	}
	/* (the Mods screen's texts, and the Steam Workshop's in their places:
	the fonts and widths their lines are measured in, mods_text_fits) */
	for (row = 0; widget->name && row < NUMBER_OF_MOD_TEXT_BOXES; row++)
	{
		if (!strcmp(widget->name, mod_text_box_names[row]) || !strcmp(widget->name, steam_text_box_names[row]))
		{
			mods_screen.fonts[row] = draw_string_get_font();
			mods_screen.widths[row] = (short)(bounds->x1 - bounds->x0);
			return;
		}
	}
}

static boolean map_vote_lobby_check(void);
static boolean map_vote_open(void);

/* whether a line fits across the lobby's game data box, measured in its font as mods_text_fits measures (counted
before the box is first drawn) */
static boolean lobby_line_fits(wchar_t const *line)
{
	static real_argb_color const white = { 1.0f, 1.0f, 1.0f, 1.0f };
	rectangle2d bounds;
	rectangle2d text_bounds;
	rectangle2d cursor;

	if (lobby_data_box.font == NONE)
		return ustrlen(line) <= LOBBY_LINE_CHARACTERS;
	bounds.x0 = 0;
	bounds.y0 = 0;
	bounds.x1 = 0x3FFF;
	bounds.y1 = 480;
	draw_string_set_draw_mode(lobby_data_box.font, NONE, 0, 0, &white);
	draw_unicode_string_compute_bounds(&bounds, line, &text_bounds, &cursor);
	return MAX(text_bounds.x1, cursor.x0) - bounds.x0 <= lobby_data_box.width - MOD_TEXT_MARGIN;
}

/* the publisher of the Workshop item named by the host, even if this
machine is still downloading it, or of the local MCC package */
static boolean lobby_author_line(char const map_name[128], wchar_t *line, short size)
{
	struct mcc_workshop_item item;
	char const *item_id = item.id;
	char author[WORKSHOP_AUTHORS_NAME_SIZE];
	wchar_t wide[WORKSHOP_AUTHORS_NAME_SIZE + 1];
	short length, kept;

	if (!mcc_level_name(map_name))
		return FALSE;
	if (!mcc_workshop_wire_unpack(map_name, &item))
	{
		short index = mcc_maps_find(map_name);

		if (index == NONE)
			return FALSE;
		item_id = mcc_maps_item_id(index);
	}
	if (!workshop_authors_get(item_id, author, sizeof(author)))
		return FALSE;
	mods_wide_text(author, wide, NUMBEROF(wide));
	length = (short)ustrlen(wide);
	for (kept = length; ; kept--)
	{
		wide[kept] = 0;
		line[0] = 0;
		text_append(line, size, L"Publisher: ");
		text_append(line, size, wide);
		if (kept < length)
			text_append(line, size, L"...");
		if (!kept || lobby_line_fits(line))
			return TRUE;
	}
}

static struct network_game *lobby_game(void)
{
	void *client = global_network_game_client_get();
	short state_data;

	return client && network_game_client_get_state(client, &state_data) >= _client_state_pregame ?
		network_game_client_get_game(client) : NULL;
}

static short lobby_focused_row(struct widget_instance *list)
{
	short row = list->focused_child ? sibling_index(list->focused_child) : NONE;

	return row < 2 * LOBBY_ROWS ? row : NONE;
}

static void lobby_page_counts(struct lobby_pages *pages, boolean teams, short red, short total, short port)
{
	short column;

	if (pages->teams != teams)
		pages->first[0] = pages->first[1] = 0;
	pages->teams = teams;
	pages->paired = teams && menu_controller_navigation(port);
	pages->count[0] = teams ? red : total;
	pages->count[1] = total - pages->count[0];
	if (pages->paired)
	{
		short first = MAX(pages->first[0], pages->first[1]);
		short count = MAX(pages->count[0], pages->count[1]);

		/* (a single trigger pair turns both columns, even past the shorter team's end) */
		pages->first[0] = pages->first[1] = (short)MIN(first, (count - 1) / LOBBY_ROWS * LOBBY_ROWS);
		return;
	}
	for (column = 0; column < 2; column++)
	{
		if (pages->first[column] >= pages->count[column])
			pages->first[column] = (short)((pages->count[column] - 1) / LOBBY_ROWS * LOBBY_ROWS);
	}
}

static void lobby_scroll(struct lobby_pages *pages, short column, short direction)
{
	short count = pages->paired ? MAX(pages->count[0], pages->count[1]) : pages->count[column];
	short last = (short)((count - 1) / LOBBY_ROWS * LOBBY_ROWS);

	if (!pages->teams && pages == &multiplayer.lobby_pages)
		last = (short)MAX(0, pages->count[0] - LOBBY_ROWS);
	pages->first[column] = (short)PIN(pages->first[column] + direction * LOBBY_ROWS, 0, last);
	if (pages->paired)
		pages->first[!column] = pages->first[column];
}

static boolean lobby_page(struct widget_instance *button)
{
	boolean preview = !strcmp(screen_of(button)->name, "preview_screen");
	short column = sibling_index(button) / 2;

	lobby_scroll(preview ? &multiplayer.preview_pages : &multiplayer.lobby_pages,
		column, !strcmp(button->name, "lobby_previous") ? -1 : 1);
	return TRUE;
}

static boolean lobby_controller_button(struct widget_instance *screen, short button, short controller,
	boolean *widget_deleted)
{
	struct widget_instance *list = screen->focused_child;
	struct widget_instance *bar, *action;
	boolean preview = !strcmp(screen->name, "preview_screen");
	boolean host;

	if ((!preview && strcmp(screen->name, "lobby_screen")) || !list || !list->visible || list->disabled ||
		!list->name || strcmp(list->name, preview ? "preview_list" : "lobby_list"))
		return FALSE;
	if (button == _gamepad_analog_button_left_trigger || button == _gamepad_analog_button_right_trigger)
	{
		struct lobby_pages *pages = preview ? &multiplayer.preview_pages : &multiplayer.lobby_pages;
		short first;

		/* (the first trigger press can itself switch the menu from the keyboard) */
		if (pages->teams && !pages->paired)
			lobby_page_counts(pages, TRUE, pages->count[0], pages->count[0] + pages->count[1], controller);
		first = pages->first[0];
		lobby_scroll(pages, 0, button == _gamepad_analog_button_left_trigger ? -1 : 1);
		if (pages->first[0] != first)
		{
			/* (list_scroll scrolls one row back at either end of the live roster) */
			if (!preview && !pages->teams)
			{
				short row = lobby_focused_row(list);

				if (row == 0 || row == LOBBY_ROWS - 1)
					focus_row(list, row ? LOBBY_ROWS - 2 : 1);
			}
			ui_play_audio_feedback_sound(SOUND_CURSOR);
		}
		return TRUE;
	}
	/* (the lobby already owns B and the client's Y, including split screen) */
	if (button != BUTTON_A && button != BUTTON_Y)
		return FALSE;
	host = !preview && global_network_game_server_get() != NULL;
	if (!host && button == BUTTON_Y)
		return FALSE;
	if (button == BUTTON_A && !preview)
	{
		char const *focus = focused_leaf(screen)->name;

		if (focus && (!strcmp(focus, "lobby_button_team") || !strcmp(focus, "lobby_button_vote") ||
			(host && !strcmp(focus, "lobby_button_add"))))
			return FALSE;
	}
	if (controller > 0)
		return TRUE;
	bar = named(list, preview ? "preview_button_bar" : host ? "lobby_host_bar" : "lobby_client_bar", 0);
	action = named(bar, preview ? "preview_button_join" : button == BUTTON_Y ? "lobby_button_setup" :
		host ? "lobby_button_host_start" : "lobby_button_start", 0);
	if (action && bar->visible && !bar->disabled && action->visible && !action->disabled)
		ui_widget_port_dispatch_event(action, BUTTON_A, controller, widget_deleted);
	return TRUE;
}

/* the usual wheel moves focus onto the buttons after the last
visible player, leaving the rest of the roster out of reach */
boolean pc_menu_lobby_scroll(struct widget_instance *screen, short x, short y, short steps)
{
	struct lobby_pages *pages;

	if (screen && screen->name && (!strcmp(screen->name, "server_browser_screen") ||
		!strcmp(screen->name, "join_game_screen")) &&
		pc_menu_tag(screen->definition_tag_index) && y >= 65 && y < 371 &&
		x >= lobby_browser.view.margin && x < 640 - lobby_browser.view.margin)
	{
		struct widget_instance *list = named(screen, "join_game_items_list", 0);

		if (list && list->visible && lobby_browser.count)
		{
			browser_choose(list, (short)PIN(lobby_browser.chosen - steps, 0, lobby_browser.count - 1), TRUE);
			return TRUE;
		}
		return FALSE;
	}
	if (!screen || !screen->name || !pc_menu_tag(screen->definition_tag_index) ||
		x < 20 || x >= 387 || y < 83 || y >= 396)
		return FALSE;
	if (!strcmp(screen->name, "preview_screen"))
		pages = &multiplayer.preview_pages;
	else if (!strcmp(screen->name, "lobby_screen"))
	{
		pages = &multiplayer.lobby_pages;
		if (!pages->teams)
		{
			if (pages->count[0] <= LOBBY_ROWS)
				return FALSE;
			pages->first[0] = (short)PIN(pages->first[0] - steps, 0, pages->count[0] - LOBBY_ROWS);
			return TRUE;
		}
	}
	else
		return FALSE;
	lobby_scroll(pages, pages->teams && x >= 204, steps > 0 ? -1 : 1);
	return TRUE;
}

static void lobby_page_buttons(struct widget_instance *list, struct lobby_pages const *pages)
{
	struct widget_instance *bar = named(list, "lobby_pages", 0);
	struct widget_instance *button;
	short i = 0;

	if (!bar)
		return;
	bar->visible = pages->count[0] > LOBBY_ROWS || pages->count[1] > LOBBY_ROWS;
	for (button = bar->child; button && i < 4; button = button->next, i++)
	{
		static short const positions[] = { 6, 127, 188, 309 };

		button->visible = pages->paired ? i < 2 && bar->visible : pages->count[i / 2] > LOBBY_ROWS;
		button->horizontal_offset = pages->teams && !pages->paired ? positions[i] : i ? 242 : 77;
	}
	if (bar->visible && list->focused_child == bar && !bar->focused_child)
		focus_row(bar, pages->first[0] ? 0 : 1);
	focus_off_hidden(bar);
}

static boolean lobby_column(struct widget_instance *row)
{
	struct lobby_pages const *pages = &multiplayer.lobby_pages;
	short index = sibling_index(row);
	short column = index < LOBBY_ROWS ? 1 : 0;
	short shown = pages->count[column] - pages->first[column];

	if (pages->teams && shown > 0)
	{
		focus_row(row->parent, column * LOBBY_ROWS + MIN(index % LOBBY_ROWS, shown - 1));
		ui_play_audio_feedback_sound(SOUND_CURSOR);
	}
	return TRUE;
}

/* group the display by team without reordering the network slots.
The selected slot can move to another page when a player changes sides */
static void lobby_refresh_players(struct widget_instance *list, struct network_game *game, boolean teams)
{
	static short slots[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];
	struct lobby_pages *pages = &multiplayer.lobby_pages;
	short selected = NONE;
	short row = lobby_focused_row(list);
	short team, index, red = 0;
	short local = network_game_client_get_local_machine_index();

	if (teams && pages->teams && row != NONE)
	{
		short column = row / LOBBY_ROWS;
		short old = pages->first[column] + row % LOBBY_ROWS;

		if (old < pages->count[column])
			selected = slots[old + (column ? pages->count[0] : 0)];
	}
	/* (Switch Team can have focus instead of the player's old row) */
	if (game && teams && pages->teams && local != NONE)
	{
		for (index = 0; index < lobby_player_count; index++)
		{
			struct network_player *player = &game->players[slots[index]];

			if (network_player_is_valid(player) && player->machine_index == local &&
				(player->team_index != 0) != (index >= pages->count[0]))
			{
				selected = slots[index];
				break;
			}
		}
	}
	lobby_player_count = 0;
	for (team = 0; game && team < (teams ? 2 : 1); team++)
	{
		for (index = 0; index < HALO_PORT_MAXIMUM_NETWORK_PLAYERS; index++)
		{
			struct network_player *player = &game->players[index];

			if (!network_player_is_valid(player) || (teams && (player->team_index != 0) != team))
				continue;
			slots[lobby_player_count] = index;
			lobby_players[lobby_player_count++] = player;
		}
		if (!team)
			red = lobby_player_count;
	}
	lobby_page_counts(pages, teams, red, lobby_player_count, controller_of(list));
	if (selected != NONE)
	{
		for (index = 0; index < lobby_player_count; index++)
		{
			short column = index >= red;
			short offset = column ? index - red : index;

			if (slots[index] != selected)
				continue;
			pages->first[column] = (short)(offset / LOBBY_ROWS * LOBBY_ROWS);
			if (pages->paired)
				pages->first[!column] = pages->first[column];
			focus_row(list, column * LOBBY_ROWS + offset % LOBBY_ROWS);
			break;
		}
	}
}


/* "port lobby update": match each visible row to its player before the
screen is drawn and the mouse targets collected */
static void lobby_update(struct widget_instance *surface)
{
	struct network_game *game = lobby_game();
	struct widget_instance *screen = screen_of(surface);
	struct widget_instance *list = named(screen, "lobby_list", 0);
	struct lobby_pages *pages = &multiplayer.lobby_pages;
	struct widget_instance *team_button = named(list, "lobby_button_team", 0);
	struct widget_instance *vote_button = named(list, "lobby_button_vote", 0);
	boolean empty = !lobby_player_count;
	boolean host = global_network_game_server_get() != NULL;
	struct widget_instance *row;
	boolean campaign = game_cooperative(game);
	boolean vote;
	short index;

	if (!list)
		return;
	vote = map_vote_lobby_check();
	lobby_refresh_players(list, game, game && !campaign && game->variant.universal_variant.teams);
	if (!pages->teams)
	{
		list_scroll(list, &pages->first[0], lobby_player_count, LOBBY_ROWS);
		pages->first[0] = (short)MIN(pages->first[0], MAX(0, lobby_player_count - LOBBY_ROWS));
	}
	for (index = 0, row = list->child; row && index < 2 * LOBBY_ROWS; index++, row = row->next)
	{
		short column = index / LOBBY_ROWS;

		row->visible = pages->first[column] + index % LOBBY_ROWS < pages->count[column];
		if (row->visible && !column)
			pc_menu_widget_set_size(row->definition_tag_index, pages->teams ? 181 : 363, 31 - index % 2);
	}
	lobby_page_buttons(list, pages);
	visible_set(team_button, game && !campaign && !vote && game->variant.universal_variant.teams);
	if (game && team_button && vote_button)
	{
		short top = menu_lobby_action_y(mcc_level_name(game->map.name), campaign) - 17;

		team_button->vertical_offset = vote_button->vertical_offset = top;
	}
	visible_set(vote_button, vote);
	visible_set(named(list, "lobby_client_bar", 0), !host);
	visible_set(named(list, "lobby_button_bar", 0), host);
	visible_set(named(list, "lobby_host_bar", 0), host);
	if (empty && lobby_player_count)
		focus_row(list, 0);
	focus_off_hidden(list);
}

static struct advertised_game *preview_game(void);
static void preview_profiles(wchar_t *text, short size);
static boolean preview_has_room(struct advertised_game const *game, short players);

static void lobby_draw(struct widget_instance *surface, rectangle2d const *bounds)
{
	boolean prejoin = !strcmp(surface->name, "preview_surface");
	struct widget_instance *list = named(screen_of(surface), prejoin ? "preview_list" : "lobby_list", 0);
	struct widget_instance *focus;
	struct network_game const *game = NULL;
	struct lobby_view view = { 0 };
	struct lobby_summary summary;
	wchar_t profiles[ROW_TEXT_LENGTH];
	wchar_t map[ROW_TEXT_LENGTH], difficulty[ROW_TEXT_LENGTH], publisher[ROW_TEXT_LENGTH * 2];

	if (!list)
		return;
	view.elapsed = system_milliseconds() - surface->creation_time;
	view.port = controller_of(surface);
	if (prejoin)
	{
		struct advertised_game *advertisement = preview_game();

		if (!advertisement)
			return;
		preview_profiles(profiles, NUMBEROF(profiles));
		view.profiles = profiles;
		view.dedicated = lobby_joined_dedicated;
		view.open = preview_has_room(advertisement, lobby_local_player_count());
		view.preview = multiplayer.preview;
		if (!view.preview)
		{
			byte kind = advertised_game_kind(advertisement);

			summary.server = advertisement->game_name;
			summary.map = advertisement->map_name;
			view.cooperative = advertisement->engine_type == game_engine_none;
			summary.mode = view.cooperative ? L"CO-OP CAMPAIGN" :
				!kind && advertisement->has_teams && advertisement->engine_type == game_engine_slayer ?
				L"TEAM SLAYER" : game_kind_name(advertisement->engine_type, kind, FALSE);
			summary.maximum = advertisement->maximum_player_count;
			summary.machines = advertisement->machine_count;
			view.summary = &summary;
			view.count = advertisement->player_count;
		}
		else
		{
			game = &view.preview->game;
			view.count = game->player_count;
			view.pages = multiplayer.preview_pages;
			view.focused = view.local_machine = NONE;
			view.host_machine = view.preview->host;
		}
	}
	else if ((game = lobby_game()) != NULL)
	{
		view.host = global_network_game_server_get() != NULL;
		view.dedicated = !view.host && (lobby_joined_dedicated || network_game_client_joined_dedicated());
		view.players = lobby_players;
		view.count = lobby_player_count;
		view.pages = multiplayer.lobby_pages;
		view.focused = lobby_focused_row(list);
		view.local_machine = network_game_client_get_local_machine_index();
		view.host_machine = view.host ? view.local_machine :
			view.dedicated ? NONE : network_chat_lobby_host_machine();
		view.local_players = lobby_local_player_count();
		view.split_screen = network_game_is_splitscreen_local();
		view.seconds = network_game_client_get_seconds_to_game_start(global_network_game_client_get());
	}
	view.game = game;
	if (game)
	{
		struct widget_instance *vote = named(list, "lobby_button_vote", 0);

		view.voting = !prejoin && vote && vote->visible;
		view.cooperative = prejoin ? game->variant.game_engine_index == game_engine_none : game_cooperative(game);
		focus = focused_leaf(list);
		view.action_focused = focus == (view.voting ? vote : named(list, "lobby_button_team", 0));
		view.page_focus = focus && focus->parent && focus->parent == named(list, "lobby_pages", 0) ?
			sibling_index(focus) : NONE;
		if (view.cooperative)
		{
			map_difficulty_text((short)PIN(game->difficulty, 0, 3), difficulty);
			view.difficulty = difficulty;
		}
	}
	if (game || view.summary)
	{
		char const *path = game ? game->map.name : summary.map;

		map_display_name(path, map);
		view.map_name = map;
		view.mcc = mcc_level_name(path);
		if (view.mcc)
		{
			short i;

			lobby_data_box.font = draw_string_get_font();
			lobby_data_box.width = 212;
			for (i = 0; map[i]; i++)
				if (map[i] >= L'a' && map[i] <= L'z')
					map[i] -= L'a' - L'A';
			if (lobby_author_line(path, publisher, NUMBEROF(publisher)))
				view.publisher = publisher + ustrlen(L"Publisher: ");
		}
	}
	menu_lobby_draw(bounds, &view);
}

/* ---- a dedicated server's map vote (network_map_vote.c). B returns to
the lobby, X re-opens an active vote, and A votes for the focused choice. */

#define MAP_VOTE_WINNER_MILLISECONDS 3000

static struct
{
	short opened_round;
	unsigned long session;
	unsigned long winner_at;
	boolean showing_winner;
	boolean closing;
	short column;
	boolean choice_focused;
	short preview;
	unsigned long preview_since;
	struct network_map_vote_status status;
} map_vote_screen = { NONE };

static void map_vote_begin(struct network_map_vote_status const *status)
{
	menu_map_previews_dispose(MENU_PREVIEW_VOTE);
	map_vote_screen.opened_round = status->round;
	map_vote_screen.session = status->session;
	map_vote_screen.showing_winner = FALSE;
	map_vote_screen.closing = FALSE;
	map_vote_screen.column = 0;
	map_vote_screen.preview = NONE;
}

/* (the round on the wire is a byte, local to one server) */
static boolean map_vote_new(struct network_map_vote_status const *status)
{
	return status->session != map_vote_screen.session || status->round != map_vote_screen.opened_round;
}

static boolean map_vote_lobby_check(void)
{
	struct network_map_vote_status status;

	if (!network_map_vote_status_get(&status) || status.winner != NONE)
		return FALSE;
	if (map_vote_new(&status))
	{
		map_vote_begin(&status);
		ui_widget_port_post_button(0, BUTTON_X);
	}
	return TRUE;
}

static boolean map_vote_open(void)
{
	struct network_map_vote_status status;

	return network_map_vote_status_get(&status) && status.winner == NONE;
}

static boolean map_vote_choose(struct widget_instance *widget)
{
	struct network_map_vote_status status;

	if (!network_map_vote_status_get(&status) || map_vote_new(&status) ||
		!network_map_vote_choose(sibling_index(widget)))
		return campaign_fail();
	ui_play_audio_feedback_sound(SOUND_FORWARD);
	return TRUE;
}

static void map_vote_focus(struct widget_instance *list, short choice)
{
	if (choice != focused_row(list))
	{
		focus_row(list, choice);
		ui_play_audio_feedback_sound(SOUND_CURSOR);
	}
}

static boolean map_vote_move(struct widget_instance *list, struct event_record *event)
{
	struct network_map_vote_status const *status = &map_vote_screen.status;
	short row = focused_row(list);
	short dx = 0, dy = 0;

	if (status->winner != NONE || !status->count)
		return TRUE;
	/* (event_manager.c's first event after null is left stick) */
	if (event->type == 1)
	{
		if (event->data.stick.y == SHORT_MIN || event->data.stick.y == SHORT_MAX)
			dy = event->data.stick.y < 0 ? 1 : -1;
		else
			dx = event->data.stick.x < 0 ? -1 : 1;
	}
	else
	{
		switch (event->data.button.index)
		{
		case _gamepad_binary_button_dpad_up: dy = -1; break;
		case _gamepad_binary_button_dpad_down: dy = 1; break;
		case _gamepad_binary_button_dpad_left: dx = -1; break;
		case _gamepad_binary_button_dpad_right: dx = 1; break;
		default: return FALSE;
		}
	}
	if (row != NONE)
		map_vote_screen.column = menu_map_vote_column(status->count, row);
	map_vote_focus(list, menu_map_vote_move(status->count, row, map_vote_screen.column, dx, dy));
	return TRUE;
}

/* (the wheel follows server order even in the grid, stopping at the ends) */
boolean pc_menu_map_vote_scroll(struct widget_instance *widget, long steps)
{
	struct widget_instance *list;
	struct network_map_vote_status const *status = &map_vote_screen.status;
	short row;

	if (!widget->name || strcmp(widget->name, "map_vote_screen") || !pc_menu_tag(widget->definition_tag_index))
		return FALSE;
	list = named(widget, "map_vote_list", 0);
	if (list && status->count && status->winner == NONE)
	{
		row = focused_row(list);
		if (row != NONE)
			map_vote_focus(list, (short)PIN(row - PIN(steps, -4, 4), 0, status->count - 1));
	}
	return TRUE;
}

static void map_vote_update(struct widget_instance *list)
{
	struct network_map_vote_status *status = &map_vote_screen.status;
	struct widget_instance *item = list->child;
	boolean heard = network_map_vote_status_get(status);
	unsigned long now = system_milliseconds();
	short row;

	if (heard && map_vote_new(status))
		map_vote_begin(status);
	if (heard && !map_vote_screen.closing)
		menu_map_vote_previews_update(status);
	if (heard && status->winner != NONE && !map_vote_screen.showing_winner)
	{
		map_vote_screen.showing_winner = TRUE;
		map_vote_screen.winner_at = now;
	}
	if ((!heard || (status->winner != NONE && now - map_vote_screen.winner_at >= MAP_VOTE_WINNER_MILLISECONDS)) &&
		!map_vote_screen.closing)
	{
		map_vote_screen.closing = TRUE;
		ui_widget_port_post_button(0, BUTTON_B);
	}
	for (row = 0; item && row < NETWORK_MAP_VOTE_MAXIMUM_CHOICES; row++, item = item->next)
	{
		rectangle2d bounds;

		item->visible = row < status->count;
		if (!item->visible)
			continue;
		menu_map_vote_bounds(status->count, row, &bounds);
		item->horizontal_offset = bounds.x0;
		item->vertical_offset = bounds.y0;
		pc_menu_widget_set_size(item->definition_tag_index, bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
	}
	row = focused_row(list);
	if (heard && (row >= status->count || status->winner != NONE))
	{
		row = status->winner != NONE ? status->winner : 0;
		focus_row(list, row);
	}
	/* (LOBBY can keep the same map on display without restarting the fade) */
	map_vote_screen.choice_focused = row != NONE;
	if (row == NONE)
		row = status->chosen != NONE ? status->chosen : 0;
	if (row != map_vote_screen.preview)
	{
		map_vote_screen.preview = row;
		map_vote_screen.preview_since = now;
	}
}

static boolean map_vote_draw(struct widget_instance *widget, rectangle2d const *bounds)
{
	struct network_map_vote_status const *status = &map_vote_screen.status;

	if (widget->name && !strcmp(widget->name, "map_vote_right_item"))
	{
		if (map_vote_screen.preview >= 0 && map_vote_screen.preview < status->count)
			menu_map_vote_details(bounds, status, map_vote_screen.preview, map_vote_screen.choice_focused,
				controller_of(widget), system_milliseconds() - map_vote_screen.preview_since);
		return TRUE;
	}
	if (widget->parent && widget->parent->name && !strcmp(widget->parent->name, "map_vote_list"))
	{
		short row = sibling_index(widget);

		if (row < status->count)
			menu_map_vote_choice(bounds, status, row, widget == widget->parent->focused_child);
		return TRUE;
	}
	return FALSE;
}

/* ---- before joining a game in progress. Older hosts have only
the advertisement. Split screen players join here as in the lobby
(lobby_join), for the game starts at once on joining */

/* (without broadcast replies, the entry expires unless we keep probing
while the preview and ADD PLAYER are open) */
static void preview_direct_update(void)
{
	if (multiplayer.preview_address)
		network_game_client_direct_poll(global_network_game_client_get());
}

static void preview_direct_stop(void)
{
	preview_reset();
	if (multiplayer.preview_address)
	{
		network_game_client_direct_stop();
		multiplayer.preview_address = 0;
	}
}

/* the previewed game, found again among the client's (NULL: gone) */
static struct advertised_game *preview_game(void)
{
	void *client = global_network_game_client_get();
	struct advertised_game *games = client ? network_game_client_get_available_games(client) : NULL;
	short index;

	for (index = 0; games && index < MAXIMUM_ADVERTISED_GAMES; index++)
	{
		if (network_game_client_advertised_game_is_valid(&games[index]) &&
			!csmemcmp(games[index].key_id, multiplayer.preview_key_id, sizeof(multiplayer.preview_key_id)) &&
			!csmemcmp(games[index].xnaddr, multiplayer.preview_xnaddr, sizeof(multiplayer.preview_xnaddr)))
		{
			return &games[index];
		}
	}
	return NULL;
}

static boolean preview_has_room(struct advertised_game const *game, short players)
{
	return game && game->open && players <= MAXIMUM_LOCAL_PLAYERS &&
		game->player_count + MAX(1, players) <= game->maximum_player_count;
}

static void preview_profiles(wchar_t *text, short size)
{
	short controller;

	text[0] = 0;
	for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
	{
		struct player_profile profile;
		wchar_t name[NUMBEROF(profile.player_name) + 1];

		if (!player_ui_local_player_wants_to_play_multiplayer(controller))
			continue;
		player_ui_get_active_player_profile(controller, &profile);
		ustrncpy(name, profile.player_name, NUMBEROF(profile.player_name));
		name[NUMBEROF(profile.player_name)] = 0;
		if (text[0])
			text_append(text, size, L"   /   ");
		text_append(text, size, name);
	}
}

/* "port lobby preview update". An older server can advertise a game but
has no roster. The same applies while the first page is on its way. */
static void preview_update(struct widget_instance *surface)
{
	struct widget_instance *list = named(screen_of(surface), "preview_list", 0);
	struct lobby_pages *pages = &multiplayer.preview_pages;
	struct widget_instance *bar = named(list, "preview_button_bar", 0);
	struct widget_instance *join = named(bar, "preview_button_join", 0);
	struct widget_instance *add = named(bar, "preview_button_add", 0);
	struct advertised_game *game;
	struct network_preview const *preview;
	short players = lobby_local_player_count();

	if (!list)
		return;
	preview_direct_update();
	game = preview_game();
	preview = network_preview_update(game, pages->first[0], pages->first[1]);
	multiplayer.preview = preview;
	if (preview)
		lobby_page_counts(pages, preview->game.variant.game_engine_index && preview->game.variant.universal_variant.teams,
			preview->red, preview->game.player_count, controller_of(list));
	else
		lobby_page_counts(pages, FALSE, 0, 0, controller_of(list));
	if (join && add)
	{
		join->disabled = !preview_has_room(game, players);
		add->disabled = !preview_has_room(game, players + 1);
		if (bar->focused_child && bar->focused_child->disabled)
			focus_row(bar, join->disabled ? 2 : 1);
	}
	visible_set(named(list, "preview_status", 0), !game);
	lobby_page_buttons(list, pages);
	focus_off_hidden(list);
	lobby_join_help(list);
}

/* "port lobby preview add" (START): as the lobby's ("port lobby join"), a
controller not joining chooses its profile, to join with the others; a
joining player's START is the focused button's */
static boolean preview_add(struct widget_instance *widget, short controller, boolean *widget_deleted)
{
	struct advertised_game *game = preview_game();
	short count = lobby_local_player_count();

	if (lobby_controller_playing(controller))
	{
		ui_widget_port_dispatch_event(focused_leaf(widget), BUTTON_START, controller, widget_deleted);
		return FALSE;
	}
	if (!game || !game->open || count >= MAXIMUM_LOCAL_PLAYERS)
		return campaign_fail();
	if (game->player_count + count >= game->maximum_player_count)
	{
		display_error_text_deferred(L"The game is full.", NONE);
		return campaign_fail();
	}
	lobby_join.controller = controller;
	event_manager_post_button(0, BUTTON_Y);
	return FALSE;
}

/* "port lobby preview leave" (B): a joining player stays out, the last of
them backing out (TRUE); a controller not joining cancels ADD PLAYER, else
backs out for them all (the game is not joined yet: none is kept here) */
static boolean preview_leave(short controller)
{
	short index;

	if (!lobby_controller_playing(controller))
	{
		if (lobby_join.adding)
		{
			lobby_join_reset();
			return FALSE;
		}
		for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
			player_ui_local_player_left_multiplayer_game(index);
	}
	else
		player_ui_local_player_left_multiplayer_game(controller);
	if (lobby_local_player_count())
		return FALSE;
	preview_direct_stop();
	return TRUE;
}

/* "port lobby preview join": with the players joining from here (player 1,
as the preview opened, and those added), whom the lobby asks the host for
all at once ("net splitscreen prejoin players"): it starts the machine in
the game once it has them all */
static boolean preview_join(struct widget_instance *widget, short controller, boolean *widget_deleted)
{
	struct advertised_game *game = preview_game();

	if (!preview_has_room(game, lobby_local_player_count()))
		return campaign_fail();
	if (!lobby_local_player_count() && !multiplayer_player(controller))
		return FALSE;
	lobby_dedicated_set(game, lobby_joined_dedicated && p2p_joined_listed_host());
	if (!ui_widget_port_join(widget, game, LOBBY_NAME, multiplayer.preview_address, widget_deleted))
		return FALSE;
	preview_direct_stop();
	return TRUE;
}

/* ---- ADD PLAYER's screen: the Xbox's split screen profile select
(tools/port_settings.py's _join4: its widgets and bitmaps), a quarter for
each controller. A controller not playing presses A in its quarter to join,
chooses a profile on the Xbox's spinner, and presses A to select it ("1wide
plyr prof set for game": the controller's active profile); B goes back a
step. A selected or playing quarter's A (or Enter) brings the players who
selected theirs into the lobby; player 1's B goes back without them. The
keyboard's SPACE makes the keyboard player 1 alone, when it shares player
1 with a gamepad and a port is free (xinput_sdl.c's halo_keyboard_alone_set):
that gamepad then joins in a quarter of its own. Each quarter takes its own
controller's presses (pc_menu_screen_routes_by_controller) */

#define JOIN4_NAME "pc\\main_menu\\multiplayer_type_select\\lobby\\join4_screen"

/* (xinput_sdl.c) the keyboard's SPACE held; the keyboard plays player 1
alone; whether it shares port 0 with a gamepad; how many gamepads there
are */
extern unsigned char halo_keyboard_join_held(void);
extern void halo_keyboard_alone_set(unsigned char alone);
extern unsigned char halo_keyboard_shares_gamepad(void);
extern int halo_gamepad_count(void);

enum
{
	_join4_away,
	_join4_choosing,
	_join4_selected,
};

static struct
{
	unsigned char state[MAXIMUM_LOCAL_PLAYERS];
	/* the profile each choosing player's spinner started on (two joining
	at once start on different ones) */
	long starting[MAXIMUM_LOCAL_PLAYERS];
	/* the controller whose START opened the screen (it joins at once) */
	short opener;
	boolean keyboard_held;
	/* "All four controllers are in use." and the like, for a while */
	wchar_t notice[64];
	unsigned long notice_until;
} join4;

static void join4_notice(wchar_t const *text)
{
	ustrncpy(join4.notice, text, NUMBEROF(join4.notice) - 1);
	join4.notice[NUMBEROF(join4.notice) - 1] = 0;
	join4.notice_until = system_milliseconds() + 3000;
}

/* the quarters' events that set them at first (no button the PC's
controllers have): a player's shows their profile, the opener's its
spinner */
#define JOIN4_EVENT_PLAYING 4
#define JOIN4_EVENT_OPENER 5

/* "port join4 open" (the screen made, its quarters with it): nobody joining
yet, but the players in the game and the controller whose START opened it;
the host's countdown waits (as for the profile screen) */
static boolean join4_open(struct widget_instance *screen)
{
	struct widget_instance *quarters[8];
	struct widget_instance *child;
	long quarter = tag_loaded('DeLa', "pc\\main_menu\\multiplayer_type_select\\lobby\\join4_qtr_join");
	short controller, count = 0, index;

	for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
		join4.state[controller] = _join4_away;
	join4.opener = lobby_join.controller;
	join4.keyboard_held = TRUE;
	/* (player 1's quarter shows their profile: the one used last, when the
	main menu cleared the active one) */
	if (player_ui_get_active_player_profile_index(0) == NONE)
	{
		struct player_profile profile;
		long last = player_ui_get_player1_last_used_profile_index();

		if (last != NONE && player_profile_get(last, &profile))
			player_ui_set_active_player_profile(0, last, &profile);
	}
	join4.notice[0] = 0;
	lobby_join.controller = NONE;
	lobby_join.adding = TRUE;
	/* (a quarter's event replaces it: the list is taken first) */
	for (child = screen->child; child && count < (short)NUMBEROF(quarters); child = child->next)
	{
		if (child->definition_tag_index == quarter)
			quarters[count++] = child;
	}
	for (index = 0; index < count; index++)
	{
		boolean deleted = FALSE;

		controller = quarters[index]->local_player_index;
		if (controller < 0 || controller >= MAXIMUM_LOCAL_PLAYERS)
			continue;
		if (lobby_controller_playing(controller))
			ui_widget_port_dispatch_event(quarters[index], JOIN4_EVENT_PLAYING, controller, &deleted);
		else if (controller == join4.opener && input_has_gamepad(controller))
			ui_widget_port_dispatch_event(quarters[index], JOIN4_EVENT_OPENER, controller, &deleted);
	}
	join4.opener = NONE;
	return TRUE;
}

/* "port join4 join" (A, START): a controller not playing joins (FALSE:
its quarter stays), port 0 included, whichever controller opened the menu */
static boolean join4_join(short controller)
{
	return controller >= 0 && controller < MAXIMUM_LOCAL_PLAYERS && input_has_gamepad(controller) &&
		!lobby_controller_playing(controller);
}

/* whether another player of this machine plays, or has selected, the
profile; with choosing, or has a spinner started on it */
static boolean join4_profile_has(short controller, long profile, boolean choosing)
{
	short other;

	for (other = 0; other < MAXIMUM_LOCAL_PLAYERS; other++)
	{
		if (other == controller)
			continue;
		if ((lobby_controller_playing(other) || join4.state[other] == _join4_selected) &&
			player_ui_get_active_player_profile_index(other) == profile)
		{
			return TRUE;
		}
		if (choosing && join4.state[other] == _join4_choosing && join4.starting[other] == profile)
			return TRUE;
	}
	return FALSE;
}

static boolean join4_profile_taken(short controller, long profile)
{
	return join4_profile_has(controller, profile, FALSE);
}

static boolean join4_profile_free(short controller, long profile)
{
	return !join4_profile_has(controller, profile, TRUE);
}

/* "port join4 select" (A, START on the spinner): the profile is the
controller's ("1wide plyr prof set for game"), unless another player has it
(FALSE: the spinner stays) */
static boolean join4_select(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted)
{
	short controller = controller_of(widget);

	if (!game_function("1wide plyr prof set for game", widget, event, widget_deleted))
		return FALSE;
	if (join4_profile_taken(controller, player_ui_get_active_player_profile_index(controller)))
	{
		join4_notice(L"Another player has that profile.");
		ui_play_audio_feedback_sound(SOUND_ERROR);
		return FALSE;
	}
	return TRUE;
}

/* "port join4 choosing", "port join4 leave", "port join4 ready", "port
join4 unready": the controller's quarter */
static boolean join4_set(short controller, unsigned char state)
{
	if (controller >= 0 && controller < MAXIMUM_LOCAL_PLAYERS)
		join4.state[controller] = state;
	return TRUE;
}

/* The screen handles B before the quarters. Let a joining pad's quarter
handle it, even when that pad is port 0. */
static boolean join4_back(short controller)
{
	short other;

	if (controller < 0 || controller >= MAXIMUM_LOCAL_PLAYERS || join4.state[controller] != _join4_away)
		return FALSE;
	/* (Add Player assigns a lone pad to slot two beside the keyboard.
	Outside the spinner it can still cancel for player one.) */
	if (controller == 1 && !lobby_controller_playing(1) && halo_gamepad_count() == 1)
		controller = 0;
	if (controller == 0 && !lobby_controller_playing(0))
	{
		/* The keyboard can still close an empty screen. */
		for (other = 1; other < MAXIMUM_LOCAL_PLAYERS; other++)
			if (lobby_controller_playing(other))
				return FALSE;
	}
	else if (controller != 0 && (lobby_controller_playing(0) || !lobby_controller_playing(controller)))
		return FALSE;
	lobby_join_reset();
	return TRUE;
}

/* "port join4 done" (a selected or playing quarter's A): those who
selected their profile join, back to the lobby (whose "net splitscreen
prejoin players" adds them); FALSE while a player is still choosing, and
for the keyboard's SPACE (join4_keyboard's) */
static boolean join4_done(short pressed_by)
{
	short controller;

	if (pressed_by == 0 && halo_keyboard_join_held())
		return FALSE;
	for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
	{
		if (join4.state[controller] == _join4_choosing)
		{
			join4_notice(L"Waiting for every player to select a profile.");
			return FALSE;
		}
	}
	for (controller = 0; controller < MAXIMUM_LOCAL_PLAYERS; controller++)
	{
		long profile = player_ui_get_active_player_profile_index(controller);

		if (join4.state[controller] == _join4_selected && profile != NONE &&
			!lobby_controller_playing(controller) && !ui_widget_port_multiplayer_player(controller, profile))
		{
			platform_log("menus: player %d could not join", controller + 1);
		}
	}
	lobby_join_reset();
	return TRUE;
}

/* the keyboard's SPACE: player 1 alone, freeing the gamepad it shared */
static void join4_keyboard(void)
{
	boolean down = halo_keyboard_join_held() != 0;
	boolean pressed = down && !join4.keyboard_held;

	join4.keyboard_held = down;
	if (!pressed || !halo_keyboard_shares_gamepad())
		return;
	if (halo_gamepad_count() >= MAXIMUM_LOCAL_PLAYERS)
	{
		join4_notice(L"All four controllers are in use.");
		return;
	}
	halo_keyboard_alone_set(TRUE);
	join4_notice(L"The keyboard plays alone: controller 1 can join.");
}

/* fit the whole instruction in the quarter, even with a wide keycap */
static boolean join4_text(struct widget_instance *widget, rectangle2d const *bounds)
{
	short player = controller_of(widget);
	short port = menu_join_controller(player);
	rectangle2d line = *bounds;
	boolean choosing;

	if (!widget->name)
		return FALSE;
	if (port == NONE)
		port = player;
	if (!strcmp(widget->name, "press_start_to_join"))
	{
		rectangle2d definition, parent;
		short text_offset, ignored;

		pc_menu_widget_text_bounds(widget->definition_tag_index, &definition, &text_offset);
		pc_menu_widget_text_bounds(widget->parent->definition_tag_index, &parent, &ignored);
		line.x0 += parent.x0 - definition.x0 - text_offset - widget->horizontal_offset;
		line.x1 = line.x0 + parent.x1 - parent.x0;
		return menu_button_glyph_join_draw(widget->parameters.text_box.text, port, &line);
	}
	choosing = !strcmp(widget->name, "qtr_screen_profile_desc");
	if (!choosing && strcmp(widget->name, "qtr_screen_profile_selected_txt"))
		return FALSE;
	line.y1 = line.y0 + 20;
	menu_panel_label(&line, choosing ? L"Choose a Profile" : L"Profile Selected",
		FALSE, MENU_PANEL_CENTER, 1.0f, 0xFF2896FF);
	offset_rectangle2d(&line, 0, 39);
	menu_panel_prompt(&line, BUTTON_A, port, L"Press", choosing ? L"to select." : L"after", FALSE);
	if (!choosing)
	{
		offset_rectangle2d(&line, 0, 24);
		menu_panel_label(&line, L"selecting a profile.", FALSE, MENU_PANEL_CENTER, 1.0f, 0xFF2896FF);
	}
	return TRUE;
}

/* "port join4 update" leaves the left side for temporary notices */
static void join4_update(struct widget_instance *widget)
{
	struct widget_instance *screen = screen_of(widget);
	struct widget_instance *key = named(screen, "button_key", 0);

	preview_direct_update();
	join4_keyboard();
	if (key)
		key->visible = menu_join_controller(0) == NONE && !menu_xbox_prompts();
	text_set(named(screen, "join4_hint", 0), system_milliseconds() < join4.notice_until ? join4.notice : L"");
}

static long join4_tag(void)
{
	return tag_loaded('DeLa', JOIN4_NAME);
}

/* (ui_widget.c) whether the screen reads every controller's events, not
only its player's: the lobby, where another controller's START joins and
a player's B leaves (lobby_join_start, lobby_leave: each knows its
controller), however many players there are, and ADD PLAYER's quarters */
unsigned char pc_menu_screen_reads_every_controller(struct widget_instance const *widget)
{
	long tag;

	while (widget && widget->parent)
		widget = widget->parent;
	if (!widget || (tag = widget->definition_tag_index) == NONE)
		return FALSE;
	/* (looked up each time: the menus' tags are made again with each map) */
	return tag == tag_loaded('DeLa', LOBBY_NAME) ||
		tag == tag_loaded('DeLa', "pc\\main_menu\\multiplayer_type_select\\lobby\\preview_screen") ||
		tag == join4_tag();
}

/* (ui_widget.c) whether the widgets of the screen take a controller's
events by their own controller alone: ADD PLAYER's quarters, each a
controller's (the screen itself takes them all, to pass to its quarters) */
unsigned char pc_menu_screen_routes_by_controller(struct widget_instance const *widget)
{
	struct widget_instance const *screen = widget;

	while (screen && screen->parent)
		screen = screen->parent;
	return screen && screen->definition_tag_index != NONE && screen->definition_tag_index == join4_tag();
}

/* ---- the gametype editor: Edit Gametypes' list (the built-in gametypes
and those saved), the gametype being edited (player_ui's) or Server Setup's
(a copy of the game's gametype), its options' screens: each option a
spinner, found by its name (the PC version's screens put them in another
order than the Xbox's, whose functions of the same names walk them by
place) */

boolean ui_widget_port_gametype_edit_begin(long profile_index);
boolean ui_widget_port_gametype_save(struct widget_instance *widget, boolean *widget_deleted);
boolean ui_widget_port_game_variant_set(struct game_variant *variant, struct game_variant_options const *options);
boolean ui_widget_port_gametype_delete(long profile_index);

static struct
{
	boolean stale;
	long deleting;
	/* Server Setup's copy of the game's gametype, edited in place of
	player_ui's (setup) */
	boolean setup;
	struct game_variant setup_variant;
	struct game_variant_options setup_options;
	/* the vehicle screen's side shown */
	short vehicle_side;
	long page;
	short first, selected;
} gametype_edit = { FALSE, NONE, FALSE };

static struct game_variant *edit_variant(void)
{
	return gametype_edit.setup ? &gametype_edit.setup_variant : player_ui_get_edit_playlist_profile();
}

static struct game_variant_options *edit_options(void)
{
	return gametype_edit.setup ? &gametype_edit.setup_options : player_ui_get_edit_playlist_options();
}

enum
{
	_option_long,		/* a long of the variant */
	_option_byte,		/* a byte of the variant */
	_option_flag,		/* a bit of the variant's flags (argument), set by value 1 */
	_option_health,		/* the variant's health, tenths */
	_option_short,		/* a short of the options */
	_option_option_byte,	/* a byte of the options */
	_option_radar,		/* the options' radar players, and the variant's flag */
	_option_setting,	/* the host's own (config.toml): Server Setup's copy only */
	_option_byte_value	/* a byte of the variant, its number (not on or off) */
};

struct gametype_option
{
	char const *spinner;
	short kind;
	short offset;
	unsigned long argument;
	short count;
	long values[16];
	/* (_option_setting: the setting, and its values' text) */
	char const *setting;
	char const *setting_values[16];
};

#define VARIANT_FIELD(field) (short)offsetof(struct game_variant, field)
#define OPTIONS_FIELD(field) (short)offsetof(struct game_variant_options, field)
#define TIME_LIMITS { 0, 10, 15, 20, 25, 30, 45 }

static struct gametype_option const gametype_options[] =
{
	/* OPENCE OPTIONS (OpenCE's gametypes: game_modes.c) */
	{ "oce_mode_spinner", _option_option_byte, OPTIONS_FIELD(mode), 0, 5,
		{ _game_mode_none, _game_mode_swat, _game_mode_infection, _game_mode_gun_game, _game_mode_headhunter } },
	{ "oce_hardcore_spinner", _option_option_byte, OPTIONS_FIELD(hardcore), 0, 2, { FALSE, TRUE } },
	{ "inf_zombies_spinner", _option_option_byte, OPTIONS_FIELD(infection_initial_zombies), 0, 6, { 1, 2, 3, 4, 8, 16 } },
	{ "inf_speed_spinner", _option_option_byte, OPTIONS_FIELD(infection_zombie_speed), 0, 6,
		{ 100, 110, 125, 150, 175, 200 } },
	{ "inf_damage_spinner", _option_option_byte, OPTIONS_FIELD(infection_skull_damage), 0, 4, { 100, 150, 200, 250 } },
	{ "inf_respawn_spinner", _option_option_byte, OPTIONS_FIELD(infection_respawn_time), 0, 6, { 1, 3, 5, 10, 15, 30 } },
	{ "inf_countdown_spinner", _option_option_byte, OPTIONS_FIELD(infection_countdown), 0, 5, { 0, 5, 10, 15, 30 } },
	{ "inf_shields_spinner", _option_option_byte, OPTIONS_FIELD(infection_zombie_shields), 0, 2, { FALSE, TRUE } },
	{ "gg_order_spinner", _option_option_byte, OPTIONS_FIELD(gun_game_order), 0, 3,
		{ _gun_game_order_strongest_first, _gun_game_order_weakest_first, _gun_game_order_random } },
	{ "gg_melee_spinner", _option_option_byte, OPTIONS_FIELD(gun_game_melee_demotes), 0, 2, { FALSE, TRUE } },
	/* player options */
	{ "number_of_lives_spinner", _option_long, VARIANT_FIELD(universal_variant.lives), 0, 4, { 0, 1, 3, 5 } },
	{ "maximum_health_spinner", _option_health, 0, 0, 6, { 5, 10, 15, 20, 30, 40 } },
	{ "shields_spinner", _option_flag, 0, FLAG(_game_variant_no_shields_bit), 2, { 0, 1 } },
	{ "respawn_time_spinner", _option_long, VARIANT_FIELD(universal_variant.respawn_time), 0, 4, { 0, 150, 300, 450 } },
	{ "respawn_time_growth_spinner", _option_long, VARIANT_FIELD(universal_variant.respawn_time_growth), 0, 4,
		{ 0, 150, 300, 450 } },
	{ "odd_man_out_spinner", _option_byte, VARIANT_FIELD(universal_variant.odd_man_out), 0, 2, { 1, 0 } },
	{ "invisible_players_spinner", _option_flag, 0, FLAG(_game_variant_always_invisible_bit), 2, { 1, 0 } },
	{ "suicide_penalty_spinner", _option_long, VARIANT_FIELD(universal_variant.suicide_penalty), 0, 4,
		{ 0, 150, 300, 450 } },
	/* item options (weapon sets: the PC's list, then the Xbox's NO GRENADES) */
	{ "item_options_infinite_grenades_spinner", _option_flag, 0, FLAG(_game_variant_infinite_grenades_bit), 2,
		{ 1, 0 } },
	{ "item_options_weapon_set_spinner", _option_long, VARIANT_FIELD(universal_variant.weapon_set), 0, 14,
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 10 } },
	{ "item_options_starting_equipment_spinner", _option_flag, 0, FLAG(_game_variant_generic_starting_equipment_bit),
		2, { 0, 1 } },
	{ "map_weapons_spinner", _option_option_byte, OPTIONS_FIELD(no_map_weapons), 0, 2, { 0, 1 } },
	/* (the loadout: the weapon set's, or each player's two weapons) */
	{ "loadout_spinner", _option_option_byte, OPTIONS_FIELD(loadout), 0, 2, { _loadout_category, _loadout_custom } },
	{ "primary_weapon_spinner", _option_option_byte, OPTIONS_FIELD(primary_weapon), 0, NUMBER_OF_LOADOUT_WEAPONS,
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 } },
	{ "secondary_weapon_spinner", _option_option_byte, OPTIONS_FIELD(secondary_weapon), 0, NUMBER_OF_LOADOUT_WEAPONS,
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 } },
	/* (the grenades each player spawns with: the game's, or none to four;
	game_engine.c's game_engine_starting_grenade_count) */
	{ "frag_grenades_spinner", _option_option_byte, OPTIONS_FIELD(starting_fragmentation_grenades), 0,
		NUMBER_OF_STARTING_GRENADES_VALUES, { 0, 1, 2, 3, 4, 5 } },
	{ "plasma_grenades_spinner", _option_option_byte, OPTIONS_FIELD(starting_plasma_grenades), 0,
		NUMBER_OF_STARTING_GRENADES_VALUES, { 0, 1, 2, 3, 4, 5 } },
	/* indicator options */
	{ "indicator_options_radar display_spinner", _option_long, VARIANT_FIELD(universal_variant.goal_radar), 0, 4,
		{ 0, 1, 2, 3 } },
	{ "indicator_options_players_on_radar_spinner", _option_radar, OPTIONS_FIELD(radar_players), 0, 3,
		{ _radar_players_all, _radar_players_friends, _radar_players_none } },
	{ "indicator_options_friends_on_screen_spinner", _option_flag, 0, FLAG(_game_variant_allow_friendly_navpoints_bit),
		2, { 1, 0 } },
	/* capture the flag */
	{ "assault_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.ctf.assault), 0, 2, { 1, 0 } },
	{ "single_flag_spinner", _option_long, VARIANT_FIELD(game_engine_variant.ctf.single_flag_time), 0, 6,
		{ 0, 1800, 3600, 5400, 9000, 18000 } },
	{ "flag_must_reset_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.ctf.flag_must_reset), 0, 2,
		{ 1, 0 } },
	{ "flag_at_home_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.ctf.flag_at_home_to_score), 0, 2,
		{ 1, 0 } },
	{ "captures_to_win_spinner", _option_long, VARIANT_FIELD(universal_variant.score_to_win), 0, 5,
		{ 1, 3, 5, 10, 15 } },
	/* (port: kills score too, and a capture is worth its points: game_engine_ctf.c) */
	{ "kills_score_spinner", _option_long, VARIANT_FIELD(game_engine_variant.ctf.kills_score), 0, 2, { 1, 0 } },
	{ "kills_per_capture_spinner", _option_long, VARIANT_FIELD(game_engine_variant.ctf.points_per_capture), 0, 10,
		{ 5, 10, 15, 20, 25, 30, 40, 50, 75, 100 } },
	{ "time_limit_spinner", _option_short, OPTIONS_FIELD(time_limit), 0, 7, TIME_LIMITS },
	/* king of the hill */
	{ "koth_moving_hill_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.king.moving_hill), 0, 2, { 1, 0 } },
	/* (port: Multi-Hill's hills at once, game_engine_king.c) */
	{ "koth_multi_hill_spinner", _option_byte_value, VARIANT_FIELD(game_engine_variant.king.multi_hill), 0, 5,
		{ 0, 2, 3, 4, 5 } },
	{ "koth_score_to_win_spinner", _option_long, VARIANT_FIELD(universal_variant.score_to_win), 0, 5,
		{ 1, 2, 5, 10, 15 } },
	{ "skulls_to_win_spinner", _option_long, VARIANT_FIELD(universal_variant.score_to_win), 0, 14,
		{ 0, 1, 2, 5, 10, 15, 20, 25, 30, 40, 50, 75, 100, NONE } },
	{ "koth_team_play_spinner", _option_byte, VARIANT_FIELD(universal_variant.teams), 0, 2, { 1, 0 } },
	/* oddball */
	{ "trait_with_ball_spinner", _option_long, VARIANT_FIELD(game_engine_variant.oddball.trait_with_ball), 0, 4,
		{ 0, 1, 2, 3 } },
	{ "trait_without_ball_spinner", _option_long, VARIANT_FIELD(game_engine_variant.oddball.trait_without_ball), 0, 4,
		{ 0, 1, 2, 3 } },
	{ "speed_with_ball_spinner", _option_long, VARIANT_FIELD(game_engine_variant.oddball.speed_with_ball), 0, 3,
		{ 1, 0, 2 } },
	{ "ball_type_spinner", _option_long, VARIANT_FIELD(game_engine_variant.oddball.oddball_ball_type), 0, 3,
		{ 0, 1, 2 } },
	{ "random_start_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.oddball.random_start), 0, 2, { 1, 0 } },
	{ "ball_spawn_count_spinner", _option_long, VARIANT_FIELD(game_engine_variant.oddball.ball_spawn_count), 0, 16,
		{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 } },
	{ "score_to_win_spinner", _option_long, VARIANT_FIELD(universal_variant.score_to_win), 0, 5, { 1, 2, 5, 10, 15 } },
	/* (Slayer's, Oddball's and Race's) */
	{ "team_play_spinner", _option_byte, VARIANT_FIELD(universal_variant.teams), 0, 2, { 1, 0 } },
	/* race */
	{ "team_scoring_spinner", _option_long, VARIANT_FIELD(game_engine_variant.race.team_scoring), 0, 3, { 0, 1, 2 } },
	{ "race_type_spinner", _option_long, VARIANT_FIELD(game_engine_variant.race.race_type), 0, 3, { 0, 1, 2 } },
	{ "laps_to_win_spinner", _option_long, VARIANT_FIELD(universal_variant.score_to_win), 0, 6,
		{ 1, 3, 5, 10, 15, 25 } },
	/* slayer (the PC's rows' names and labels are crossed: kill_penalty's
	row is labelled KILL IN ORDER, kill_in_order's KILL PENALTY; each sets
	what its label says) */
	{ "death_bonus_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.slayer.no_death_bonus), 0, 2, { 0, 1 } },
	{ "kill_penalty_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.slayer.kill_in_order), 0, 2, { 1, 0 } },
	{ "kill_in_order_spinner", _option_byte, VARIANT_FIELD(game_engine_variant.slayer.no_kill_penalty), 0, 2,
		{ 0, 1 } },
	/* (up to 500, for big games: tools/port_settings.py's STRING_INSERTS) */
	{ "kills_to_win_spinner", _option_long, VARIANT_FIELD(universal_variant.score_to_win), 0, 11,
		{ 5, 10, 15, 25, 50, 75, 100, 150, 200, 250, 500 } },
	/* team options */
	{ "friendly_fire_spinner", _option_short, OPTIONS_FIELD(friendly_fire), 0, 4,
		{ _friendly_fire_off, _friendly_fire_on, _friendly_fire_shields_only, _friendly_fire_explosives_only } },
	{ "friendly_fire_penalty_spinner", _option_short, OPTIONS_FIELD(friendly_fire_penalty), 0, 4, { 0, 5, 10, 15 } },
	{ "autobalance_spinner", _option_option_byte, OPTIONS_FIELD(auto_team_balance), 0, 2, { 0, 1 } },
	/* (port: spawns as CTF's, game_engine.c; the first of
	tools/port_settings.py's TEAMPLAY_ROWS, the gametype's own) */
	{ "force_team_spawns_spinner", _option_option_byte, OPTIONS_FIELD(force_team_spawns), 0, 2, { 0, 1 } },
	/* (the host's voice chat, below them: port/linux/game/network_voice.c;
	tools/port_settings.py's TEAMPLAY_ROWS) */
	{ "voice_mode_spinner", _option_setting, 0, 0, 5, { 0 }, "network.voice_mode",
		{ "off", "team_proximity", "team_enemy_proximity", "team_global", "team_global_enemy_proximity" } },
	{ "voice_lobby_spinner", _option_setting, 0, 0, 2, { 0 }, "network.voice_lobby", { "true", "false" } },
	{ "voice_kbps_spinner", _option_setting, 0, 0, 7, { 0 }, "network.voice_kbps",
		{ "8", "12", "16", "24", "32", "48", "64" } },
	{ "voice_proximity_spinner", _option_setting, 0, 0, 6, { 0 }, "network.voice_proximity",
		{ "5", "10", "15", "20", "30", "50" } },
	/* (and the players' votes to kick: port/linux/game/network_votekick.c) */
	{ "votekick_spinner", _option_setting, 0, 0, 2, { 0 }, "network.votekick", { "true", "false" } },
	/* (and the text chat: port/linux/game/network_chat.c) */
	{ "text_chat_spinner", _option_setting, 0, 0, 3, { 0 }, "network.text_chat", { "on", "links", "off" } },
	{ "aim_assist_spinner", _option_setting, 0, 0, 2, { 0 }, "network.block_mouse_aim_assist", { "false", "true" } },
	/* (whether the players may have the kill feed: network_host_policy.c) */
	{ "kill_feed_spinner", _option_setting, 0, 0, 2, { 0 }, "network.kill_feed", { "true", "false" } },
	/* (the shield effects every machine draws: network_host_policy.c) */
	{ "shield_look_spinner", _option_setting, 0, 0, 2, { 0 }, "network.allow_shield_look", { "false", "true" } },
	{ "shield_effects_spinner", _option_setting, 0, 0, 7, { 0 }, "network.shield_effects",
		{ "stock", "glow", "light_show", "overshield", "glow_overshield", "light_show_overshield", "players" } },
	/* co-op's options (Server Setup's CO-OP OPTIONS: tools/port_settings.py's
	COOP_SETUP_SCREENS; coop_enemies.c) */
	{ "coop_friendly_fire_spinner", _option_setting, 0, 0, 4, { 0 }, "network.coop_friendly_fire",
		{ "off", "on", "shields_only", "explosives_only" } },
	{ "coop_team_wipe_spinner", _option_setting, 0, 0, 3, { 0 }, "network.coop_team_wipe",
		{ "auto", "revert", "respawn" } },
	{ "coop_extra_enemies_spinner", _option_setting, 0, 0, 3, { 0 }, "network.coop_enemies_mode",
		{ "per_player", "multiplier", "none" } },
	{ "coop_extra_pickups_spinner", _option_setting, 0, 0, 3, { 0 }, "network.coop_pickups",
		{ "per_player", "multiplier", "none" } },
	{ "coop_extra_vehicles_spinner", _option_setting, 0, 0, 3, { 0 }, "network.coop_vehicles",
		{ "per_player", "multiplier", "none" } },
	{ "coop_enemies_per_player_spinner", _option_setting, 0, 0, 5, { 0 }, "network.coop_enemies",
		{ "25", "50", "100", "150", "200" } },
	{ "coop_enemies_multiplier_spinner", _option_setting, 0, 0, 5, { 0 }, "network.coop_enemies_multiplier",
		{ "2", "4", "8", "16", "32" } },
	{ "coop_player_collisions_spinner", _option_setting, 0, 0, 2, { 0 }, "network.coop_player_collisions",
		{ "true", "false" } },
	{ "coop_ally_friendly_fire_spinner", _option_setting, 0, 0, 2, { 0 }, "network.coop_ally_friendly_fire",
		{ "true", "false" } },
	{ "coop_vehicle_riding_spinner", _option_setting, 0, 0, 2, { 0 }, "network.vehicle_riding", { "true", "false" } },
	/* map sharing's (Server Setup's MAP SHARING: tools/port_settings.py's
	MAP_SHARE_SETUP; map_share.c) */
	{ "map_share_spinner", _option_setting, 0, 0, 2, { 0 }, "network.map_share", { "true", "false" } },
	{ "map_share_upload_spinner", _option_setting, 0, 0, 11, { 0 }, "network.map_share_upload",
		{ "256", "512", "1024", "2048", "4096", "8192", "16384", "20480", "51200", "102400", "256000" } },
	/* the vehicle options' VEHICLE RIDING, the gametype's (vehicle_riding.c) */
	{ "vehicle_riding_spinner", _option_flag, 0, FLAG(_game_variant_vehicle_riding_bit), 2, { 1, 0 } },
	{ "enemy_vehicle_entry_spinner", _option_flag, 0, FLAG(_game_variant_enemy_vehicle_entry_bit), 2, { 1, 0 } },
	/* vehicle options (the side's set and counts: vehicles_update) */
	{ "vehicles_respawn_spinner", _option_short, OPTIONS_FIELD(vehicle_respawn_time), 0, 7,
		{ 0, 30, 60, 90, 120, 180, 300 } },
};

/* an option of the host's own setting: the value shown for it (the one
set, else the nearest) */
static short gametype_option_setting_index(struct gametype_option const *option)
{
	struct pc_menu_setting setting;
	char text[64];
	short index;

	csmemset(&setting, 0, sizeof(setting));
	setting.setting = option->setting;
	setting.value_count = option->count;
	for (index = 0; index < option->count; index++)
		setting.values[index] = option->setting_values[index];
	if (!setting_text(option->setting, text, sizeof(text), FALSE))
		return 0;
	return setting_value_index(&setting, text);
}

/* (an instance's name is its definition's cut to 31 characters:
"item_options_infinite_grenades_") */
#define WIDGET_NAME_LENGTH 31

static struct gametype_option const *gametype_option_named(char const *spinner)
{
	short index;

	for (index = 0; index < NUMBEROF(gametype_options); index++)
	{
		if (!strncmp(gametype_options[index].spinner, spinner, WIDGET_NAME_LENGTH))
			return &gametype_options[index];
	}
	return NULL;
}

static long gametype_option_value(struct gametype_option const *option, struct game_variant *variant,
	struct game_variant_options *options)
{
	byte *v = (byte *)variant;
	byte *o = (byte *)options;

	switch (option->kind)
	{
	case _option_long: return *(long *)(v + option->offset);
	case _option_byte: return v[option->offset] != 0;
	case _option_flag: return (variant->universal_variant.flags & option->argument) != 0;
	case _option_health: return (long)(variant->universal_variant.health * 10.0f + 0.5f);
	case _option_short: return *(short *)(o + option->offset);
	case _option_option_byte: return o[option->offset];
	case _option_byte_value: return v[option->offset];
	case _option_radar: return options->radar_players;
	}
	return 0;
}

static void gametype_option_value_set(struct gametype_option const *option, long value, struct game_variant *variant,
	struct game_variant_options *options)
{
	byte *v = (byte *)variant;
	byte *o = (byte *)options;

	switch (option->kind)
	{
	case _option_long: *(long *)(v + option->offset) = value; break;
	case _option_byte: v[option->offset] = (byte)value; break;
	case _option_flag:
		if (value)
			variant->universal_variant.flags |= option->argument;
		else
			variant->universal_variant.flags &= ~option->argument;
		break;
	case _option_health: variant->universal_variant.health = (real)value / 10.0f; break;
	case _option_short: *(short *)(o + option->offset) = (short)value; break;
	case _option_option_byte: o[option->offset] = (byte)value; break;
	case _option_byte_value: v[option->offset] = (byte)value; break;
	case _option_radar:
		/* (and the Xbox's flag: other players on the tracker or not) */
		options->radar_players = (byte)value;
		if (value == _radar_players_none)
			variant->universal_variant.flags &= ~FLAG(_game_variant_draw_object_in_motion_sensor_bit);
		else
			variant->universal_variant.flags |= FLAG(_game_variant_draw_object_in_motion_sensor_bit);
		break;
	}
}

/* the value's place in the option's list: its own, else the nearest */
static short gametype_option_index(struct gametype_option const *option, long value)
{
	short index, best = 0;
	long best_distance = 0x7FFFFFFF;

	for (index = 0; index < option->count; index++)
	{
		long distance = option->values[index] > value ? option->values[index] - value : value - option->values[index];

		if (distance < best_distance)
		{
			best_distance = distance;
			best = index;
		}
	}
	return best;
}

/* each of the screen's option rows' spinner, with the option */
static void gametype_options_each(struct widget_instance *list, boolean save)
{
	struct game_variant *variant = edit_variant();
	struct game_variant_options *options = edit_options();
	struct widget_instance *row;

	if (!variant || !options)
		return;
	for (row = list->child; row; row = row->next)
	{
		struct widget_instance *spinner;

		if (!strcmp(row->name, "op_shield_effects"))
			visible_set(row, gametype_edit.setup);
		for (spinner = row->child; spinner; spinner = spinner->next)
		{
			/* (a spinner: its label's name, cut to 31 characters, can be
			the same as its own) */
			struct gametype_option const *option = spinner->type == 2 ? gametype_option_named(spinner->name) : NULL;
			boolean skulls;

			if (!option)
				continue;
			/* King's score is in minutes, Headhunter's in skulls. Only the
			row shown may write the shared score to win. */
			skulls = !strcmp(option->spinner, "skulls_to_win_spinner");
			if (skulls || !strcmp(option->spinner, "koth_score_to_win_spinner"))
			{
				boolean show = skulls == (game_modes_variant_mode(variant, options) == _game_mode_headhunter);

				visible_set(row, show);
				if (!show)
					continue;
			}
			/* (the host's own settings: Server Setup's alone, their rows
			hidden in Edit Gametypes', which edits a gametype for any game;
			written on OK, as the gametype's are kept) */
			if (option->kind == _option_setting)
			{
				short index = (short)PIN(spinner->parameters.list.selected_index, 0, option->count - 1);

				visible_set(row, gametype_edit.setup);
				if (!gametype_edit.setup)
					continue;
				if (!save)
				{
					spinner->parameters.list.selected_index = gametype_option_setting_index(option);
				}
				else if (index != gametype_option_setting_index(option) &&
					!setting_write(option->setting, option->setting_values[index]))
				{
					platform_log("menus: could not set %s", option->setting);
				}
				continue;
			}
			if (save)
			{
				short index = (short)PIN(spinner->parameters.list.selected_index, 0, option->count - 1);

				if (!skulls || option->values[index] != NONE)
					gametype_option_value_set(option, option->values[index], variant, options);
			}
			else
			{
				long value = gametype_option_value(option, variant, options);
				short index;

				if (skulls)
				{
					/* the last choice keeps a custom skull count unchanged */
					for (index = 0; index < option->count - 1 && option->values[index] != value; index++)
						;
				}
				else
					index = gametype_option_index(option, value);
				spinner->parameters.list.selected_index = index;
			}
		}
	}
}

/* each of a screen's rows of the host's own settings (_option_setting:
co-op's options' screens, tools/port_settings.py's _setup_option_screen),
shown, or (save) set */
static void setting_options_each(struct widget_instance *list, boolean save)
{
	struct widget_instance *row;

	for (row = list->child; row; row = row->next)
	{
		struct widget_instance *spinner;

		for (spinner = row->child; spinner; spinner = spinner->next)
		{
			struct gametype_option const *option = spinner->type == 2 ? gametype_option_named(spinner->name) : NULL;
			short index;

			if (!option || option->kind != _option_setting)
				continue;
			index = (short)PIN(spinner->parameters.list.selected_index, 0, option->count - 1);
			if (!save)
			{
				spinner->parameters.list.selected_index = gametype_option_setting_index(option);
			}
			else if (index != gametype_option_setting_index(option) &&
				!setting_write(option->setting, option->setting_values[index]))
			{
				platform_log("menus: could not set %s", option->setting);
			}
		}
	}
}

/* the options' list of a button of its bar (OK's): the one above it whose
rows are its options */
static struct widget_instance *gametype_options_list(struct widget_instance *widget)
{
	struct widget_instance *list;

	for (list = widget; list; list = list->parent)
	{
		struct widget_instance *child;

		for (child = list->child; child; child = child->next)
		{
			if (!strncmp(child->name, "op_", 3))
				return list;
		}
	}
	return NULL;
}

/* ---- the vehicle options: a side's (red's, blue's) set and counts, on
the spinners while its side is shown */

static char const *const vehicle_spinners[NUMBER_OF_VARIANT_VEHICLES] =
{
	"warthog_spinner", "ghost_spinner", "scorpion_spinner", "rwarthog_spinner", "banshee_spinner", "cgturret_spinner"
};
/* (the presets' spinner: the vehicle sets 0 to 7, then PC and CUSTOM) */
#define VEHICLE_PRESET_PC 8
#define VEHICLE_PRESET_CUSTOM 9

static struct widget_instance *vehicle_spinner(struct widget_instance *list, char const *name)
{
	struct widget_instance *row;

	for (row = list->child; row; row = row->next)
	{
		struct widget_instance *spinner = named(row, name, 0);

		if (spinner)
			return spinner;
	}
	return NULL;
}

static void vehicles_show(struct widget_instance *list)
{
	struct game_variant_options *options = edit_options();
	struct widget_instance *spinner;
	short side = gametype_edit.vehicle_side, index;

	if (!options)
		return;
	if ((spinner = vehicle_spinner(list, "team_spinner")) != NULL)
		spinner->parameters.list.selected_index = side;
	if ((spinner = vehicle_spinner(list, "vehicle_presets_spinner")) != NULL)
		spinner->parameters.list.selected_index = options->vehicle_set[side] == VARIANT_VEHICLE_SET_CUSTOM ?
			VEHICLE_PRESET_CUSTOM : options->vehicle_set[side] == VARIANT_VEHICLE_SET_PC ?
			VEHICLE_PRESET_PC : (short)MIN(options->vehicle_set[side], VEHICLE_PRESET_PC - 1);
	for (index = 0; index < NUMBER_OF_VARIANT_VEHICLES; index++)
	{
		if ((spinner = vehicle_spinner(list, vehicle_spinners[index])) != NULL)
			spinner->parameters.list.selected_index =
				(short)MIN(options->vehicle_counts[side][index], MAXIMUM_VARIANT_VEHICLE_COUNT);
	}
}

/* the side shown's spinners kept (and the Xbox's vehicle set: red's, if it
is one of the Xbox's) */
static void vehicles_keep(struct widget_instance *list)
{
	struct game_variant *variant = edit_variant();
	struct game_variant_options *options = edit_options();
	struct widget_instance *spinner;
	short side = gametype_edit.vehicle_side, index;

	if (!options || !variant)
		return;
	if ((spinner = vehicle_spinner(list, "vehicle_presets_spinner")) != NULL)
		options->vehicle_set[side] = spinner->parameters.list.selected_index >= VEHICLE_PRESET_CUSTOM ?
			VARIANT_VEHICLE_SET_CUSTOM : spinner->parameters.list.selected_index == VEHICLE_PRESET_PC ?
			VARIANT_VEHICLE_SET_PC : (byte)spinner->parameters.list.selected_index;
	for (index = 0; index < NUMBER_OF_VARIANT_VEHICLES; index++)
	{
		if ((spinner = vehicle_spinner(list, vehicle_spinners[index])) != NULL)
			options->vehicle_counts[side][index] =
				(byte)PIN(spinner->parameters.list.selected_index, 0, MAXIMUM_VARIANT_VEHICLE_COUNT);
	}
	variant->universal_variant.vehicle_set = options->vehicle_set[0] <= 4 ? options->vehicle_set[0] : 0;
}

/* "mp prof vehicles update": the side changed (the one left kept, the other
shown); a count changed makes the side's set CUSTOM */
static void vehicles_update(struct widget_instance *list)
{
	struct game_variant_options *options = edit_options();
	struct widget_instance *team = vehicle_spinner(list, "team_spinner");
	struct widget_instance *preset = vehicle_spinner(list, "vehicle_presets_spinner");
	short index;

	if (!options)
		return;
	if (team && team->parameters.list.selected_index != gametype_edit.vehicle_side)
	{
		vehicles_keep(list);
		gametype_edit.vehicle_side = (short)PIN(team->parameters.list.selected_index, 0, 1);
		vehicles_show(list);
		return;
	}
	for (index = 0; preset && index < NUMBER_OF_VARIANT_VEHICLES; index++)
	{
		struct widget_instance *spinner = vehicle_spinner(list, vehicle_spinners[index]);

		if (spinner && spinner->parameters.list.selected_index !=
			options->vehicle_counts[gametype_edit.vehicle_side][index])
		{
			options->vehicle_counts[gametype_edit.vehicle_side][index] = (byte)spinner->parameters.list.selected_index;
			preset->parameters.list.selected_index = VEHICLE_PRESET_CUSTOM;
		}
	}
}

/* "mp profile init X" (the list's creation): its spinners from the gametype */
static boolean gametype_options_init(struct widget_instance *list)
{
	if (!edit_variant())
		return campaign_fail();
	gametype_options_each(list, FALSE);
	if (named(list, "op_team", 0))
		vehicles_show(list);
	return TRUE;
}

/* "mp profile set X" (OK): the gametype from its spinners */
static boolean gametype_options_save(struct widget_instance *widget)
{
	struct widget_instance *list = gametype_options_list(widget);

	if (!list || !edit_variant())
		return campaign_fail();
	if (named(list, "op_team", 0))
		vehicles_keep(list);
	gametype_options_each(list, TRUE);
	/* (OPENCE OPTIONS: Infection is played on teams, Gun Game free for all:
	game_modes_variant_mode) */
	if (named(list, "oce_mode_spinner", 0) && edit_variant()->game_engine_index == game_engine_slayer)
	{
		if (edit_options()->mode == _game_mode_infection)
			edit_variant()->universal_variant.teams = TRUE;
		else if (edit_options()->mode == _game_mode_gun_game)
			edit_variant()->universal_variant.teams = FALSE;
	}
	return TRUE;
}

/* ---- Server Setup's options: a copy of the game's gametype (the one chosen
before), edited by the editor's screens, the game's on START GAME */

static void gametype_setup_begin(void)
{
	if (gametype_edit.setup)
		return;
	if (!player_ui_game_variant_specified(&gametype_edit.setup_variant))
		return;
	gametype_edit.setup_options = *player_ui_get_game_variant_options();
	gametype_edit.setup = TRUE;
	gametype_edit.vehicle_side = 0;
}

static void gametype_setup_end(void)
{
	gametype_edit.setup = FALSE;
}

static boolean gametype_setup_apply(void)
{
	boolean applied = !gametype_edit.setup ||
		ui_widget_port_game_variant_set(&gametype_edit.setup_variant, &gametype_edit.setup_options);

	gametype_edit.setup = FALSE;
	return applied;
}

/* the game type row's: the gametype's name and type */
static void gametype_setup_type(wchar_t *text)
{
	wchar_t name[NUMBEROF(gametype_edit.setup_variant.human_readable_game_description) + 1];
	wchar_t const *kind;

	text[0] = 0;
	if (!gametype_edit.setup)
		return;
	ustrncpy(name, gametype_edit.setup_variant.human_readable_game_description, NUMBEROF(name) - 1);
	name[NUMBEROF(name) - 1] = 0;
	kind = game_modes_variant_kind_name(&gametype_edit.setup_variant, &gametype_edit.setup_options);
	usnprintf(text, ROW_TEXT_LENGTH - 1, L"%s (%s%s)", name,
		kind ? kind : engine_names[PIN(gametype_edit.setup_variant.game_engine_index, 0, 5)],
		gametype_edit.setup_variant.universal_variant.teams ? L", TEAMS" : L"");
	text[ROW_TEXT_LENGTH - 1] = 0;
}

/* "port setup edit" (a Server Setup option's row): its screen edits the copy */
static boolean gametype_setup_edit(void)
{
	gametype_setup_begin();
	return gametype_edit.setup || campaign_fail();
}

/* ---- Edit Gametypes' list */

/* after a deletion, keep the next available custom variant under the cursor */
static void gametype_edit_list_update(struct widget_instance *list)
{
	if (gametype_edit.stale)
	{
		short last, chosen = multiplayer.gametype_chosen;

		multiplayer.gametype_count = ui_widget_port_gametypes(multiplayer.gametypes, MAXIMUM_GAMETYPES, &last);
		memset(multiplayer.gametype_frames, 0xFF, sizeof(multiplayer.gametype_frames));
		gametype_bank_read(GAMETYPE_BANK_CUSTOM);
		if (multiplayer.bank_count)
		{
			multiplayer.gametype_chosen = MIN(chosen, multiplayer.bank_count - 1);
			multiplayer.gametype_first = map_kind_first(multiplayer.gametype_chosen,
				multiplayer.bank_count, menu_map_selection_rows());
			map_kind_focus(list, multiplayer.gametype_first, multiplayer.gametype_chosen);
		}
		gametype_edit.stale = FALSE;
	}
	gametype_list_update(list);
}

/* a tap can activate a row before the list update. The footer keeps the last selection */
static long gametype_edit_profile(struct widget_instance *list)
{
	short row = focused_row(list);
	short chosen = row > 0 ? multiplayer.gametype_first + row - 1 : multiplayer.gametype_chosen;

	if (chosen < 0 || chosen >= multiplayer.bank_count)
		return NONE;
	multiplayer.gametype_chosen = chosen;
	return multiplayer.gametypes[multiplayer.bank[chosen]];
}

/* "port playlist edit desc" (after the PC version's "playlist settings menu
update desc"): the gametype editor's OPENCE OPTIONS, its eighth row, has its
own words (the list's ninth) over GAME OPTIONS' picture, and the buttons
after it SAVE CHANGES' */
#define PLAYLIST_EDIT_OPENCE_ROW 7
#define PLAYLIST_EDIT_OPENCE_WORDS 8
#define PLAYLIST_EDIT_GAME_OPTIONS_PICTURE 1

static void playlist_edit_description(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	short index = list->focused_child ? ui_widget_port_list_index(list) : NONE;

	if (!description || !description->child || !description->child->next || index < PLAYLIST_EDIT_OPENCE_ROW)
		return;
	description->child->parameters.text_box.string_list_index =
		index == PLAYLIST_EDIT_OPENCE_ROW ? PLAYLIST_EDIT_OPENCE_WORDS : (short)(index - 1);
	description->child->next->animation.current_frame_index =
		index == PLAYLIST_EDIT_OPENCE_ROW ? PLAYLIST_EDIT_GAME_OPTIONS_PICTURE : (short)(index - 1);
}

/* "mp profile begin editing" (the list's custom activation: OK, a row's A) */
static boolean gametype_edit_begin(struct widget_instance *list)
{
	long profile = gametype_edit_profile(list);

	if (profile == NONE)
		return campaign_fail();
	gametype_edit.setup = FALSE;
	gametype_edit.vehicle_side = 0;
	return ui_widget_port_gametype_edit_begin(profile);
}

/* "request del playlist profile" (X, DELETE): not a built-in one */
static boolean gametype_delete_request(struct widget_instance *list)
{
	long profile_index = gametype_edit_profile(list);

	if (profile_index == NONE || ((unsigned long)profile_index & PLAYLIST_READ_ONLY_BIT))
		return campaign_fail();
	gametype_edit.deleting = profile_index;
	return TRUE;
}

/* "final del playlist profile" */
static boolean gametype_delete_final(void)
{
	boolean deleted = gametype_edit.deleting != NONE && ui_widget_port_gametype_delete(gametype_edit.deleting);

	gametype_edit.deleting = NONE;
	gametype_edit.stale = TRUE;
	return deleted;
}

/* ---- the gametype's screen and the gametype type's */

/* "get edit game settings name": the gametype's name */
static void gametype_edit_name(struct widget_instance *text_box)
{
	struct game_variant *variant = edit_variant();
	wchar_t name[NUMBEROF(variant->human_readable_game_description) + 1];

	if (!variant)
		return;
	ustrncpy(name, variant->human_readable_game_description, NUMBEROF(name) - 1);
	name[NUMBEROF(name) - 1] = 0;
	text_set(text_box, name);
}

/* "game settings lists text update": the help of the option with the
focus, for its value (the description's strings are each option's values'
helps in turn), as the Xbox's, which stops the game on the buttons' row */
static void gametype_option_help(struct widget_instance *list)
{
	struct widget_instance *description = list->parameters.list.extended_description;
	struct widget_instance *row;
	short index = 0;

	/* (Item Options: the weapon set's row for a category loadout, the two
	weapons' for a custom one, and the rows shown one under another, so
	that the grenades' rows below them fit above the help) */
	if (named(list, "loadout_spinner", 0))
	{
		boolean custom = named(list, "loadout_spinner", 0)->parameters.list.selected_index == _loadout_custom;
		short place = 73;

		visible_set(named(list, "op_weapon_set", 0), !custom);
		visible_set(named(list, "op_primary_weapon", 0), custom);
		visible_set(named(list, "op_secondary_weapon", 0), custom);
		for (row = list->child; row; row = row->next)
		{
			if (row->visible && !strncmp(row->name, "op_", 3))
			{
				row->vertical_offset = place;
				place += 30;
			}
		}
	}
	/* (OPENCE OPTIONS: the mode's own rows, Infection's or Gun Game's, below
	MODE and HARDCORE) */
	if (named(list, "oce_mode_spinner", 0))
	{
		short mode = named(list, "oce_mode_spinner", 0)->parameters.list.selected_index;
		short place = 73 + 2 * 30;

		for (row = list->child; row; row = row->next)
		{
			boolean infection = !strncmp(row->name, "op_inf_", 7);

			if (!infection && strncmp(row->name, "op_gg_", 6))
				continue;
			row->visible = infection ? mode == _game_mode_infection : mode == _game_mode_gun_game;
			if (row->visible)
			{
				row->vertical_offset = place;
				place += 30;
			}
		}
	}
	/* CO-OP OPTIONS: enemies, pickups and vehicles share the amount rows.
	Mixed modes may need both rows at once. */
	if (named(list, "coop_extra_enemies_spinner", 0))
	{
		short mode = named(list, "coop_extra_enemies_spinner", 0)->parameters.list.selected_index;

		struct widget_instance *pickups = named(list, "coop_extra_pickups_spinner", 0);
		struct widget_instance *vehicles = named(list, "coop_extra_vehicles_spinner", 0);
		boolean per_player = mode == _cooperative_enemies_per_player ||
			(pickups && pickups->parameters.list.selected_index == _cooperative_enemies_per_player) ||
			(vehicles && vehicles->parameters.list.selected_index == _cooperative_enemies_per_player);
		boolean multiplier = mode == _cooperative_enemies_multiplier ||
			(pickups && pickups->parameters.list.selected_index == _cooperative_enemies_multiplier) ||
			(vehicles && vehicles->parameters.list.selected_index == _cooperative_enemies_multiplier);

		visible_set(named(list, "op_coop_enemies_per_player", 0), per_player);
		visible_set(named(list, "op_coop_enemies_multiplier", 0), multiplier);

		/* Hidden amounts must not reserve a blank row. Offsets are relative
		to the parent: moving only the row carries its labels and spinners
		with it when widget_instance_render_recursive draws and notes targets. */
		{
			short y = 73;
			short visible = 0;
			short spacing = 30;

			for (row = list->child; row; row = row->next)
				if (row->visible && !strncmp(row->name, "op_coop_", 8))
					visible++;
			if (visible > 1)
				spacing = MIN(30, (356 - 1 - 73 - 28) / (visible - 1));

			for (row = list->child; row; row = row->next)
				if (row->visible && !strncmp(row->name, "op_coop_", 8))
				{
					row->vertical_offset = y;
					y += spacing;
				}
		}
	}
	/* (the server browser's filters, hidden: their helps are fewer than
	their values, filters_help) */
	if (!description || !list->focused_child || !strncmp(list->name, "filters", 7))
		return;
	for (row = list->child; row; row = row->next)
	{
		struct widget_instance *spinner;

		for (spinner = row->child; spinner && spinner->type != 2 /* spinner */; spinner = spinner->next)
			;
		if (row == list->focused_child)
		{
			if (spinner)
				description->parameters.text_box.string_list_index = (short)(index + spinner->parameters.list.selected_index);
			else if (!strcmp(row->name, "op_shield_effects"))
				description->parameters.text_box.string_list_index = index;
			return;
		}
		if (spinner)
			index += spinner->parameters.list.number_of_items;
	}
}

static char const *const engine_items[] =
{
	/* (the type list's rows, in order: game_engine_ctf and so on) */
	"gametype_select_ctf_item", "gametype_select_koth_item", "gametype_select_slayer_item",
	"gametype_select_oddball_item", "gametype_select_race_item"
};
static long const engine_of_item[] = { 1, 4, 2, 3, 5 };

/* the same option lists in Server Setup have their own settings bar */
static boolean gametype_editor_page(struct widget_instance *list)
{
	static char const *const pages[] =
	{
		"edit_playlist_select_list", "gametype_select_list", "opence_menu",
		"player_options_menu", "item_options_menu", "vehicle_options_menu",
		"indicator_options_menu", "teamplay_options_menu", "ctf_options_menu",
		"koth_options_menu", "slayer_options_menu", "oddball_options_menu", "race_options_menu"
	};
	short i;

	if (gametype_edit.setup || !list->name)
		return FALSE;
	for (i = 0; i < NUMBEROF(pages); i++)
		if (!strcmp(list->name, pages[i]))
			return pc_menu_tag(list->definition_tag_index);
	return FALSE;
}

/* "mp edit profile set rule text": the gametype's type (its string in
ui\multiplayer_game_text, as the Xbox's: capture the flag 3, slayer 4,
oddball 5, king of the hill 6, race 7, unknown 8) */
static void gametype_engine_name(struct widget_instance *text_box)
{
	static short const strings[] = { 8, 3, 4, 5, 6, 7 };
	struct game_variant *variant = edit_variant();

	if (variant)
		text_box->parameters.text_box.string_list_index = strings[PIN(variant->game_engine_index, 0, 5)];
}

/* the original spinners hold even the hidden values needed when changing mode */
struct widget_instance *pc_menu_gametype_editor_draw(struct widget_instance *list, point2d offset)
{
	struct widget_instance *rows[MAXIMUM_ROWS], *row, *help;
	struct map_selection_view view;
	struct game_variant *variant;
	boolean hub, rules;
	short count = 0, i, length, capacity;

	if (!gametype_editor_page(list) || !(variant = edit_variant()))
		return NULL;
	if (gametype_edit.page != list->definition_tag_index)
	{
		gametype_edit.page = list->definition_tag_index;
		gametype_edit.selected = gametype_edit.first = 0;
	}
	for (row = list->child; row && row->next; row = row->next)
	{
		if (!row->visible)
			continue;
		if (count >= NUMBEROF(rows))
			return NULL;
		if (row == list->focused_child)
			gametype_edit.selected = count;
		rows[count++] = row;
	}
	if (!count || !row)
		return NULL;
	hub = !strcmp(list->name, "edit_playlist_select_list");
	rules = !strcmp(list->name, "gametype_select_list");
	gametype_edit.selected = MIN(gametype_edit.selected, count - 1);
	capacity = menu_xbox_selection() ? NUMBEROF(view.names) : menu_map_selection_rows();
	gametype_edit.first = selection_first_visible(gametype_edit.first, gametype_edit.selected, count, capacity);
	memset(&view, 0, sizeof(view));
	view.gametype = view.editor = TRUE;
	view.count = MIN(count - gametype_edit.first, capacity);
	view.selected = gametype_edit.selected - gametype_edit.first;
	for (i = 0; i < view.count; i++)
	{
		struct widget_instance *item = rows[gametype_edit.first + i];
		struct widget_instance *spinner = item->child;

		while (spinner && spinner->type != 2 /* spinner */)
			spinner = spinner->next;
		view.controls[i] = spinner ? spinner : item;
		view.names[i] = ui_widget_port_editor_text(spinner ? item->child : item, NONE);
		if (spinner)
			view.values[i] = ui_widget_port_editor_text(spinner, NONE);
		view.pictures[i] = rules ? sibling_index(item) : gametype_picture_frame(variant->game_engine_index);
	}
	text_append(view.title, NUMBEROF(view.title), view.names[view.selected]);
	length = (short)ustrlen(view.title);
	if (length && view.title[length - 1] == L':')
		view.title[length - 1] = 0;
	help = list->parameters.list.extended_description;
	if (hub || rules)
	{
		short index = gametype_edit.selected;
		wchar_t name[NUMBEROF(variant->human_readable_game_description) + 1];
		struct widget_instance *label = named(list->parent, hub ? "gametype_label" : "rules_label", 0);

		visible_set(label, FALSE);
		if (hub && index == PLAYLIST_EDIT_OPENCE_ROW)
			index = PLAYLIST_EDIT_OPENCE_WORDS;
		text_append(view.description, NUMBEROF(view.description), ui_widget_port_editor_text(help ? help->child : NULL, index));
		text_append(view.description, NUMBEROF(view.description), L" ");
		if (hub)
		{
			ustrncpy(name, variant->human_readable_game_description, NUMBEROF(name) - 1);
			name[NUMBEROF(name) - 1] = 0;
			text_append(view.description, NUMBEROF(view.description), name);
		}
		else if (label)
		{
			gametype_engine_name(label);
			text_append(view.description, NUMBEROF(view.description), ui_widget_port_editor_text(label, NONE));
		}
	}
	else
	{
		text_append(view.description, NUMBEROF(view.description), ui_widget_port_editor_text(help, NONE));
	}
	menu_map_selection_draw(&view, offset);
	return row;
}

/* "mp profile init game engine": the gametype's type focused */
static boolean gametype_engine_init(struct widget_instance *list)
{
	struct game_variant *variant = edit_variant();
	short index;

	if (!variant)
		return campaign_fail();
	for (index = 0; index < NUMBEROF(engine_items); index++)
	{
		if (engine_of_item[index] == variant->game_engine_index)
			focus_row(list, index);
	}
	return TRUE;
}

/* "mp profile set game engine" (a type's A): another type clears the type's
own rules (as the Xbox's) */
static boolean gametype_engine_set(struct widget_instance *item)
{
	struct game_variant *variant = edit_variant();
	short index;

	if (!variant)
		return campaign_fail();
	for (index = 0; index < NUMBEROF(engine_items); index++)
	{
		if (!strcmp(item->name, engine_items[index]))
		{
			if (variant->game_engine_index != engine_of_item[index])
				csmemset(&variant->game_engine_variant, 0, sizeof(variant->game_engine_variant));
			variant->game_engine_index = engine_of_item[index];
			return TRUE;
		}
	}
	return campaign_fail();
}

/* port: a map's own lists mark no row with the menus' arrows */
static void hide_row_arrows(struct widget_instance *list)
{
	struct widget_instance *child;

	for (child = list->child; child; child = child->next)
		visible_set(named(child, "list_item_arrows", 0), FALSE);
}

#include "custom_edition_menu_gamepad.inl"

/* ---------- public code */

boolean pc_menu_event_function_invoke(
	struct widget_instance *widget,
	struct event_record *event,
	long function_index,
	boolean *widget_deleted)
{
	short controller = event_controller(widget, event);
	boolean forge_result;

	if (forge_menu_event(widget, event, function_index, widget_deleted, &forge_result))
		return forge_result;
	switch (function_index)
	{
	case _pc_menu_function_quit_game:
		platform_request_quit();
		return TRUE;
	case _pc_menu_function_setting_load:
		return setting_load(widget);
	case _pc_menu_function_setting_save:
		return setting_save(widget);
	}
	{
		char const *name = pc_menu_function_name(function_index);

		if (!name)
			return FALSE;
		if (!strncmp(name, "port controller ", 16))
			return pad_editor_event(widget, name);
		if (!strcmp(name, "main menu quit game"))
		{
			platform_request_quit();
		}
		else if (!strcmp(name, "profile set edit begin"))
		{
			/* (Xbox settings start by choosing whose profile to edit) */
			if (menu_xbox_selection() && !strcmp(widget->name, "main_menu_item_settings"))
				return ui_widget_port_open(widget, "pc\\main_menu\\settings_select\\player_setup\\profile_to_edit_screen",
					widget_deleted);
			return profile_edit_begin(widget, event, widget_deleted);
		}
		else if (!strcmp(name, "new campaign decision"))
		{
			return new_profile_decision(widget, event, widget_deleted);
		}
		/* (the press posted is the controller's that chose the button: a
		split screen player's LEAVE is theirs) */
		else if (!strcmp(name, "mouse emit accept event"))
		{
			event_manager_post_button(controller, BUTTON_A);
		}
		else if (!strcmp(name, "mouse emit back event"))
		{
			event_manager_post_button(controller, BUTTON_B);
		}
		else if (!strcmp(name, "mouse emit x event"))
		{
			event_manager_post_button(controller, BUTTON_X);
		}
		else if (!strcmp(name, "emit custom activation event"))
		{
			struct widget_instance *top = widget;
			boolean deleted;

			while (top->parent)
				top = top->parent;
			ui_widget_port_dispatch_event(top, EVENT_CUSTOM_ACTIVATION, event_controller(widget, event), &deleted);
			if (deleted)
				*widget_deleted = TRUE;
		}
		else if (!strcmp(name, "mp type set mode"))
		{
			multiplayer_mode_set(widget);
			/* (Create's: the map list only for a game made, "join controller
			to mp game" before; it fails with the game's port in use, by
			another copy of the game) */
			if ((multiplayer.mode == _multiplayer_mode_host_internet ||
				multiplayer.mode == _multiplayer_mode_host_lan) && !global_network_game_server_get())
			{
				platform_log("menus: the game could not be made (is its port in use?)");
				return campaign_fail();
			}
		}
		else if (!strcmp(name, "gamespy screen init"))
		{
			return browser_initialize(widget, event, widget_deleted);
		}
		else if (!strcmp(name, "gamespy select item") || !strcmp(name, "gamespy select button"))
		{
			return browser_select(widget, event, controller, widget_deleted);
		}
		else if (!strcmp(name, "gamespy back handler") && text_field_editing(NULL))
		{
			text_field_end(FALSE);
		}
		/* (the server browser's panels: B, or their own buttons, close them
		over the list) */
		else if ((!strcmp(name, "gamespy back handler") || !strcmp(name, "gamespy dismiss error") ||
			!strcmp(name, "gamespy dismiss filters")) && browser_panel_close(widget))
		{
			ui_play_audio_feedback_sound(SOUND_BACK);
		}
		else if (!strcmp(name, "port browser favourite"))
		{
			browser_favourite(widget);
			return TRUE;
		}
		else if (!strcmp(name, "port browser page"))
			return browser_page(widget, event);
		else if (!strcmp(name, "gamespy select header"))
		{
			return lobby_browser_sort_choose(widget);
		}
		else if (!strcmp(name, "gamespy update filter settings"))
		{
			filters_show(screen_of(widget), FALSE, TRUE);
			ui_play_audio_feedback_sound(SOUND_FORWARD);
		}
		else if (!strcmp(name, "port setup edit"))
		{
			return gametype_setup_edit();
		}
		/* (co-op's options' screens: their settings shown, and OK's) */
		else if (!strcmp(name, "port setup options init"))
		{
			setting_options_each(widget, FALSE);
		}
		else if (!strcmp(name, "port setup options save"))
		{
			struct widget_instance *list = gametype_options_list(widget);

			if (list)
				setting_options_each(list, TRUE);
		}
		else if (!strcmp(name, "mp profile save changes"))
		{
			return ui_widget_port_gametype_save(widget, widget_deleted);
		}
		else if (!strcmp(name, "mp profile begin editing"))
		{
			return gametype_edit_begin(widget);
		}
		else if (!strcmp(name, "request del playlist profile"))
		{
			return gametype_delete_request(widget);
		}
		else if (!strcmp(name, "final del playlist profile"))
		{
			return gametype_delete_final();
		}
		else if (!strcmp(name, "mp profile init game engine"))
		{
			return gametype_engine_init(widget);
		}
		else if (!strcmp(name, "mp profile set game engine"))
		{
			return gametype_engine_set(widget);
		}
		else if (!strncmp(name, "mp profile init ", 16) || !strcmp(name, "mp prof init teamplay options") ||
			!strcmp(name, "mp prof init vehicle options"))
		{
			return gametype_options_init(widget);
		}
		else if ((!strncmp(name, "mp profile set ", 15) && strcmp(name, "mp profile set for game")) ||
			!strcmp(name, "mp prof save teamplay options") || !strcmp(name, "mp prof save vehicle options"))
		{
			return gametype_options_save(widget);
		}
		else if (!strcmp(name, "port lobby preview join"))
		{
			return preview_join(widget, controller, widget_deleted);
		}
		else if (!strcmp(name, "gamespy screen dispose"))
		{
			lobby_browser_end();
		}
		else if (!strcmp(name, "port pause end game"))
		{
			return pause_end_game();
		}
		else if (!strcmp(name, "port coop friendly fire"))
		{
			return coop_friendly_fire_change();
		}
		else if (!strcmp(name, "port team red"))
		{
			return pc_menu_team_set(widget, event, 0);
		}
		else if (!strcmp(name, "port team blue"))
		{
			return pc_menu_team_set(widget, event, 1);
		}
		else if (!strcmp(name, "player profile save changes"))
		{
			return profile_save_changes(widget, widget_deleted);
		}
		else if (!strcmp(name, "port profile settings save"))
		{
			return profile_settings_save(widget);
		}
		else if (!strcmp(name, "direct ip connect go"))
		{
#ifndef HALO_WEB
			if (multiplayer.mode == _multiplayer_mode_lan)
			{
				lan_direct.controller = controller;
				return ui_widget_port_open(widget, LAN_DIRECT_NAME, widget_deleted);
			}
#endif
			return direct_link_from_clipboard();
		}
		else if (!strcmp(name, "port lan direct init"))
		{
			lan_direct.text[0] = 0;
			lan_direct.status = L"Enter the host's IPv4 address.";
			lan_direct_edit(widget);
		}
		else if (!strcmp(name, "port lan direct submit"))
		{
			return lan_direct_submit(screen_of(widget));
		}
		else if (!strcmp(name, "port lan direct dispose"))
		{
			lan_direct_dispose(widget);
		}
		else if (!strcmp(name, "join controller to mp game"))
		{
			return multiplayer_host(widget, event, controller, widget_deleted);
		}
		else if (!strcmp(name, "mp level list initialize"))
		{
			return map_list_initialize(widget);
		}
		else if (!strcmp(name, "mp level select"))
		{
			return map_list_choose(widget, widget_deleted);
		}
		else if (!strcmp(name, "port map list back"))
		{
			return map_list_back(widget, widget_deleted);
		}
		else if (!strcmp(name, "port mcc host folder back"))
		{
			return mcc_host_back(widget, widget_deleted);
		}
		else if (!strcmp(name, "mp profiles list initialize"))
		{
			if (!strcmp(widget->name, "playlist_select_list"))
			{
				gametype_edit.setup = FALSE;
				gametype_edit.stale = FALSE;
			}
			return gametype_list_initialize(widget);
		}
		else if (!strcmp(name, "mp profile set for game"))
		{
			return gametype_choose(widget);
		}
		else if (!strcmp(name, "server settings init"))
		{
			return server_settings_initialize(widget);
		}
		else if (!strcmp(name, "ss edit server name"))
		{
			return server_name_edit(widget);
		}
		else if (!strcmp(name, "ss edit server password"))
		{
			return server_password_edit(widget);
		}
		else if (!strcmp(name, "port password init"))
		{
			return password_screen_initialize(widget);
		}
		else if (!strcmp(name, "port password edit"))
		{
			return password_screen_edit(widget, widget_deleted);
		}
		else if (!strcmp(name, "port password join"))
		{
			return password_screen_join(widget, widget_deleted);
		}
		else if (!strcmp(name, "port password back"))
		{
			return password_screen_back(widget, widget_deleted);
		}
		else if (!strcmp(name, "ss copy invite"))
		{
			return invite_copy();
		}
		else if (!strcmp(name, "ss start game"))
		{
			if (!server_start())
				return FALSE;
			/* (Game Setup opened from a lobby returns to it, without
			pushing another lobby on the same stack) */
			if (ui_widget_port_previous_screen(widget, tag_loaded('DeLa', LOBBY_NAME)))
			{
				ui_widget_port_go_back(widget);
				*widget_deleted = TRUE;
			}
			return TRUE;
		}
		else if (!strcmp(name, "single prev cl item activated"))
		{
			item_activated(widget, event_controller(widget, event), widget_deleted);
		}
		else if (!strcmp(name, "port settings save"))
		{
			settings_each(screen_of(widget), setting_changed_save);
			platform_display_apply();
		}
		else if (!strcmp(name, "port settings defaults"))
		{
			settings_each(screen_of(widget), setting_default_show);
		}
        else if (!strcmp(name,"port mcc share closed"))
            mcc_share_game_prompt_closed();
        else if (!strcmp(name,"port steam init") || !strcmp(name,"port steam close"))
            return steam_screen_reset(!strcmp(name,"port steam init"));
        else if (!strcmp(name,"port steam choose"))
            return steam_choose(widget);
        else if (!strcmp(name,"port steam back"))
            return steam_back(widget, widget_deleted);
        else if (!strcmp(name,"port mcc downloads open")) mcc_share_menu_open();
        else if (!strcmp(name,"port mcc downloads previous")) mcc_share_menu_step(-1);
        else if (!strcmp(name,"port mcc downloads next")) mcc_share_menu_step(1);
        else if (!strcmp(name,"port mcc downloads remove")) mcc_share_menu_remove();
        else if (!strcmp(name,"port mcc share download") || !strcmp(name,"port mcc share workshop") ||
            !strcmp(name,"port mcc share cancel") || !strcmp(name,"port mcc share browser")) {
            int action=!strcmp(name,"port mcc share download") ? 0 : !strcmp(name,"port mcc share workshop") ? 1 : !strcmp(name,"port mcc share browser") ? 3 : 2;
            *widget_deleted=TRUE;
            mcc_share_game_prompt_action(action);
            return TRUE;
        }
		else if (!strcmp(name, "port settings keep"))
		{
			settings_each(screen_of(widget), setting_keep);
		}
		else if (!strcmp(name, "port community download"))
			map_share_community_action(COMMUNITY_JOIN_DOWNLOAD);
		else if (!strcmp(name, "port community host"))
			map_share_community_action(COMMUNITY_JOIN_HOST);
		else if (!strcmp(name, "port community cancel"))
			map_share_community_action(COMMUNITY_JOIN_CANCEL);
		else if (!strcmp(name, "port community closed"))
			map_share_community_closed();
		else if (!strcmp(name, "port mods init") || !strcmp(name, "port mods close"))
		{
			return mods_screen_reset();
		}
		else if (!strcmp(name, "port mods toggle"))
		{
			return mods_toggle(widget);
		}
		else if (!strcmp(name, "port mods move up") || !strcmp(name, "port mods move down"))
		{
			return mods_move(widget, (short)(!strcmp(name, "port mods move up") ? -1 : 1));
		}
		else if (!strcmp(name, "port mods save"))
		{
			return mods_save();
		}
		else if (!strcmp(name, "controls screen init") || !strcmp(name, "controls screen defaults"))
		{
			return controls_load(!strcmp(name, "controls screen defaults"));
		}
		else if (!strcmp(name, "controls screen change set"))
		{
			return controls_save();
		}
		else if (!strcmp(name, "controls begin binding"))
		{
			return control_capture_begin(widget);
		}
		else if (!strcmp(name, "controls back handler"))
		{
			return controls_back(widget, widget_deleted);
		}
		else if (!strcmp(name, "player profile list initialize"))
		{
			return profile_list_initialize(widget);
		}
		else if (!strcmp(name, "profile manager select"))
		{
			if (!profile_choose(controller))
				return FALSE;
			if (!strcmp(widget->name, "profile_to_edit_list"))
				player_ui_begin_editing_profile(player_ui_get_active_player_profile_index(0));
			return TRUE;
		}
		else if (!strcmp(name, "port lobby open"))
		{
			struct widget_instance *bar = named(widget, "preview_button_bar", 0);

			/* (Join stays the default even though Add Player comes first) */
			if (bar)
				focus_row(bar, 1);
			csmemset(&multiplayer.lobby_pages, 0, sizeof(multiplayer.lobby_pages));
			return lobby_join_reset();
		}
		else if (!strcmp(name, "port lobby column"))
			return lobby_column(widget);
		else if (!strcmp(name, "port lobby page"))
			return lobby_page(widget);
		else if (!strcmp(name, "port lobby setup"))
		{
			struct network_game *game = lobby_game();

			if (!game || !global_network_game_server_get() || controller > 0)
				return FALSE;
			ustrncpy(multiplayer.game_name, game->name, NUMBEROF(multiplayer.game_name) - 1);
			multiplayer.game_name[NUMBEROF(multiplayer.game_name) - 1] = 0;
			gametype_setup_end();
			return ui_widget_port_open(widget, SERVER_SETUP_NAME, widget_deleted);
		}
		else if (!strcmp(name, "port map vote open"))
		{
			struct widget_instance *team = named(widget, "lobby_button_team", 0);

			if (map_vote_open())
				return TRUE;
			if (team && team->visible)
				ui_widget_port_dispatch_event(team, BUTTON_A, controller, widget_deleted);
			return FALSE;
		}
		else if (!strcmp(name, "port map vote dispose"))
			menu_map_previews_dispose(MENU_PREVIEW_VOTE);
		else if (!strcmp(name, "port lobby dispose"))
			menu_map_previews_dispose(MENU_PREVIEW_LOBBY);
		else if (!strcmp(name, "port map vote choose"))
		{
			return map_vote_choose(widget);
		}
		else if (!strcmp(name, "port map vote move"))
		{
			return map_vote_move(widget, event);
		}
		else if (!strcmp(name, "port lobby add player"))
		{
			if (!strcmp(screen_of(widget)->name, "preview_screen") &&
				!preview_has_room(preview_game(), lobby_local_player_count() + 1))
				return campaign_fail();
			return lobby_add_player(controller);
		}
		else if (!strcmp(name, "port join4 open"))
		{
			return join4_open(widget);
		}
		else if (!strcmp(name, "port join4 playing") || !strcmp(name, "port join4 opener"))
		{
			/* (join4_open sends their events only to the quarters to set) */
			return TRUE;
		}
		else if (!strcmp(name, "port join4 select"))
		{
			return join4_select(widget, event, widget_deleted);
		}
		else if (!strcmp(name, "port join4 join"))
		{
			return join4_join(controller_of(widget));
		}
		else if (!strcmp(name, "port join4 choosing"))
		{
			/* (the spinner on a profile no other player has) */
			extern long ui_widget_port_spinner_first_available(struct widget_instance *widget,
				boolean (*usable)(short controller, long profile));
			long profile = ui_widget_port_spinner_first_available(widget, join4_profile_free);

			if (controller_of(widget) < MAXIMUM_LOCAL_PLAYERS)
				join4.starting[controller_of(widget)] = profile;
			return join4_set(controller_of(widget), _join4_choosing);
		}
		else if (!strcmp(name, "port join4 unready"))
		{
			return join4_set(controller_of(widget), _join4_choosing);
		}
		else if (!strcmp(name, "port join4 leave"))
		{
			return join4_set(controller_of(widget), _join4_away);
		}
		else if (!strcmp(name, "port join4 ready"))
		{
			return join4_set(controller_of(widget), _join4_selected);
		}
		else if (!strcmp(name, "port join4 back"))
		{
			return join4_back(event_controller(widget, event));
		}
		else if (!strcmp(name, "port join4 done"))
		{
			return join4_done(controller_of(widget));
		}
		else if (!strcmp(name, "port lobby join"))
		{
			return lobby_join_start(widget, controller, widget_deleted);
		}
		else if (!strcmp(name, "port lobby leave"))
		{
			return lobby_leave(widget, event, controller, widget_deleted);
		}
		else if (!strcmp(name, "port lobby player list initialize"))
		{
			return lobby_player_list_initialize(widget);
		}
		else if (!strcmp(name, "port lobby player choose"))
		{
			return lobby_player_choose();
		}
		else if (!strcmp(name, "port lobby preview add"))
		{
			return preview_add(widget, controller, widget_deleted);
		}
		else if (!strcmp(name, "port lobby preview leave"))
		{
			return preview_leave(controller);
		}
		else if (!strcmp(name, "port coop begin"))
		{
			return coop_begin(controller);
		}
		else if (!strcmp(name, "port coop player 2 list initialize"))
		{
			return coop_player2_list_initialize(widget);
		}
		else if (!strcmp(name, "port coop player 2"))
		{
			return coop_player2_choose(controller);
		}
		else if (!strcmp(name, "request del player profile"))
		{
			if (menu_xbox_selection() && !strcmp(widget->name, "player_profile_manager_screen"))
				return FALSE;
			return profile_delete_request();
		}
		else if (!strcmp(name, "final del player profile"))
		{
			return profile_delete();
		}
		else if (!strcmp(name, "color picker menu initialize"))
		{
			return color_list_initialize(widget);
		}
		else if (!strcmp(name, "color picker select color"))
		{
			return color_choose();
		}
		else if (!strcmp(name, "controls binding slot"))
		{
			controls_screen.slot = (short)!controls_screen.slot;
		}
		else if (!strcmp(name, "campaign menu init"))
		{
			return campaign_menu_initialize(controller);
		}
		else if (!strcmp(name, "campaign menu continue"))
		{
			return campaign_continue(controller);
		}
		else if (!strcmp(name, "initialize sp level list solo"))
		{
			return level_list_initialize(widget, controller);
		}
		else if (!strcmp(name, "solo level set map"))
		{
			return level_choose(widget);
		}
		else if (!strcmp(name, "port mcc solo folder back"))
		{
			return mcc_solo_back(widget, widget_deleted);
		}
		else if (!strcmp(name, "difficulty item select"))
		{
			return difficulty_start(sibling_index(widget), controller);
		}
		else if (!strcmp(name, "set difficulty"))
		{
			main_set_difficulty(PIN(difficulty_shown(widget), 0, 3));
		}
		else if (!strcmp(name, "load game menu init"))
		{
			return saved_game_list_initialize(widget, controller);
		}
		else if (!strcmp(name, "load game menu activated"))
		{
			return saved_game_continue(controller);
		}
		else if (!strcmp(name, "load game menu delete request"))
		{
			return saved_game_delete_request();
		}
		else if (!strcmp(name, "load game menu delete finish"))
		{
			return saved_game_delete(controller);
		}
		else if (!strcmp(name, "gamespy back handler") || !strcmp(name, "gamespy dismiss error") ||
			!strcmp(name, "gamespy dismiss filters"))
		{
			ui_widget_port_go_back(widget);
			*widget_deleted = TRUE;
		}
		else if (!strcmp(name, "gamemode menu init"))
		{
			gamemode_menu_init(widget);
		}
		else if (!strcmp(name, "gamemode select standard"))
		{
			s_selected_gamemode = 0;
		}
		else if (!strcmp(name, "gamemode select forge"))
		{
			s_selected_gamemode = 1;
		}
		return TRUE;
	}
}

void pc_menu_game_data_function_invoke(
	struct widget_instance *widget,
	long function)
{
	char const *name = pc_menu_game_data_input_name(function);

	if (forge_menu_game_data(widget, function))
		return;
	if (!name)
		return;
	/* (a text field whose screen has gone: let go of) */
	if (text_field.row && system_milliseconds() - text_field_shown_time > 500)
		text_field_end(FALSE);
	if (!strcmp(name, "gamemode menu update"))
		gamemode_menu_update(widget);
	else if (!strcmp(name, "mp type screen update"))
		mp_type_screen_update(widget);
	else if (!strcmp(name, "solo map list update"))
		level_list_update(widget);
	else if (!strcmp(name, "mp map list update"))
		map_list_update(widget);
	else if (!strcmp(name, "gt select list update"))
		gametype_list_update(widget);
	else if (!strcmp(name, "server settings update"))
		server_settings_update(widget);
	else if (!strcmp(name, "port password update"))
		password_screen_update(widget);
	else if (!strcmp(name, "gamespy screen update"))
		lobby_browser_update(widget);
	else if (!strcmp(name, "gt edit list update"))
		gametype_edit_list_update(widget);
	else if (!strcmp(name, "get edit game settings name"))
		gametype_edit_name(widget);
	else if (!strcmp(name, "game settings lists text update"))
	{
		gametype_option_help(widget);
		filters_help(widget);
	}
	else if (!strcmp(name, "mp edit profile set rule text"))
		gametype_engine_name(widget);
	else if (!strcmp(name, "mp prof vehicles update"))
	{
		vehicles_update(widget);
		if (!gametype_edit.setup)
			gametype_option_help(widget);
	}
	else if (!strcmp(name, "port lobby preview update"))
		preview_update(widget);
	else if (!strcmp(name, "port lobby update"))
		lobby_update(widget);
	else if (!strcmp(name, "port map vote update"))
		map_vote_update(widget);
	else if (!strcmp(name, "port join4 update"))
		join4_update(widget);
	else if (!strcmp(name, "port settings help"))
	{
		menu_style_rows_show(widget);
		video_rows_show(widget);
		color_depth_row_show(widget);
		hud_button_style_row_show(widget);
		master_servers_show(widget);
		discord_account_show(widget);
		hdr_calibration_row_show(widget);
		settings_help(widget);
	}
	else if (!strcmp(name, "port shadow rows"))
		shadow_rows_show(widget);
	else if (!strcmp(name, "port hdr calibration"))
		hdr_calibration_update(widget);
	else if (!strcmp(name, "controls update menu"))
		controls_update(widget);
	else if (!strcmp(name, "port controller update"))
		pad_editor_update(widget);
    else if (!strcmp(name,"port mcc share text")) {
        wchar_t text[512];
        mcc_share_game_prompt_text(text);
        text_set_length(widget,text,512);
    }
    else if (!strcmp(name,"port mcc downloads text")) {
        wchar_t text[512];
        mcc_share_menu_text(text);
        text_set_length(widget,text,512);
    }
    else if (!strcmp(name,"port steam update"))
        steam_update(widget);
    else if (!strcmp(name,"port mcc downloads update")) {
        struct widget_instance *remove=named(widget,"remove",0);
        if (remove) {
            remove->visible=mcc_share_menu_can_remove();
            text_set(remove,mcc_share_menu_confirming() ? L"CONFIRM REMOVAL" : L"REMOVE SELECTED");
        }
        if (!widget->focused_child || !widget->focused_child->visible ||
            widget->parameters.list.selected_index<1 || widget->parameters.list.selected_index>4 ||
            (widget->parameters.list.selected_index==3 && !mcc_share_menu_can_remove()))
            focus_row(widget,4);
    }
    else if (!strcmp(name,"port mcc share update")) {
        struct widget_instance *download=named(widget,"download",0);
        struct widget_instance *workshop=named(widget,"workshop",0);
        struct widget_instance *browser=named(widget,"browser",0);
        boolean steam=mcc_share_game_has_workshop();
#if defined(HALO_ANDROID) || defined(HALO_WEB)
        steam=FALSE;
#endif
        if (download) download->visible=mcc_share_game_can_download();
        if (workshop) workshop->visible=steam;
        if (browser) browser->visible=mcc_share_game_has_workshop();
        if (widget->parameters.list.selected_index<1 ||
            (widget->parameters.list.selected_index==1 && !mcc_share_game_can_download()) ||
            (widget->parameters.list.selected_index==2 && !steam) ||
            (widget->parameters.list.selected_index==3 && !mcc_share_game_has_workshop()))
            focus_row(widget,mcc_share_game_can_download() ? 1 : steam ? 2 : mcc_share_game_has_workshop() ? 3 : 4);
    }
	else if (!strcmp(name, "port mods update") && !menu_mods_community())
		mods_update(widget);
	else if (!strcmp(name, "color picker update"))
		color_list_update(widget);
	else if (!strcmp(name, "3wide player profile list update"))
		profile_list_update(widget);
	else if (!strcmp(name, "load game list update"))
		saved_game_list_update(widget);
	else if (!strcmp(name, "port gamepad layout preview"))
		profile_gamepad_layout(widget);
	else if (!strcmp(name, "port coop friendly fire text"))
		coop_friendly_fire_text(widget);
	else if (!strcmp(name, "port playlist edit desc"))
		playlist_edit_description(widget);
}
/* port: a Custom Edition map's own New Game screen names Halo PC's functions
26 (the list's start) and 46 or 52 (its update): the menus' map list runs for it */
boolean pc_menu_map_list_initialize(struct widget_instance *widget)
{
	custom_edition_menu_cancel_draft();
	return map_list_initialize(widget);
}
/* port: the map list's update for a map's own screen, with its arrows placed and the menus' row marks hidden */
void pc_menu_map_list_update(struct widget_instance *widget)
{
	char const *const *names;
	short last;

	map_list_update(widget);

	{
		struct widget_instance *row_top = named(widget, "list_item_0", 0);
		struct widget_instance *row_end = named(widget, "list_item_10", 0);
		short total = ui_widget_port_multiplayer_maps(&names, &last);

		if (row_top)
		{
			scroll_button_set(row_top, "scroll_up_button", TRUE, map_list.first > 0);
			scroll_button_set(row_top, "scroll_down_button", FALSE, FALSE);
		}
		if (row_end)
		{
			/* port: the last row is the down arrow's, not a map's */
			row_end->visible = TRUE;
			visible_set(named(row_end, "list_item_text", 0), FALSE);
			visible_set(named(row_end, "list_item_arrows", 0), FALSE);
			scroll_button_set(row_end, "scroll_up_button", FALSE, FALSE);
			scroll_button_set(row_end, "scroll_down_button", TRUE, map_list.first + CUSTOM_MAP_LIST_ROWS < total);
		}
	}
	hide_row_arrows(widget);
}

#include "custom_edition_menu_session.inl"

/* port: the menus' gametype list, for a map's own gametype screen */
boolean pc_menu_gametype_list_initialize(struct widget_instance *list)
{
	return gametype_list_initialize(list);
}
/* port: the menus' gametype list, for a map's own gametype screen */
void pc_menu_gametype_list_update(struct widget_instance *list)
{
	gametype_list_update(list);
	hide_row_arrows(list);
}
/* port: a map's own list's first and last rows are its scroll arrows: a page up or down */
void pc_menu_map_row_click(struct widget_instance *row)
{
	char const *const *names;
	short last_used;
	short total;

	if (!strcmp(row->name, "list_item_0"))
	{
		if (map_list.first > 0)
			ui_play_audio_feedback_sound(SOUND_CURSOR);
		map_list.first = (short)MAX(0, map_list.first - CUSTOM_MAP_LIST_ROWS);
	}
	else if (!strcmp(row->name, "list_item_10"))
	{
		total = ui_widget_port_multiplayer_maps(&names, &last_used);
		if (map_list.first + CUSTOM_MAP_LIST_ROWS < total)
			ui_play_audio_feedback_sound(SOUND_CURSOR);
		map_list.first = (short)MIN(MAX(0, total - CUSTOM_MAP_LIST_ROWS), map_list.first + CUSTOM_MAP_LIST_ROWS);
	}
}

/* port: a map's own OK button (Halo PC's function 164) runs the handlers its
screen's list has for the custom activation event */
boolean pc_menu_activate_screen(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean deleted = FALSE;
	boolean found;

	found = ui_widget_port_dispatch_event(screen_of(widget), EVENT_CUSTOM_ACTIVATION, event_controller(widget, event), &deleted);
	if (deleted)
		*widget_deleted = TRUE;
	return found;
}

boolean network_game_client_update_local_player_data(void *client, struct network_player *player);
struct network_game *network_game_get_game(void);

/* port: red 0, blue 1, for the pressing controller's player: in the lobby,
and in a game (the host applies it: mcc_ui_team_request) */
boolean pc_menu_team_set(struct widget_instance *widget, struct event_record *event, char team)
{
	struct network_game *game = network_game_get_game();
	short machine_index = network_game_client_get_local_machine_index();
	short controller = event_controller(widget, event);
	long index;

	if (!game || machine_index == NONE || !game->variant.universal_variant.teams ||
		game->variant_options.auto_team_balance)
	{
		return campaign_fail();
	}
	for (index = 0; index < (long)NUMBEROF(game->players); index++)
	{
		if (network_player_is_valid(&game->players[index]) &&
			(short)game->players[index].machine_index == machine_index &&
			(short)game->players[index].controller_index == controller)
		{
			struct network_player player = game->players[index];

			player.team_index = team;
			return network_game_client_update_local_player_data(global_network_game_client_get(), &player)
				|| campaign_fail();
		}
	}
	return campaign_fail();
}

/* port: a Custom Edition map's choose team screen (Halo PC's function 157):
the pressed control identifies the team, independent of its place in the list */
boolean pc_menu_team_choose(struct widget_instance *widget, struct event_record *event)
{
	if (!widget || !widget->name)
		return campaign_fail();
	if (!strcmp(widget->name, "blue_team_button"))
		return pc_menu_team_set(widget, event, 1);
	if (!strcmp(widget->name, "red_team_button"))
		return pc_menu_team_set(widget, event, 0);
	return campaign_fail();
}

#include "custom_edition_menu_events.inl"

/* match a page-prefixed button in this list without entering a nested page */
static struct widget_instance *controller_child(struct widget_instance *parent, char const *suffix)
{
	struct widget_instance *child;
	size_t length = strlen(suffix);

	for (child = parent ? parent->child : NULL; child; child = child->next)
	{
		size_t n = child->name ? strlen(child->name) : 0;

		if (child->visible && !child->disabled && n >= length &&
			(n == length || child->name[n - length - 1] == '_') && !strcmp(child->name + n - length, suffix))
			return child;
	}
	return NULL;
}

boolean pc_menu_controller_button(struct widget_instance *screen, short button, short port, boolean physical, boolean *deleted)
{
	struct widget_instance *list = screen->focused_child;
	struct widget_instance *bar, *action;

	*deleted = FALSE;
	if (!screen->name || !pc_menu_tag(screen->definition_tag_index))
		return FALSE;
	/* Mods uses the triggers for priority and Y for details in every layout. */
	if (button == BUTTON_X && (menu_xbox_selection() || (physical && menu_controller_navigation(port))) &&
		pc_menu_mods_active(screen))
	{
		bar = controller_child(list, "button_bar");
		action = controller_child(bar, "button_ok");
		return action && ui_widget_port_dispatch_event(action, BUTTON_A, port, deleted);
	}
	/* (Tab and Delete post Y and X without a physical pad. Enter
	and mouse clicks still go to the focused item) */
	if (!physical || !menu_controller_navigation(port))
	{
		if (!menu_xbox_selection() || (button != BUTTON_X && button != BUTTON_Y) || text_field_editing(NULL))
			return FALSE;
		/* (the playlist handles Delete itself but needs Y for Create New
		even when the extra controller shortcuts are off) */
		if (list && list->name && !strcmp(list->name, "playlist_select_list"))
		{
			if (button == BUTTON_X)
				return FALSE;
		}
		else if (physical)
			return FALSE;
	}
	if (button == BUTTON_X || button == BUTTON_Y)
	{
		struct widget_instance *manager = !strcmp(screen->name, "player_profile_manager") ? list : screen;

		/* (the PC menu expects X for Delete and Y for Create New.
		Only physical presses need swapping.) */
		if (!menu_xbox_selection() && manager && manager->name && !strcmp(manager->name, "player_profile_manager_screen"))
		{
			if (manager->visible && !manager->disabled)
				ui_widget_port_dispatch_event(manager, button == BUTTON_X ? BUTTON_Y : BUTTON_X, port, deleted);
			return TRUE;
		}
	}
	if (list && list->name && list->visible && !list->disabled)
	{
		struct widget_instance *row = list->focused_child;
		struct widget_instance *spinner = row ? row->focused_child : NULL;

		if (!strcmp(screen->name, "server_settings_screen") && !strcmp(list->name, "options_menu"))
		{
			/* (A opens the selected row, X starts from anywhere in setup) */
			if (button != BUTTON_X)
				return FALSE;
			bar = controller_child(list, "button_bar");
			action = controller_child(bar, "button_ok");
			return action && ui_widget_port_dispatch_event(action, BUTTON_A, port, deleted);
		}
		if (button == BUTTON_X || button == BUTTON_Y)
		{
			if (!strcmp(list->name, "playlist_select_list"))
			{
				/* (never let Create New fall through to the original X binding for Delete) */
				bar = controller_child(list, "playlist_button_bar");
				action = controller_child(bar, button == (menu_xbox_selection() ? BUTTON_Y : BUTTON_X) ?
					"playlist_button_new" : "playlist_button_delete");
				if (action)
					ui_widget_port_dispatch_event(action, BUTTON_A, port, deleted);
				return TRUE;
			}
		}
		/* (Back can have focus and the delete dialogs truncate both button names.
		The common caption index identifies OK.) */
		if (button == BUTTON_A && (!strcmp(list->name, "quit_button_bar") ||
			!strncmp(list->name, "confirm_delete_", 15)))
		{
			for (action = list->child; action; action = action->next)
				if (action->visible && !action->disabled && pc_menu_string_index(action->definition_tag_index) == 1)
					return ui_widget_port_dispatch_event(action, BUTTON_A, port, deleted);
			return FALSE;
		}
		if ((button == BUTTON_A || button == BUTTON_Y) &&
			(strstr(list->name, "options_menu") || !strcmp(list->name, "opence_menu")))
		{
			if ((!strcmp(screen->name, "controller_remapping_screen") &&
				(pad_editor.capturing != NONE || pad_editor.proposed != NONE)) ||
				(!strcmp(screen->name, "controls_settings_screen") && controls_screen.capturing_control != NONE))
				return FALSE;
			/* (left and right adjust spinners, but submenus and bindings need A) */
			if (button == BUTTON_A && (!spinner || spinner->type != 2 ||
				(!strcmp(list->name, "options_menu") && !pc_menu_setting_get(spinner->definition_tag_index))))
				return FALSE;
			bar = controller_child(list, "button_bar");
			action = controller_child(bar, button == BUTTON_Y ? "button_defaults" : "button_ok");
			if (action)
				return ui_widget_port_dispatch_event(action, BUTTON_A, port, deleted);
		}
	}
	if (!strcmp(screen->name, "server_browser_screen") || !strcmp(screen->name, "join_game_screen"))
		return browser_controller_button(screen, button, port, deleted);
	return lobby_controller_button(screen, button, port, deleted);
}

/* Y opens Game Setup for hosts and Add Player for clients */
static short controller_prompt_button(char const *bar, char const *name, wchar_t const *caption)
{
	if (menu_xbox_selection())
	{
		if (!strcmp(name, "map_vote_button_lobby"))
			return BUTTON_B;
		if (!strcmp(name, "load_level_select_button_delete"))
			return BUTTON_X;
		if (!strcmp(name, "direct_ip_button_join") || !strcmp(name, "join_game_button_join") ||
			!wcscmp(caption, L"JOIN GAME") || !wcscmp(caption, L"CONNECT"))
			return BUTTON_A;
	}
	if (!strcmp(name, "profile_manager_button_new") || !strcmp(name, "playlist_button_new") ||
		!strcmp(name, "button_down") || (!strcmp(name, "button_ok") && !wcscmp(caption, L"START GAME")))
		return BUTTON_X;
	if (!strcmp(name, "forge_button_delete"))
		return BUTTON_X;
	if (!strcmp(name, "forge_button_open"))
		return BUTTON_A;
	if (!strcmp(name, "profile_manager_button_delete") || !strcmp(name, "playlist_button_delete") ||
		!strcmp(name, "button_up"))
		return BUTTON_Y;
	if (!strcmp(name, "lobby_button_add"))
		return !strcmp(bar, "lobby_client_bar") ? BUTTON_Y : NONE;
	if (!strcmp(name, "lobby_button_setup") || !strcmp(name, "preview_button_add") ||
		!strcmp(name, "button_defaults"))
		return BUTTON_Y;
	if (!strcmp(name, "lobby_button_leave") || !strcmp(name, "preview_button_back") ||
		!strcmp(name, "common_button_back") || !strcmp(name, "common_button_cancel") || !strcmp(name, "button_back") ||
		!wcscmp(caption, L"CANCEL"))
		return BUTTON_B;
	if (!strcmp(name, "preview_button_join") || !strcmp(name, "lobby_button_start") ||
		!strcmp(name, "lobby_button_host_start") || !wcscmp(caption, L"OK"))
		return BUTTON_A;
	if (!strcmp(bar, "join_game_button_bar"))
	{
		if (!strcmp(name, "button_refresh"))
			return BUTTON_X;
		if (!strcmp(name, "button_join"))
			return BUTTON_A;
	}
	return NONE;
}

static boolean controller_caption(rectangle2d bounds, short button, short port, wchar_t const *caption,
	boolean focused, real alpha, short alignment)
{
	short width, middle, space;
	rectangle2d icon;
	pixel32 color;

	if (menu_xbox_prompts())
		return menu_xbox_prompt(bounds, button, port, caption, focused, alpha, MENU_PANEL_CENTER);

	width = menu_panel_width(caption, FALSE, 1.0f);
	width = MIN(width, bounds.x1 - bounds.x0 - 23);
	middle = (bounds.y0 + bounds.y1) / 2;
	/* (bring paired actions together inside their original hit areas) */
	space = bounds.x1 - bounds.x0 - width - 23;
	icon.x0 = bounds.x0 + space / 2;
	if (alignment == MENU_PANEL_RIGHT)
		icon.x0 = bounds.x0 + space - MIN(7, space / 2);
	else if (alignment == MENU_PANEL_LEFT)
		icon.x0 = bounds.x0 + MIN(12, space / 2);
	icon.x1 = icon.x0 + 18;
	icon.y0 = middle - 11;
	icon.y1 = middle + 11;
	color = (pixel32)(alpha * 255.0f) << 24;
	if (!menu_controller_shortcut(button, port, &icon, color | 0x00FFFFFF))
		return FALSE;
	bounds.x0 = icon.x1 + 5;
	bounds.x1 = bounds.x0 + width;
	color |= focused ? 0x00FFFFFF : 0x00D4D4D4;
	menu_panel_text(&bounds, caption, FALSE, TRUE, 1.0f, color);
	return TRUE;
}

boolean menu_controller_caption(rectangle2d bounds, short button, short port, wchar_t const *caption,
	boolean focused, real alpha)
{
	return controller_caption(bounds, button, port, caption, focused, alpha, MENU_PANEL_CENTER);
}

static void join4_footer(struct widget_instance *widget, rectangle2d const *bounds)
{
	short port = menu_join_controller(0);
	boolean back_first = menu_xbox_prompts();
	rectangle2d button;

	if (port == NONE)
	{
		if (!back_first)
			return;
		port = 0;
	}
	set_rectangle2d(&button, bounds->x1 + 5, bounds->y0 - 5, bounds->x1 + 133, bounds->y0 + 19);
	if (back_first)
		offset_rectangle2d(&button, 130, 0);
	if (menu_controller_caption(button, BUTTON_A, port, L"SELECT", FALSE, 1.0f))
		ui_widget_port_button_target(widget, &button, BUTTON_A);
	offset_rectangle2d(&button, back_first ? -130 : 130, 0);
	if (menu_controller_caption(button, BUTTON_B, port, L"BACK", FALSE, 1.0f))
		ui_widget_port_button_target(widget, &button, BUTTON_B);
}

boolean pc_menu_controller_prompt(struct widget_instance *widget, rectangle2d bounds, boolean focused,
	real alpha, long strings, short index)
{
	short port = controller_of(widget);
	short button, ignored, alignment = MENU_PANEL_CENTER;
	struct widget_instance *other;
	rectangle2d bar;
	wchar_t const *caption;
	boolean xbox_style = menu_xbox_prompts();

	if (xbox_style && (button = xbox_selection_prompt_bounds(widget, &bounds)) != NONE)
	{
		boolean color = !strcmp(widget->parent->name, "color_select_button_bar");

		if (!strcmp(widget->parent->name, "forge_browser_button_bar"))
		{
			if (button == BUTTON_A)
				caption = L"OPEN MAP";
			else if (button == BUTTON_X)
				caption = forge_edit_maps_confirming_delete() ? L"CONFIRM DEL" : L"DELETE";
			else
				caption = forge_edit_maps_confirming_delete() ? L"CANCEL" : L"BACK";
		}
		else if (button == BUTTON_A)
			caption = color ? L"ACCEPT" : L"SELECT";
		else if (button == BUTTON_B)
			caption = color ? L"CANCEL" : L"BACK";
		else
			caption = button == BUTTON_Y ? L"CREATE NEW" : L"DELETE";
		focused = focused && widget->parent->parent->focused_child == widget->parent;
		return menu_xbox_prompt(bounds, button, port, caption, focused, alpha, MENU_PANEL_LEFT);
	}
	if (!widget->name || !widget->parent || !widget->parent->name ||
		(!xbox_style && !menu_controller_navigation(port)) ||
		!pc_menu_tag(widget->definition_tag_index))
		return FALSE;
	if (widget->parameters.text_box.string_list_index != NONE)
		index = widget->parameters.text_box.string_list_index;
	caption = strings == NONE ? widget->parameters.text_box.text : unicode_string_list_get_string(strings, index);
	if (!caption || caption == (wchar_t *)-1 || !*caption)
		return FALSE;
	button = controller_prompt_button(widget->parent->name, widget->name, caption);
	if (xbox_style)
	{
		/* (the bar remembers its last item while the list has focus) */
		struct widget_instance *list = widget->parent->parent;

		if (list && list->type == 3 && list->focused_child != widget->parent)
			focused = FALSE;
		if (button == NONE && focused)
			button = BUTTON_A;
	}
	if (button == NONE)
		return FALSE;
	if (!strcmp(widget->name, "lobby_button_start"))
		caption = L"START GAME";
	/* (dialogs fit 24-unit buttons inside a 20-unit bar) */
	pc_menu_widget_text_bounds(widget->parent->definition_tag_index, &bar, &ignored);
	if (bar.y1 - bar.y0 == 20)
		bounds.y1 -= 2;
	/* (Back can precede OK in the child list regardless of its position) */
	if (!xbox_style && (button == BUTTON_A || button == BUTTON_B || !strcmp(widget->name, "preview_button_add") ||
		!strcmp(widget->name, "lobby_button_add")))
	{
		for (other = widget->parent->child; other; other = other->next)
		{
			short distance = other->horizontal_offset - widget->horizontal_offset;

			if (!other->visible || other->vertical_offset != widget->vertical_offset)
				continue;
			if (button == BUTTON_B)
				distance = -distance;
			if (distance >= 128 && distance <= 136)
			{
				alignment = button == BUTTON_B ? MENU_PANEL_LEFT : MENU_PANEL_RIGHT;
				break;
			}
		}
	}
	return controller_caption(bounds, button, port, caption, focused,
		widget->disabled ? alpha * (100.0f / 255.0f) : alpha, alignment);
}
