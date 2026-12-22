/*
MENU_MODS.H

The PC main menu's Installed Mods and Community Maps tabs.
*/

#ifndef MENU_MODS_H
#define MENU_MODS_H

#include "math/integer_math.h"

struct widget_instance;

boolean pc_menu_mods_active(struct widget_instance *screen);
void menu_mods_reset(void);
boolean menu_mods_community(void);
boolean menu_mods_button(short button);
void menu_mods_draw(struct widget_instance *list, point2d offset, short port);

#endif
