/*
CUSTOM_EDITION_MENU.H

Map-authored Halo PC widgets have their own event numbers and pause-menu
state. The widget dispatcher and the network server call into their owner here.
*/

#ifndef CUSTOM_EDITION_MENU_H
#define CUSTOM_EDITION_MENU_H

#include "cseries.h"

struct widget_instance;
struct event_record;
struct network_game_server;

/* event numbers stored in Halo PC widget definitions */
enum
{
	_halo_pc_function_color_init = 61,
	_halo_pc_function_color_ok = 63,
	_halo_pc_function_back = 109,
	_halo_pc_function_controls_init = 113,
	_halo_pc_function_video_init = 114,
	_halo_pc_function_controls_bind = 115,
	_halo_pc_function_mouse_init = 121,
	_halo_pc_function_mouse_ok = 122,
	_halo_pc_function_audio_init = 123,
	_halo_pc_function_audio_ok = 124,
	_halo_pc_function_video_ok = 125,
	_halo_pc_function_controls_ok = 127,
	_halo_pc_function_gamepad_init = 129,
	_halo_pc_function_gamepad_dispose = 130,
	_halo_pc_function_gamepad_ok = 131,
	_halo_pc_function_gamepad_activate = 132,
	_halo_pc_function_mouse_defaults = 133,
	_halo_pc_function_audio_defaults = 134,
	_halo_pc_function_video_defaults = 135,
	_halo_pc_function_controls_defaults = 136,
	_halo_pc_function_change_settings = 137,
	_halo_pc_function_controls_back = 152,
	_halo_pc_function_controls_advanced = 153,
	_halo_pc_function_choose_team = 157,
	_halo_pc_function_map_row = 160,
	_halo_pc_function_restart = 163,
	_halo_pc_function_map_ok = 164,
	_halo_pc_function_network_init = 166,
	_halo_pc_function_network_ok = 167,
	_halo_pc_function_network_defaults = 187
};

boolean custom_edition_menu_widget(struct widget_instance const *widget);
short pc_menu_gamepad_arrow_pull(struct widget_instance *spinner);
wchar_t const *pc_menu_gamepad_text(struct widget_instance *widget);
short custom_edition_menu_event(struct widget_instance *widget, struct event_record *event, word function_index,
	boolean *widget_deleted);
void custom_edition_menu_cancel_draft(void);
void custom_edition_menu_widget_deleted(struct widget_instance *widget);
void custom_edition_menu_server_dispose(struct network_game_server *server);
boolean pc_menu_restart_game_pending(struct network_game_server const *server);
boolean pc_menu_new_game_apply(void);

#endif
