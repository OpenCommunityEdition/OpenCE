/*
MENU_COMMUNITY_MAPS.H

The second tab of the PC Mods menu.
*/

#ifndef MENU_COMMUNITY_MAPS_H
#define MENU_COMMUNITY_MAPS_H

#include "math/integer_math.h"

struct widget_instance;

void menu_community_open(void);
void menu_community_reset(void);
void menu_community_query(char const *text);
boolean menu_community_dialog(void);
short menu_community_category(void);
boolean menu_community_button(short button);
boolean menu_community_click(short x, short y);
boolean menu_community_scroll(short steps);
void menu_community_join_draw(struct widget_instance *widget, point2d offset, short port);
void menu_community_draw(struct widget_instance *list, point2d offset, short port);

#endif
