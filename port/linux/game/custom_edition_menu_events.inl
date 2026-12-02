/* a map's controls screen puts the mouse settings over the bindings. The hidden
panel and the unused device selector must not take focus when the screen opens. */
static boolean custom_edition_controls_init(struct widget_instance *widget)
{
	struct widget_instance *panel;

	for (panel = widget->child; panel; panel = panel->next)
	{
		if (!strcmp(panel->name, "advanced_settings_screen"))
		{
			panel->visible = FALSE;
			panel->disabled = TRUE;
		}
		else if (!strcmp(panel->name, "controls_options_menu") && panel->child &&
			!strcmp(panel->child->name, "op_device"))
		{
			panel->child->visible = FALSE;
			panel->child->disabled = TRUE;
		}
	}
	return controls_load(FALSE);
}

short custom_edition_menu_event(struct widget_instance *widget, struct event_record *event,
	word function_index, boolean *widget_deleted)
{
	short result = NONE;

	if (!custom_edition_menu_widget(widget))
		return NONE;
	switch (function_index)
	{
	case _halo_pc_function_back:
		if (!pc_menu_gamepad_back(widget) && !pc_menu_network_back(widget))
		{
			ui_widget_port_go_back(widget);
			*widget_deleted = TRUE;
		}
		return TRUE;
	case _halo_pc_function_color_init:
	case _halo_pc_function_color_ok:
		/* (these Xbox function numbers mean a different layout on the map's colour list) */
		if (widget->name && !strcmp(widget->name, "color_select_list"))
			return function_index == _halo_pc_function_color_init ? color_list_initialize(widget) : color_choose();
		break;
	case _halo_pc_function_map_row:
		if (widget->parent && widget->parent->name && !strcmp(widget->parent->name, "color_select_list"))
			pc_menu_color_row_click(widget);
		else
			pc_menu_map_row_click(widget);
		return TRUE;
	case _halo_pc_function_map_ok:
		return pc_menu_activate_screen(widget, event, widget_deleted);
	case _halo_pc_function_choose_team:
		return pc_menu_team_choose(widget, event);
	case _halo_pc_function_restart:
		return pc_menu_restart_game(widget_deleted);
	case _halo_pc_function_change_settings:
		/* (the settings screen closes immediately unless a profile is being edited) */
		return pc_menu_profile_edit_begin();
	case _halo_pc_function_controls_init:
		return custom_edition_controls_init(widget);
	case _halo_pc_function_controls_bind:
		return control_capture_begin(widget);
	case _halo_pc_function_controls_ok:
		return controls_save();
	case _halo_pc_function_controls_defaults:
		return controls_load(TRUE);
	case _halo_pc_function_controls_back:
		if (widget->name && !strcmp(widget->name, "controls_settings_screen"))
			return controls_back(widget, widget_deleted);
		break;
	case _halo_pc_function_network_init:
	case _halo_pc_function_network_ok:
	case _halo_pc_function_network_defaults:
		result = pc_menu_network_function(widget, function_index);
		break;
	case _halo_pc_function_video_init:
	case _halo_pc_function_video_ok:
	case _halo_pc_function_video_defaults:
		result = pc_menu_video_function(widget, function_index, widget_deleted);
		break;
	case _halo_pc_function_audio_init:
	case _halo_pc_function_audio_ok:
	case _halo_pc_function_audio_defaults:
		result = pc_menu_audio_function(widget, function_index);
		break;
	case _halo_pc_function_mouse_init:
	case _halo_pc_function_mouse_ok:
	case _halo_pc_function_mouse_defaults:
		result = pc_menu_mouse_function(widget, function_index);
		break;
	case _halo_pc_function_gamepad_init:
	case _halo_pc_function_gamepad_dispose:
	case _halo_pc_function_gamepad_ok:
	case _halo_pc_function_gamepad_activate:
		result = pc_menu_gamepad_function(widget, function_index);
		break;
	}
	if (result != NONE)
		return result;
	/* (an unimplemented Halo PC function still lets its handler open the next widget) */
	return function_index >= 102 && function_index < PC_MENU_FUNCTION_BASE ? TRUE : NONE;
}
