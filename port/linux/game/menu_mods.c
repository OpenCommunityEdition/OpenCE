/*
MENU_MODS.C

The Mods screen keeps the list and its pending edits for both tabs.
Closing the list reverts changes that the player has not saved.
*/

#include "cseries.h"
#include "menu_mods.h"
#include "menu_button_glyphs.h"
#include "menu_map_selection.h"
#include "menu_map_vote.h"
#include "input/input.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"

static wchar_t const *const categories[] = { L"ALL MAPS", L"MULTIPLAYER", L"CAMPAIGN" };

static struct
{
	boolean community;
	short category;
} mods_menu;

void menu_mods_reset(void)
{
	mods_menu.community = FALSE;
	mods_menu.category = 0;
}

boolean menu_mods_community(void)
{
	return mods_menu.community;
}

boolean menu_mods_button(short button)
{
	if (button == _gamepad_analog_button_white || button == _gamepad_analog_button_black)
	{
		mods_menu.community = !mods_menu.community;
		return TRUE;
	}
	if (!mods_menu.community)
		return FALSE;

	switch (button)
	{
	case _gamepad_analog_button_b:
	case _gamepad_binary_button_back:
		mods_menu.community = FALSE;
		break;
	case _gamepad_analog_button_left_trigger:
		mods_menu.category = (mods_menu.category + NUMBEROF(categories) - 1) % NUMBEROF(categories);
		break;
	case _gamepad_analog_button_right_trigger:
		mods_menu.category = (mods_menu.category + 1) % NUMBEROF(categories);
		break;
	}
	/* (the focused mod row or footer still owns its place behind this tab) */
	return TRUE;
}

static void mods_tabs(struct widget_instance *list, point2d offset, short port, boolean category)
{
	static wchar_t const *const tabs[] = { L"INSTALLED MODS", L"COMMUNITY MAPS" };
	static short const header[] = { 281, 313, 457, 607, 639 };
	static short const filters[] = { 0, 32, 132, 238, 341, 373 };
	static short const xbox_header[] = { 230, 262, 400, 548, 580 };
	static short const xbox_filters[] = { 56, 88, 158, 253, 324, 356 };
	short const *edges = category ? filters : header;
	short count = category ? NUMBEROF(categories) : NUMBEROF(tabs);
	short selected = category ? mods_menu.category : mods_menu.community;
	short top = category ? 75 : 38;
	real scale = 0.75f;
	short i;

	if (menu_xbox_selection())
	{
		/* (the categories sit below the Xbox action row) */
		edges = category ? xbox_filters : xbox_header;
		top = category ? 448 : 40;
		if (category)
			scale = 0.66f;
	}
	for (i = -1; i <= count; i++)
	{
		rectangle2d box;
		boolean right = i == count;
		short button;

		set_rectangle2d(&box, edges[i + 1], top, edges[i + 2], top + 28);
		offset_rectangle2d(&box, offset.x, offset.y);
		if (i < 0 || right)
		{
			short x = (box.x0 + box.x1) / 2;
			rectangle2d glyph;

			set_rectangle2d(&glyph, x - 12, box.y0 + 6, x + 12, box.y1 - 6);
			menu_button_glyph_tab(category, right, port, &glyph);
		}
		else
		{
			menu_panel_name(&box, category ? categories[i] : tabs[i], MENU_PANEL_CENTER,
				scale, 0xFF7EBCF0, TRUE, i == selected);
			if (i == selected)
				continue;
			/* (the other two categories are one step in either direction) */
			right = i == (selected + 1) % count;
		}
		if (category)
			button = right ? _gamepad_analog_button_right_trigger : _gamepad_analog_button_left_trigger;
		else
			button = right ? _gamepad_analog_button_black : _gamepad_analog_button_white;
		ui_widget_port_button_target(list, &box, button);
	}
}

void menu_mods_draw(struct widget_instance *list, point2d offset, short port)
{
	rectangle2d box;

	mods_tabs(list, offset, port, FALSE);
	if (!mods_menu.community)
		return;

	mods_tabs(list, offset, port, TRUE);
	set_rectangle2d(&box, 40, 216, 600, 252);
	offset_rectangle2d(&box, offset.x, offset.y);
	menu_panel_name(&box, L"No community maps available", MENU_PANEL_CENTER, 1.0f, 0xFF2896FF, FALSE, FALSE);

	set_rectangle2d(&box, 510, 415, 638, 439);
	if (menu_xbox_selection())
		offset_rectangle2d(&box, -54, 0);
	offset_rectangle2d(&box, offset.x, offset.y);
	ui_widget_port_button_target(list, &box, _gamepad_analog_button_b);
	if ((!menu_xbox_prompts() && !menu_controller_navigation(port)) ||
		!menu_controller_caption(box, _gamepad_analog_button_b, port, L"BACK", FALSE, 1.0f))
	{
		struct bitmap_data *bitmap = menu_panel_bitmap("pc\\bitmaps\\text_button_background", 0);
		rectangle2d source;

		set_rectangle2d(&source, 0, 0, 128, 24);
		if (bitmap)
			draw_bitmap_in_rect(bitmap, &box, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
		box.y1 -= 2;
		menu_panel_text(&box, L"BACK", FALSE, TRUE, 1.0f, 0xFFD4D4D4);
	}
}
