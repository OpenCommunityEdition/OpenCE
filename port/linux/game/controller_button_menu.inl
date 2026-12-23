/* Included by menu_functions.c: pending spinners remain independent, so Cancel,
 * Defaults and family changes never overwrite the saved manual preference. */
static void controller_button_rows_show(struct widget_instance *list)
{
    static char const *rows[] = {"op_hud_button_style", "op_hud_button_style_xbox",
        "op_hud_button_style_ps", "op_hud_button_style_switch", "op_detected_button_style"};
    static char const *spinners[] = {"hud_button_style_spinner", "hud_button_style_xbox_spinner",
        "hud_button_style_ps_spinner", "hud_button_style_switch_spinner"};
    static char const *pairs[][2] = {
        {"op_hud_bumper_style_duke", "op_hud_start_back_style_duke"},
        {"op_hud_bumper_style_slim", "op_hud_start_back_style_slim"},
        {"op_hud_bumper_style_360", "op_hud_start_back_style_360"}};
    struct widget_instance *automatic = named(list, "auto_button_detection_spinner", 0);
    struct widget_instance *shown, *row, *child, *label, *spinner;
    struct pc_menu_setting *setting;
    struct controller_device device;
    short top, index, family = 0, selected, port;
    int style = -1, preset, pair, button;
    boolean changed = FALSE;
    boolean detect = FALSE;
    boolean dualsense, menu_style;
    wchar_t caption[64];
    if (!automatic) return;
    port = controller_of(list);
    controller_device_get(port, &device);
    setting = pc_menu_setting_get(automatic->definition_tag_index);
    index = automatic->parameters.list.selected_index;
    if (setting && index >= 0 && index < setting->value_count && !strcmp(setting->values[index], "true"))
    {
        detect = TRUE;
        family = (short)device.family;
    }
    if (family < 0 || family > 3) family = 0;
    spinner = named(list, "keyboard_glyphs_spinner", 0);
    setting = spinner ? pc_menu_setting_get(spinner->definition_tag_index) : NULL;
    index = spinner ? spinner->parameters.list.selected_index : -1;
    if (detect && setting && index >= 0 && index < setting->value_count &&
        !strcmp(setting->values[index], "true") && keyboard_prompt_active(port)) family = 4;
    shown = named(list, rows[family], 0);
    if (!shown) return;
    for (index = 0; index < 5; index++)
    {
        row = named(list, rows[index], 0);
        if (!row) continue;
        row->visible = row == shown;
    }
    spinner = family < 4 ? named(list, spinners[family], 0) : NULL;
    setting = spinner ? pc_menu_setting_get(spinner->definition_tag_index) : NULL;
    index = spinner ? spinner->parameters.list.selected_index : -1;
    if (setting && index >= 0 && index < setting->value_count && strcmp(setting->values[index], "keyboard"))
        style = controller_button_style_index(setting->values[index]);
    /* (only a change to this spinner selects a preset, not loading or switching devices) */
    if (setting)
    {
        changed = setting->previous_index != index;
        setting->previous_index = index;
    }
    row = named(list, "op_hud_bumper_style", 0);
    if (row) row->visible = style == CONTROLLER_XBOX_CLASSIC || style == CONTROLLER_XBOX_CLASSIC_GEMS;
    preset = controller_xbox_preset(style);
    for (pair = 0; pair < (int)NUMBEROF(pairs); pair++)
    {
        for (button = 0; button < 2; button++)
        {
            row = named(list, pairs[pair][button], 0);
            if (!row) continue;
            row->visible = pair == preset;
            if (!changed || !row->visible) continue;
            spinner = row->child ? row->child->next : NULL;
            setting = spinner ? pc_menu_setting_get(spinner->definition_tag_index) : NULL;
            if (setting) setting_default_show(spinner, setting);
        }
    }
    row = named(list, "op_keyboard_glyphs", 0);
    if (row) row->visible = detect && keyboard_prompt_active(port);
    spinner = named(list, "menu_button_glyphs_spinner", 0);
    setting = spinner ? pc_menu_setting_get(spinner->definition_tag_index) : NULL;
    index = spinner ? spinner->parameters.list.selected_index : -1;
    menu_style = (detect ? device.family : controller_button_style_family(style)) == CONTROLLER_XBOX &&
        setting && index >= 0 &&
        index < setting->value_count && !strcmp(setting->values[index], "true");
    row = named(list, "op_menu_glyph_style", 0);
    if (row) row->visible = menu_style;
    row = named(list, "op_controller_navigation", 0);
    if (row) row->visible = !detect || keyboard_prompt_pad_connected(port);
    dualsense = dualsense_connected();
    row = named(list, "op_adaptive_triggers", 0);
    if (row) row->visible = dualsense;
    row = named(list, "op_trigger_strength", 0);
    if (row) row->visible = dualsense;
    row = named(list, "op_lightbar", 0);
    if (row) row->visible = dualsense;
    if (list->focused_child && !list->focused_child->visible)
        list->focused_child = shown;
    top = automatic->parent->vertical_offset;
    for (selected = 0, child = list->child; child; child = child->next, selected++)
    {
        if (child->visible && child->name && !strncmp(child->name, "op_", 3))
        {
            child->vertical_offset = top;
            /* (leave space for help when another player has a DualSense) */
            top += dualsense && menu_style ? 28 : 30;
        }
        if (child == list->focused_child) list->parameters.list.selected_index = selected;
    }
    label = shown->child;
    if (label && family < 4)
    {
        usnprintf(caption, NUMBEROF(caption), L"BUTTON STYLE (P%d):", port + 1);
        text_set(label, caption);
    }
}
