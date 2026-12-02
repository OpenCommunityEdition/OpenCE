/*
MENU_SWITCH.H

The main menu's switch between the Xbox's menus and the PC version's
(display.menus: menu_switch.c).
*/

#ifndef __MENU_SWITCH_H
#define __MENU_SWITCH_H

/* (menu_tags.c, as ui.map's tags load) the menus ui.map is loaded with:
the PC version's or the Xbox's */
void menu_switch_ui_loaded(boolean pc_menus);

/* (ui_widget.c's process_ui_widgets, at the main menu) the screen that has
the focus: TRUE once ui.map is to be loaded again with the other menus,
because display.menus has changed or Y was pressed on the Xbox's main menu */
boolean menu_switch_update(long definition_tag_index);

/* (render_ui_widgets, at the main menu) the Xbox's main menu's line that
names the way to the PC version's menus, for its first five seconds */
void menu_switch_render(long definition_tag_index);

/* (ui_widgets_process_mouse) a click or tap, with the screen the pointer
drives: TRUE if it was on that line, which took it */
boolean menu_switch_click(long definition_tag_index, short x, short y);

#endif
