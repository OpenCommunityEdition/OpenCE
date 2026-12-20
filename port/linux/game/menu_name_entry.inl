/*
MENU_NAME_ENTRY.INL

The PC menu keyboard. Its key codes, layout, text and validation
belong to virtual_keyboard.c, which includes this file.
*/

#include "menu_button_glyphs.h"
#include "menu_map_vote.h"
#include "cutscene/cinematics.h"

#define NAME_ENTRY_HEADER "pc\\main_menu\\header_enter_name"

static boolean name_entry_active(void)
{
	/* (all captions share the same PC keyboard) */
	return tag_loaded(BITMAP_GROUP_TAG, NAME_ENTRY_HEADER) != NONE;
}

/* wide keys occupy several cells but have one target each */
static short name_entry_targets(rectangle2d *keys, short port)
{
	short row, column, count = NUMBER_OF_VIRTUAL_KEYS;

	for (row = 0; row < VIRTUAL_KEYBOARD_ROW_COUNT; row++)
	{
		short top = 180 + 40 * row;

		for (column = 0; column < VIRTUAL_KEYBOARD_COLUMN_COUNT; column++)
		{
			short key = virtual_keyboard_layout_table[row][column];
			short left = column ? 178 + (column - 1) * 39 : 71;

			while (column + 1 < VIRTUAL_KEYBOARD_COLUMN_COUNT && virtual_keyboard_layout_table[row][column + 1] == key)
				column++;
			set_rectangle2d(&keys[key], left, top, column ? 176 + column * 39 : 172, top + 37);
		}
	}
	if (port != NONE)
	{
		set_rectangle2d(&keys[count++], 0, 410, 130, 444);
		set_rectangle2d(&keys[count++], 130, 410, 260, 444);
		set_rectangle2d(&keys[count++], 510, 410, 640, 444);
		set_rectangle2d(&keys[count++], 380, 410, 510, 444);
	}
	else
	{
		/* (the same button size as the profile manager) */
		set_rectangle2d(&keys[count++], 510, 415, 638, 439);
		set_rectangle2d(&keys[count++], 380, 415, 508, 439);
	}
	/* (Back comes first on Xbox but virtual_keyboard_click still
	uses the original button indices) */
	if (menu_xbox_prompts())
	{
		rectangle2d back = keys[count - 2];

		keys[count - 2] = keys[count - 1];
		keys[count - 1] = back;
	}
	return count;
}

static void name_entry_field(void)
{
	rectangle2d field, measure, cursor, text;
	real_rectangle2d ink;
	wchar_t const *name = virtual_keyboard_globals.text_buffer;
	real scale = 1.28f;

	set_rectangle2d(&field, 60, 115, 580, 159);
	menu_panel_draw(&field);
	text_filter_suspend();
	menu_panel_name(&field, name, MENU_PANEL_CENTER, scale, 0xFFFFFFFF, TRUE, TRUE);
	if (!virtual_keyboard_globals.first_key_replaces_buffer && (system_milliseconds() / 500) % 2 == 0)
	{
		long font = tag_loaded('font', "ui\\large_ui");
		if (font != NONE)
		{
			long saved = draw_string_get_font();
			wchar_t prefix[MAXIMUM_VIRTUAL_KEYBOARD_SAVED_TEXT_LENGTH];
			short length = (short)MIN(virtual_keyboard_globals.cursor - name, MAXIMUM_VIRTUAL_KEYBOARD_SAVED_TEXT_LENGTH - 1);
			short x;

			/* (spaces advance the caret even though only the ink is centred) */
			ustrncpy(prefix, name, length);
			prefix[length] = 0;
			draw_string_set_font(font);
			set_rectangle2d(&measure, 0, 0, 4096, 1024);
			rasterizer_unicode_string_ink_bounds(&measure, name, &ink);
			draw_unicode_string_compute_bounds(&measure, prefix, &text, &cursor);
			x = (short)(320.5f + (cursor.x0 - (ink.x0 + ink.x1) * 0.5f) * scale);
			set_rectangle2d(&cursor, x, 125, x + 1, 149);
			draw_gradient_quad(&cursor, 0xFFA4DCFF, 0xFFA4DCFF, TRUE);
			if (saved != NONE)
				draw_string_set_font(saved);
		}
	}
	text_filter_resume();
}

static void name_entry_draw(void)
{
	static wchar_t const *const actions[] = { L"BACKSPACE", L"SHIFT", L"BACK", L"SELECT" };
	static short const buttons[] = { _gamepad_analog_button_x, _gamepad_analog_button_y,
		_gamepad_analog_button_b, _gamepad_analog_button_a };
	short selected = virtual_keyboard_layout_table[virtual_keyboard_globals.row][virtual_keyboard_globals.column];
	short port = menu_join_controller(0);
	rectangle2d keys[NUMBER_OF_VIRTUAL_KEYS + 4], box, source;
	short count = name_entry_targets(keys, port);
	short extra = (short)halo_screen_ui_offset_current();
	long strings = virtual_keyboard_globals.keyboard->special_key_labels_string_list_tag.index;
	struct bitmap_data *bitmap;
	short i;

	bitmap = menu_panel_bitmap("pc\\bitmaps\\gradient", 0);
	set_rectangle2d(&box, -extra, 0, 640 + extra, 480);
	set_rectangle2d(&source, 0, 0, 4, 480);
	if (bitmap)
		draw_bitmap_in_rect(bitmap, &box, &source, NULL, 0xFFFFFFFF, NULL, FALSE);
	bitmap = menu_panel_bitmap(NAME_ENTRY_HEADER, 0);
	set_rectangle2d(&box, 35, 11, 640, 70);
	set_rectangle2d(&source, 0, 0, 512, 59);
	if (bitmap)
		draw_bitmap_in_rect(bitmap, &box, &source, NULL, 0xFFFFFFFF, NULL, FALSE);

	set_rectangle2d(&box, 60, 70, 580, 115);
	menu_panel_label(&box, unicode_string_list_get_string(strings, virtual_keyboard_globals.caption_index),
		TRUE, MENU_PANEL_CENTER, 0.96f, 0xFFD6EAFF);
	name_entry_field();
	set_rectangle2d(&box, 60, 170, 580, 390);
	menu_panel_draw(&box);
	set_rectangle2d(&box, 73, 338, 567, 339);
	draw_gradient_quad(&box, 0x903775AC, 0x903775AC, TRUE);
	for (i = 0; i < 4; i++)
	{
		set_rectangle2d(&box, 175, 186 + i * 40, 176, 211 + i * 40);
		draw_gradient_quad(&box, 0x903775AC, 0x903775AC, TRUE);
	}

	for (i = 0; i < NUMBER_OF_VIRTUAL_KEYS; i++)
	{
		wchar_t character[2] = {0};
		wchar_t const *label;
		boolean letter = i < NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS;
		boolean sticky = (i == _vkey_shift && virtual_keyboard_globals.shift_active) ||
			(i == _vkey_caps && virtual_keyboard_globals.caps_active) ||
			(i == _vkey_symbols && virtual_keyboard_globals.symbols_active);
		boolean bumper = port != NONE && (i == _vkey_left || i == _vkey_right);
		short bumper_x;

		box = keys[i];
		bumper_x = (box.x0 + box.x1) / 2 + (i == _vkey_left ? -8 : 8);
		if (selected == i)
		{
			rectangle2d outline = box;

			inset_rectangle2d(&outline, 2, 2);
			if (bumper)
				set_rectangle2d(&outline, bumper_x - 17, outline.y0, bumper_x + 17, outline.y1);
			menu_panel_draw(&outline);
			bitmap = menu_panel_bitmap("pc\\lobby\\highlight", 0);
			if (bitmap)
				draw_bitmap_in_rect(bitmap, &outline, NULL, NULL, 0x80359EFF, NULL, TRUE);
		}
		if (bumper)
		{
			menu_controller_page_glyph(FALSE, i == _vkey_right, port, bumper_x, (box.y0 + box.y1) / 2, 0xFFFFFFFF);
			continue;
		}
		if (letter)
		{
			character[0] = virtual_keyboard_get_character(i);
			label = character;
		}
		else
			label = unicode_string_list_get_string(strings, i - NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS);
		menu_panel_name(&box, label, MENU_PANEL_CENTER, letter ? 1.10f : 0.92f,
			letter ? 0xFF62BAFF : 0xFFC3E5FF, FALSE, selected == i || sticky);
	}
	if (port != NONE)
	{
		set_rectangle2d(&box, keys[_vkey_left].x1 - 21, keys[_vkey_left].y0,
			keys[_vkey_right].x0 + 21, keys[_vkey_right].y1);
		menu_panel_text(&box, L"Cursor", TRUE, TRUE, 0.77f, 0xFFC3E5FF);
		for (i = 0; i < 4; i++)
			menu_controller_caption(keys[NUMBER_OF_VIRTUAL_KEYS + i], buttons[i], port, actions[i], FALSE, 1.0f);
	}
	else
	{
		bitmap = menu_panel_bitmap("pc\\bitmaps\\text_button_background", 0);
		set_rectangle2d(&source, 0, 0, 128, 24);
		for (i = 0; i < 2; i++)
		{
			box = keys[count - 2 + i];
			if (menu_xbox_prompts() && menu_controller_caption(box, buttons[i + 2], 0,
				i ? L"DONE" : L"BACK", FALSE, 1.0f))
				continue;
			if (bitmap)
				draw_bitmap_in_rect(bitmap, &box, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
			box.y1 -= 2;
			menu_panel_text(&box, i ? L"DONE" : L"BACK", FALSE, TRUE, 1.0f, 0xFFD4D4D4);
		}
	}
}
