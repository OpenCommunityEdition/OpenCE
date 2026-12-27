/* port: a Custom Edition map's mouse screen is Halo PC's own: created 121, OK 122, Defaults 133. Its
spinners' ten steps are these sensitivities (the port's own list has more) */
#define MOUSE_STEPS 10
static double const mouse_step_values[MOUSE_STEPS] = { 0.25, 0.4, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 2.5, 3.0 };

static struct
{
	short horizontal;
	short vertical;
	short invert;
} mouse_loaded;

static short mouse_step_nearest(double value)
{
	short index, best = 0;
	double best_gap = 1000.0;

	for (index = 0; index < MOUSE_STEPS; index++)
	{
		double gap = mouse_step_values[index] > value ? mouse_step_values[index] - value :
			value - mouse_step_values[index];

		if (gap < best_gap)
		{
			best_gap = gap;
			best = index;
		}
	}
	return best;
}

/* a list receives its created event before it has been linked to its screen */
static struct widget_instance *settings_list(struct widget_instance *widget, char const *screen_name,
	char const *list_name)
{
	struct widget_instance *screen;

	if (!strcmp(widget->name, list_name))
		return widget;
	screen = screen_of(widget);
	return !strcmp(screen->name, screen_name) ? named(screen, list_name, 0) : NULL;
}

static struct widget_instance *settings_button_bar(struct widget_instance *list,
	struct widget_instance const *source, char const *name)
{
	struct widget_instance *bar = named(list, name, 0);

	/* (named searches descendants, but staged rows must be siblings of the button bar) */
	return source && source->parent == list && bar && bar->parent == list && bar->previous ? bar : NULL;
}

static void settings_focus_row(struct widget_instance *list, short focus)
{
	struct widget_instance *row = list->child;
	short index;

	for (index = 0; row && row->next && index < focus; index++)
		row = row->next;
	list->focused_child = row;
	list->parameters.list.selected_index = index;
}

/* new rows are staged between the old page and its button bar so a failed allocation
leaves the page and its focus intact */
static void settings_discard_rows(struct widget_instance *list, struct widget_instance *last_old,
	struct widget_instance *bar)
{
	struct widget_instance *row;

	while ((row = last_old ? last_old->next : list->child) != bar)
		ui_widget_delete(row);
}

static void settings_replace_rows(struct widget_instance *list, struct widget_instance *last_old,
	short focus, boolean keep_non_options)
{
	struct widget_instance *first_new = last_old->next;
	struct widget_instance *row = list->child;

	while (row != first_new)
	{
		struct widget_instance *next = row->next;

		/* (the audio menu keeps the map's controls outside its option rows) */
		if (!keep_non_options || strncmp(row->name, "op_", 3) == 0)
			ui_widget_delete(row);
		row = next;
	}
	settings_focus_row(list, focus);
}

extern struct widget_instance *ui_widget_port_inject_row(struct widget_instance *source,
	struct widget_instance *before, short vertical_offset, wchar_t const *label, wchar_t const *description,
	wchar_t const *const *values, short value_count);

/* port: the invert row has the two choices the mouse toggles need, the
horizontal row enough room for the cursor sizes */
static char const *const mouse_toggles[] = { "input.mouse_aim_assist", "display.direct_camera" };
static wchar_t const *const mouse_cursor_names[5] = { L"OFF", L"SMALL", L"MEDIUM", L"LARGE", L"EXTRA LARGE" };
static char const *const mouse_cursor_values[5] = { "off", "small", "medium", "large", "extra_large" };

static struct
{
	short toggles[NUMBEROF(mouse_toggles)];
	short cursor;
} mouse_extra_loaded;

static struct widget_instance *row_spinner(struct widget_instance *row)
{
	struct widget_instance *child;

	for (child = row ? row->child : NULL; child && child->type != 2; child = child->next)
		;
	return child;
}

static void mouse_inject(struct widget_instance *list)
{
	struct widget_instance *invert = named(list, "op_invert_vertical", 0);
	struct widget_instance *horizontal = named(list, "op_horizontal_sensitivity", 0);
	struct widget_instance *bar = named(list, "mouse_button_bar", 0);
	struct widget_instance *last_old;

	if (!invert || invert->parent != list || !horizontal || horizontal->parent != list ||
		!bar || bar->parent != list || named(list, "op_invert_vertical", 1))
		return;
	last_old = bar->previous;
	if (!ui_widget_port_inject_row(invert, bar, (short)(invert->vertical_offset + 30), L"AIM ASSIST:",
		L"Slow and drag the view along with a target\r\nwhile aiming with the mouse.", NULL, 0))
		goto failed;
	if (!ui_widget_port_inject_row(invert, bar, (short)(invert->vertical_offset + 60), L"INSTANT AIM:",
		L"Turn the view as soon as the mouse moves,\r\nup to two ticks earlier.", NULL, 0))
		goto failed;
	if (!ui_widget_port_inject_row(horizontal, bar, (short)(invert->vertical_offset + 90), L"MENU CURSOR:",
		L"The menus' blue arrow for the mouse, and its\r\nsize. Off shows the system's pointer.",
		mouse_cursor_names, 5))
		goto failed;
	return;

failed:
	settings_discard_rows(list, last_old, bar);
}

static void mouse_extra_show(struct widget_instance *list, boolean defaults)
{
	struct widget_instance *spinner;
	char text[64];
	short cursor = 0, index;

	for (index = 0; index < NUMBEROF(mouse_toggles); index++)
	{
		short value = setting_text(mouse_toggles[index], text, sizeof(text), defaults) && !strcmp(text, "true");

		spinner = row_spinner(named(list, "op_invert_vertical", index + 1));
		if (spinner)
			spinner->parameters.list.selected_index = value;
		if (!defaults)
			mouse_extra_loaded.toggles[index] = value;
	}
	if (setting_text("display.menu_cursor", text, sizeof(text), defaults))
	{
		for (index = 0; index < 5; index++)
		{
			if (!strcmp(text, mouse_cursor_values[index]))
				cursor = index;
		}
	}
	spinner = row_spinner(named(list, "op_horizontal_sensitivity", 1));
	if (spinner)
		spinner->parameters.list.selected_index = cursor;
	if (!defaults)
		mouse_extra_loaded.cursor = cursor;
}

static void mouse_extra_save(struct widget_instance *list)
{
	struct widget_instance *spinner;
	short cursor, index;

	for (index = 0; index < NUMBEROF(mouse_toggles); index++)
	{
		spinner = row_spinner(named(list, "op_invert_vertical", index + 1));
		if (spinner && spinner->parameters.list.selected_index != mouse_extra_loaded.toggles[index])
		{
			mouse_extra_loaded.toggles[index] = spinner->parameters.list.selected_index;
			setting_write(mouse_toggles[index], mouse_extra_loaded.toggles[index] ? "true" : "false");
		}
	}
	spinner = row_spinner(named(list, "op_horizontal_sensitivity", 1));
	if (spinner)
	{
		cursor = (short)PIN(spinner->parameters.list.selected_index, 0, 4);
		if (cursor != mouse_extra_loaded.cursor)
		{
			mouse_extra_loaded.cursor = cursor;
			setting_write("display.menu_cursor", mouse_cursor_values[cursor]);
			platform_display_apply();
		}
	}
}

static void mouse_show(struct widget_instance *list, boolean defaults)
{
	struct widget_instance *spinner;
	char text[64];
	double horizontal = 1.0, vertical = 0.0;
	short horizontal_step, vertical_step, invert = 0;

	if (setting_text("input.mouse_sensitivity", text, sizeof(text), defaults))
		horizontal = atof(text);
	if (setting_text("input.mouse_vertical_sensitivity", text, sizeof(text), defaults))
		vertical = atof(text);
	if (setting_text("input.invert_mouse", text, sizeof(text), defaults))
		invert = !strcmp(text, "true") ? 1 : 0;
	mouse_extra_show(list, defaults);
	horizontal_step = mouse_step_nearest(horizontal);
	vertical_step = vertical > 0.0 ? mouse_step_nearest(vertical) : horizontal_step;
	if ((spinner = named(list, "effects_volume_spinner", 0)) != NULL)
		spinner->parameters.list.selected_index = horizontal_step;
	if ((spinner = named(list, "vertical_sensitivity_spinner", 0)) != NULL)
		spinner->parameters.list.selected_index = vertical_step;
	if ((spinner = named(list, "invert_vertical_spinner", 0)) != NULL)
		spinner->parameters.list.selected_index = invert;
	if (!defaults)
	{
		mouse_loaded.horizontal = horizontal_step;
		mouse_loaded.vertical = vertical_step;
		mouse_loaded.invert = invert;
	}
}

static void mouse_save(struct widget_instance *list)
{
	struct widget_instance *horizontal = named(list, "effects_volume_spinner", 0);
	struct widget_instance *vertical = named(list, "vertical_sensitivity_spinner", 0);
	struct widget_instance *invert = named(list, "invert_vertical_spinner", 0);
	short horizontal_step, vertical_step;
	char text[32];

	if (!horizontal || !vertical || !invert)
		return;
	horizontal_step = (short)PIN(horizontal->parameters.list.selected_index, 0, MOUSE_STEPS - 1);
	vertical_step = (short)PIN(vertical->parameters.list.selected_index, 0, MOUSE_STEPS - 1);
	if (horizontal_step != mouse_loaded.horizontal)
	{
		snprintf(text, sizeof(text), "%g", mouse_step_values[horizontal_step]);
		setting_write("input.mouse_sensitivity", text);
	}
	if (vertical_step != mouse_loaded.vertical)
	{
		/* (the same as horizontal: 0, which the port reads as "same") */
		snprintf(text, sizeof(text), "%g", mouse_step_values[vertical_step]);
		setting_write("input.mouse_vertical_sensitivity", text);
	}
	if (invert->parameters.list.selected_index != mouse_loaded.invert)
		setting_write("input.invert_mouse", invert->parameters.list.selected_index ? "true" : "false");
	mouse_loaded.horizontal = horizontal_step;
	mouse_loaded.vertical = vertical_step;
	mouse_loaded.invert = invert->parameters.list.selected_index;
	mouse_extra_save(list);
}

/* NONE if the function is not this screen's, else its result */
short pc_menu_mouse_function(struct widget_instance *widget, word function)
{
	struct widget_instance *list = settings_list(widget, "mouse_settings_screen", "mouse_options_menu");

	if (!list)
		return NONE;
	if (function == _halo_pc_function_mouse_init)
	{
		mouse_inject(list);
		mouse_show(list, FALSE);
	}
	else if (function == _halo_pc_function_mouse_ok)
		mouse_save(list);
	else if (function == _halo_pc_function_mouse_defaults)
		mouse_show(list, TRUE);
	else
		return NONE;
	return TRUE;
}

/* port: a Custom Edition map's audio screen is Halo PC's own: created 123, OK 124, Defaults 134. As the video
screen's, its rows are rebuilt as copies of the volume row (the map's own rows are deleted), on two pages: the
main one, and Sound Processing, opened from an entry row at the end of the main page. */
int platform_audio_devices(int recording, char (*names)[128], int maximum);

#define AUDIO_MAX 16
/* the distance between rows (a guess: nine rows must fit above the description) */
#define AUDIO_ROW_PITCH 28

enum
{
	A_OUTPUT, A_INPUT, A_MASTER, A_MUSIC, A_EFFECTS, A_SOUND, A_VOICE_CHAT, A_VOICE_VOLUME,
	A_REVERB, A_HRTF, A_RESAMPLER, A_DOPPLER,
	AUDIO_CHOICES
};

struct settings_row
{
	char const *key;
	wchar_t const *label;
	wchar_t const *help;
	short page;
};

static struct settings_row const audio_rows[AUDIO_CHOICES] =
{
	{ "audio.output_device", L"OUTPUT DEVICE:",
		L"Where the game's sound and voices play.\r\nDefault uses your system's output device.", 0 },
	{ "audio.input_device", L"INPUT DEVICE:",
		L"The microphone voice chat listens to.\r\nDefault uses your system's microphone.", 0 },
	{ "audio.volume", L"MASTER VOLUME:", L"The volume of everything.", 0 },
	{ "audio.music_volume", L"MUSIC VOLUME:", L"The music's volume.", 0 },
	{ "audio.effects_volume", L"EFFECTS VOLUME:", L"The volume of every other sound: effects and\r\nspeech.", 0 },
	{ "audio.enabled", L"SOUND:", L"Play sound at all; from the next time the\r\ngame starts.", 0 },
	{ "audio.voice_chat", L"VOICE CHAT:",
		L"Talk in network games: while push to talk is\r\nheld, whenever you speak, or never.", 0 },
	{ "audio.voice_volume", L"VOICE VOLUME:", L"The other players' voices.", 0 },
	{ "audio.reverb", L"REVERB:",
		L"Echo sounds as the place you are in does, and\r\nmuffle those behind walls, as the Xbox did.", 1 },
	{ "audio.hrtf", L"3D HRTF:",
		L"Xbox-style directional sound for headphones\r\nand speakers. On by default.", 1 },
	{ "audio.resampler", L"RESAMPLER:",
		L"Xbox models the original sound. Sinc reduces\r\naliasing; linear gives a brighter sound.", 1 },
	{ "audio.stereo_doppler", L"STEREO DOPPLER:",
		L"Shift stereo sounds' pitch as they come and go,\r\nas 3D sounds' is. The Xbox played them flat.", 1 },
};

static wchar_t const *const audio_entry_label = L"SOUND PROCESSING:";
static wchar_t const *const audio_entry_help =
	L"Directional sound, reverb and how sounds are\r\nconverted to the output's rate. Step it to open.";
static wchar_t const *const settings_open_names[2] = { L"OPEN", L"OPEN" };

static wchar_t const *const settings_off_on_names[2] = { L"OFF", L"ON" };
static char const *const settings_off_on_values[2] = { "false", "true" };
static wchar_t const *const audio_voice_names[3] = { L"PUSH TO TALK", L"OPEN MIC", L"OFF" };
static char const *const audio_voice_values[3] = { "push_to_talk", "open_mic", "off" };
static wchar_t const *const audio_resampler_names[3] = { L"SINC", L"LINEAR", L"XBOX" };
static char const *const audio_resampler_values[3] = { "sinc", "linear", "xbox" };
static wchar_t const *const audio_volume_names[11] =
	{ L"0", L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"10" };
static char const *const audio_volume_values[11] =
	{ "0", "0.1", "0.2", "0.3", "0.4", "0.5", "0.6", "0.7", "0.8", "0.9", "1" };

/* the output and input devices SDL finds, after the system default */
static char audio_device_real[2][AUDIO_MAX][128];
static wchar_t audio_device_shown[2][AUDIO_MAX][32];

struct audio_choice
{
	wchar_t const *shown[AUDIO_MAX];
	char const *real[AUDIO_MAX];
	short count;
	short loaded;
	short value;
};

static struct audio_choice audio_choices[AUDIO_CHOICES];
/* the row the injected rows are copies of, kept: the map's own rows are deleted when the first page is built */
static struct widget_instance audio_template;
static struct widget_instance *ce_audio_list;
static short audio_page;
static struct widget_instance *audio_entry;

static void audio_device_read(struct audio_choice *choice, short recording)
{
	int added;
	short index, at;

	choice->real[0] = "default";
	choice->shown[0] = L"DEFAULT";
	added = platform_audio_devices(recording, audio_device_real[recording] + 1, AUDIO_MAX - 1);
	added = PIN(added, 0, AUDIO_MAX - 1);
	choice->count = (short)(added + 1);
	for (index = 1; index <= added; index++)
	{
		char const *name = audio_device_real[recording][index];

		for (at = 0; name[at] && at < 30; at++)
		{
			char character = name[at];

			audio_device_shown[recording][index][at] = (wchar_t)(unsigned char)(character >= 'a' &&
				character <= 'z' ? character - 'a' + 'A' : character);
		}
		audio_device_shown[recording][index][at] = 0;
		if (strlen(name) > 18)
			ustrncpy(audio_device_shown[recording][index] + 15, L"...", 4);
		choice->shown[index] = audio_device_shown[recording][index];
		choice->real[index] = name;
	}
}

static void audio_choice_set(struct audio_choice *choice, wchar_t const *const *shown, char const *const *real,
	short count)
{
	short index;

	for (index = 0; index < count && index < AUDIO_MAX; index++)
	{
		choice->shown[index] = shown[index];
		choice->real[index] = real[index];
	}
	choice->count = index;
}

static void audio_choices_read(void)
{
	memset(audio_choices, 0, sizeof(audio_choices));
	audio_device_read(&audio_choices[A_OUTPUT], FALSE);
	audio_device_read(&audio_choices[A_INPUT], TRUE);
	audio_choice_set(&audio_choices[A_MASTER], audio_volume_names, audio_volume_values, 11);
	audio_choice_set(&audio_choices[A_MUSIC], audio_volume_names, audio_volume_values, 11);
	audio_choice_set(&audio_choices[A_EFFECTS], audio_volume_names, audio_volume_values, 11);
	audio_choice_set(&audio_choices[A_VOICE_VOLUME], audio_volume_names, audio_volume_values, 11);
	audio_choice_set(&audio_choices[A_SOUND], settings_off_on_names, settings_off_on_values, 2);
	audio_choice_set(&audio_choices[A_VOICE_CHAT], audio_voice_names, audio_voice_values, 3);
	audio_choice_set(&audio_choices[A_REVERB], settings_off_on_names, settings_off_on_values, 2);
	audio_choice_set(&audio_choices[A_HRTF], settings_off_on_names, settings_off_on_values, 2);
	audio_choice_set(&audio_choices[A_RESAMPLER], audio_resampler_names, audio_resampler_values, 3);
	audio_choice_set(&audio_choices[A_DOPPLER], settings_off_on_names, settings_off_on_values, 2);
}

static short settings_rows_on_page(struct settings_row const *rows, short count, short page)
{
	short index, matches = 0;

	for (index = 0; index < count; index++)
	{
		if (rows[index].page == page)
			matches++;
	}
	return matches;
}

/* the spinner of a choice on the page shown, else NULL */
static struct widget_instance *audio_choice_spinner(struct widget_instance *list, short choice)
{
	if (audio_rows[choice].page != audio_page)
		return NULL;
	return row_spinner(named(list, "op_master_volume", settings_rows_on_page(audio_rows, choice, audio_page)));
}

/* the values the settings have (or, with defaults, their defaults) */
static void audio_values_read(boolean defaults)
{
	short choice, index;

	for (choice = 0; choice < AUDIO_CHOICES; choice++)
	{
		char text[128];
		short found = 0;

		if (setting_text(audio_rows[choice].key, text, sizeof(text), defaults))
		{
			for (index = 0; index < audio_choices[choice].count; index++)
			{
				double first, second;

				if (!strcmp(text, audio_choices[choice].real[index]) ||
					(text_is_number(text, &first) && text_is_number(audio_choices[choice].real[index], &second) &&
					first == second))
				{
					found = index;
				}
			}
		}
		audio_choices[choice].value = found;
		if (!defaults)
			audio_choices[choice].loaded = found;
	}
}

/* the spinners of the page shown set to the values held */
static void audio_apply(struct widget_instance *list)
{
	short choice;

	for (choice = 0; choice < AUDIO_CHOICES; choice++)
	{
		struct widget_instance *spinner = audio_choice_spinner(list, choice);

		if (spinner)
			spinner->parameters.list.selected_index = audio_choices[choice].value;
	}
}

/* the values the spinners of the page shown have, held (before the page changes, or OK) */
static void audio_capture(struct widget_instance *list)
{
	short choice;

	for (choice = 0; choice < AUDIO_CHOICES; choice++)
	{
		struct widget_instance *spinner = audio_choice_spinner(list, choice);

		if (spinner && audio_choices[choice].count)
			audio_choices[choice].value = (short)PIN(spinner->parameters.list.selected_index, 0,
				audio_choices[choice].count - 1);
	}
}

/* the rows of a page made (those there deleted), the focus on its row `focus` */
static boolean audio_build(struct widget_instance *list, short page, short focus)
{
	struct widget_instance *bar = settings_button_bar(list, &audio_template, "audio_button_bar");
	struct widget_instance *row, *last_old;
	struct widget_instance *entry = NULL;
	short choice, nth = 0;

	if (!bar)
		return FALSE;
	last_old = bar->previous;
	for (choice = 0; choice < AUDIO_CHOICES; choice++)
	{
		if (audio_rows[choice].page != page)
			continue;
		row = ui_widget_port_inject_row(&audio_template, bar, (short)(73 + AUDIO_ROW_PITCH * nth),
			audio_rows[choice].label, audio_rows[choice].help, audio_choices[choice].shown,
			audio_choices[choice].count);
		if (!row)
			goto failed;
		nth++;
	}
	if (page == 0)
	{
		row = ui_widget_port_inject_row(&audio_template, bar, (short)(73 + AUDIO_ROW_PITCH * nth),
			audio_entry_label, audio_entry_help, settings_open_names, 2);
		if (!row)
			goto failed;
		entry = row_spinner(row);
	}
	settings_replace_rows(list, last_old, focus, TRUE);
	audio_entry = entry;
	audio_page = page;
	audio_apply(list);
	return TRUE;

failed:
	settings_discard_rows(list, last_old, bar);
	return FALSE;
}

/* each frame (the description's update): the entry row stepped opens its page */
static void audio_pages_update(struct widget_instance *list)
{
	if (list != ce_audio_list || audio_page != 0 || !audio_entry)
		return;
	audio_entry->visible = FALSE;
	if (audio_entry->parameters.list.selected_index != 0)
	{
		ui_play_audio_feedback_sound(SOUND_FORWARD);
		audio_capture(list);
		audio_build(list, 1, 0);
	}
}

/* A on the entry row's (hidden) spinner: steps it, which opens the page. FALSE for any other widget. */
boolean pc_menu_audio_open(struct widget_instance *widget)
{
	if (!widget || !widget->name || audio_page != 0 || audio_entry != widget ||
		!settings_list(widget, "audio_settings_screen", "audio_options_menu"))
		return FALSE;
	widget->parameters.list.selected_index = 1;
	return TRUE;
}

/* back (the button, and B): from Sound Processing to the main page; FALSE on the main page, which the
screen then leaves as usual */
boolean pc_menu_audio_back(struct widget_instance *widget)
{
	struct widget_instance *list;

	if (!widget || !widget->name || audio_page == 0 || strcmp(screen_of(widget)->name, "audio_settings_screen"))
		return FALSE;
	list = settings_list(widget, "audio_settings_screen", "audio_options_menu");
	if (!list)
		return FALSE;
	audio_capture(list);
	audio_build(list, 0, settings_rows_on_page(audio_rows, AUDIO_CHOICES, 0));
	return TRUE;
}

static boolean audio_inject(struct widget_instance *list)
{
	struct widget_instance *source = named(list, "op_master_volume", 0);
	struct widget_instance *bar = named(list, "audio_button_bar", 0);

	if (!source || !bar)
		return FALSE;
	audio_template = *source;
	audio_choices_read();
	audio_values_read(FALSE);
	return audio_build(list, 0, 0);
}

static void audio_save(void)
{
	short choice;

	for (choice = 0; choice < AUDIO_CHOICES; choice++)
	{
		short index = audio_choices[choice].value;

		if (index < 0 || index >= audio_choices[choice].count || index == audio_choices[choice].loaded)
			continue;
		audio_choices[choice].loaded = index;
		setting_write(audio_rows[choice].key, audio_choices[choice].real[index]);
	}
}

/* NONE if the function is not this screen's, else its result */
short pc_menu_audio_function(struct widget_instance *widget, word function)
{
	struct widget_instance *list = settings_list(widget, "audio_settings_screen", "audio_options_menu");

	if (!list || (function != _halo_pc_function_audio_init && ce_audio_list != list))
		return NONE;
	if (function == _halo_pc_function_audio_init)
	{
		audio_page = 0;
		audio_entry = NULL;
		ce_audio_list = NULL;
		if (!audio_inject(list))
			return FALSE;
		ce_audio_list = list;
	}
	else if (function == _halo_pc_function_audio_ok)
	{
		audio_capture(list);
		audio_save();
		/* port: a submenu's OK returns to the main page. The OK handler goes back by itself after the
		function succeeds, even if widget_deleted is set; a failed function skips the rest of the handler,
		so failing here keeps the screen open. This logs "event handler function 124 failed" (harmless). */
		if (audio_page != 0)
		{
			audio_build(list, 0, settings_rows_on_page(audio_rows, AUDIO_CHOICES, 0));
			return FALSE;
		}
	}
	else if (function == _halo_pc_function_audio_defaults)
	{
		audio_values_read(TRUE);
		audio_apply(list);
	}
	else
		return NONE;
	return TRUE;
}

/* port: a Custom Edition map's video screen is Halo PC's own: created 114, OK 125, Defaults 135. Its rows
(resolution, refresh rate, frame rate, specular, shadows, decals, particles, texture quality, gamma) have no
port setting behind them, so they are replaced by the port's own, copies of the specular row (it has a string
list). A page replaces the previous page's rows because hidden rows on a map's own list still take focus. */
int platform_display_resolutions(long *widths, long *heights, int maximum);
int platform_window_sizes(long *widths, long *heights, int maximum);

#define VIDEO_MAX 64
#define VIDEO_CHOICES 38
enum
{
	VIDEO_MAIN,
	VIDEO_DISPLAY,
	VIDEO_HDR,
	VIDEO_GRAPHICS,
	VIDEO_INTERFACE,
	VIDEO_VIEW,
	VIDEO_EFFECTS,
	VIDEO_CALIBRATION, /* (opened from the HDR page, the others from the main one) */
	VIDEO_PAGE_COUNT,
	VIDEO_ENTRIES = VIDEO_PAGE_COUNT - 1
};

enum
{
	V_MODE, V_RESOLUTION, V_WINDOW, V_SCALING, V_VSYNC, V_FPS, V_SMOOTH, V_MENUS, V_MENU_STYLE, V_THUMBNAIL_STYLE,
	V_SHOW_FPS, V_HUD, V_TEXT, V_WIDE, V_AA, V_TEXFILTER, V_SHADOW, V_PPL, V_MODEL, V_DRAW, V_DITHER,
	V_FOV, V_RETICLE, V_VMFOV, V_VIEWMODELS, V_PASSENGER, V_ARMSHIELD, V_SHIELDLOOK, V_LEGS,
	V_OVERSHIELD, V_GLOW, V_GLOWINT, V_DEPTH, V_HDR, V_HDRDISPLAY, V_TONE, V_PAPER, V_PEAK
};

static struct settings_row const video_rows[VIDEO_CHOICES] =
{
	{ "display.mode", L"DISPLAY MODE:",
		L"Fullscreen takes the display; borderless covers\r\nit with a window. F11 switches to the window.", VIDEO_DISPLAY },
	{ "display.resolution", L"RESOLUTION:",
		L"What fullscreen and borderless draw at. Native\r\nis the display's own.", VIDEO_DISPLAY },
	{ "display.window_size", L"WINDOW SIZE:", L"The size of the window, for the windowed mode.", VIDEO_DISPLAY },
	{ "display.resolution_scaling", L"RESOLUTION SCALING:",
		L"Native draws at the resolution, 75% to 25% that\r\npart each way; Original, the Xbox's 480 lines.", VIDEO_DISPLAY },
	{ "display.vsync", L"V-SYNC:",
		L"Wait for the display between frames, so that\r\nthe picture never tears.", VIDEO_DISPLAY },
	{ "display.max_fps", L"FRAME RATE LIMIT:",
		L"With V-Sync off, the most frames a second.\r\nAuto: twice the display's refresh rate.", VIDEO_DISPLAY },
	{ "display.interpolation", L"SMOOTH MOTION:",
		L"Draw a frame for every display refresh, blending\r\nbetween the game's 30 ticks a second.", VIDEO_DISPLAY },
	{ "display.menus", L"MAIN MENU:",
		L"Choose the PC or Xbox menus for the next\r\nreturn to the main menu.", VIDEO_INTERFACE },
	{ "display.map_selection_layout", L"MENU STYLE:",
		L"Default lists names. Modern adds thumbnails.\r\nXbox shows three cards side by side.", VIDEO_INTERFACE },
	{ "display.map_thumbnail_style", L"THUMBNAIL STYLE:",
		L"Default fills the panel. Original centres a smaller\r\npicture with a border.", VIDEO_INTERFACE },
	{ "display.show_fps", L"SHOW FRAMES:",
		L"Draw the frame rate at the bottom right of a game,\r\ncounted over half a second.", VIDEO_GRAPHICS },
	{ "display.high_res_hud", L"HIGH-RES HUD:",
		L"Draw the HUD from the high-res redraws; off\r\ndraws the game's own pictures.", VIDEO_INTERFACE },
	{ "display.high_res_text", L"HIGH-RES TEXT:",
		L"Draw text and titles with high-res fonts; off\r\ndraws the game's own.", VIDEO_INTERFACE },
	{ "display.widescreen_loading", L"WIDESCREEN LOADING:",
		L"Widen the original loading screen, keeping its\r\nstock sweep and glow trails.", VIDEO_INTERFACE },
	{ "display.anti_aliasing", L"ANTI-ALIASING:",
		L"Smooth jagged edges, which the Xbox did not. FXAA\r\nand SMAA are cheap; SSAA and MSAA are sharper.", VIDEO_GRAPHICS },
	{ "display.anisotropic_filtering", L"TEXTURE FILTERING:",
		L"Keep floors and walls sharp at a grazing angle,\r\nwhich the Xbox did not. Off: as the Xbox.", VIDEO_GRAPHICS },
	{ "display.shadow_resolution", L"SHADOW RESOLUTION:",
		L"The size objects' shadows are drawn at: 128 as on\r\nthe Xbox; larger for smoother, as soft, edges.", VIDEO_GRAPHICS },
	{ "display.per_pixel_lighting", L"PER-PIXEL LIGHTING:",
		L"Light models for each pixel, without the facets\r\nof the Xbox's lighting for each vertex.", VIDEO_GRAPHICS },
	{ "display.model_detail", L"MODEL DETAIL:",
		L"Stock picks models' detail by the Xbox's 480 lines;\r\nnative by this display's; highest, always the best.", VIDEO_GRAPHICS },
	{ "display.draw_distance", L"DRAW DISTANCE:",
		L"How far the level is drawn, in world units:\r\nDefault 1024 as stock, Medium 2048, High 4096.", VIDEO_GRAPHICS },
	{ "display.dithering", L"DITHERING:",
		L"Hides the steps in skies, fog and glows in a\r\nfine grain. For any display.", VIDEO_GRAPHICS },
	{ "display.fov", L"FOV:",
		L"On foot, horizontal at 16:9, in degrees.\r\nDefault keeps the stock view.", VIDEO_VIEW },
	{ "display.reticle_scale", L"RETICLE:",
		L"The reticle's size, in percent of the stock\r\nreticle. Match FOV follows the view.", VIDEO_VIEW },
	{ "display.viewmodel_fov", L"VIEWMODEL FOV:",
		L"The weapon and hands, horizontal at 16:9.\r\nDefault keeps the weapon's stock view.", VIDEO_VIEW },
	{ "display.viewmodel_visible", L"VIEWMODELS:",
		L"Draw first-person weapons, hands and attached\r\nvisuals. Gameplay and sound continue when off.", VIDEO_VIEW },
	{ "display.passenger_third_person", L"PASSENGER THIRD PERSON:",
		L"Third-person Warthog and Scorpion passengers in\r\nthe campaign and co-op. Weapon zoom is disabled.", VIDEO_VIEW },
	{ "display.viewmodel_shield", L"ARM SHIELDS:",
		L"The energy shield's flare on your first-person\r\narms too, as on your body.", VIDEO_EFFECTS },
	{ "display.shield_look", L"SHIELD LOOK:",
		L"Enhanced adds arcs and a recharge flare to\r\nstock shields. Custom shields keep their look.", VIDEO_EFFECTS },
	{ "display.first_person_legs", L"LEGS:",
		L"Your legs in first person, seen looking down,\r\nmoving as you run. Your body as others see it.", VIDEO_EFFECTS },
	{ "display.overshield_effect", L"OVERSHIELD:",
		L"The overshield rises up the body and stays lit,\r\nin its own color. Online: the host's choice.", VIDEO_EFFECTS },
	{ "display.shield_glow", L"SHIELD GLOW:",
		L"Shields light their surroundings as they flare.\r\nOnline: the host's choice.", VIDEO_EFFECTS },
	{ "display.shield_glow_intensity", L"GLOW INTENSITY:",
		L"Light Show: three times as far, at full from a\r\nthird of the flare. Online: the host's choice.", VIDEO_EFFECTS },
	{ "display.color_depth", L"COLOR DEPTH:",
		L"10-bit draws smoother skies, fog and glows on a\r\n10-bit display. From the next start.", VIDEO_DISPLAY },
	{ "display.hdr", L"HDR:",
		L"Let explosions, plasma and the sun shine brighter\r\nthan white, then fit them to the screen.", VIDEO_HDR },
	{ "display.hdr_output", L"HDR DISPLAY:",
		L"On an HDR display (Windows HDR on), show that\r\nlight truly brighter. From the next start.", VIDEO_HDR },
	{ "display.hdr_tone_mapping", L"TONE CURVE:",
		L"Neutral: as drawn. GT7: darker shadows, as film.\r\nACES: more contrast. Reinhard: softer.", VIDEO_HDR },
	{ "display.hdr_paper_white", L"PAPER WHITE:",
		L"With HDR Display, how bright white is, in nits.\r\nAuto: Windows' SDR content brightness.", VIDEO_HDR },
	{ "display.hdr_peak_brightness", L"PEAK BRIGHTNESS:",
		L"With HDR Display, your display's brightest, in\r\nnits. Auto: Windows' HDR calibration.", VIDEO_HDR },
};

/* (each entry opens the page one past its index) */
static wchar_t const *const video_entry_labels[VIDEO_ENTRIES] =
	{ L"DISPLAY:", L"HDR:", L"GRAPHICS:", L"USER INTERFACE:", L"FOV AND VIEW:", L"EXTRA EFFECTS:", L"HDR CALIBRATION:" };
static wchar_t const *const video_entry_helps[VIDEO_ENTRIES] =
{
	L"Resolution, V-Sync, frame rate and Smooth Motion.\r\nStep left or right to open.",
	L"Light brighter than white, on any display.\r\nStep left or right to open.",
	L"Model detail, draw distance and lighting.\r\nStep left or right to open.",
	L"Main menu, HUD, text and loading screens.\r\nStep left or right to open.",
	L"Field of view, reticle and passenger camera.\r\nStep left or right to open.",
	L"Shield effects and first-person legs.\r\nStep left or right to open.",
	L"Set Peak Brightness and Paper White by eye.\r\nStep left or right to open."
};

/* the calibration page's rows: two of the HDR page's settings, each with d3d8_gl.c's pattern for it. As
menu_functions.c's calibration screen, the display takes the values shown while the page is open. */
#define VIDEO_CALIBRATION_ROWS 2
/* its own row's place on the HDR page, after that page's settings */
#define VIDEO_CALIBRATION_PLACE (V_PEAK - V_HDR + 1)
static struct
{
	short choice;
	int pattern;
	wchar_t const *help;
} const video_calibration_rows[VIDEO_CALIBRATION_ROWS] =
{
	{ V_PEAK, HDR_CALIBRATION_PEAK,
		L"Raise it until the ring disappears in the square.\r\nFar past your display's real peak? Use Auto." },
	{ V_PAPER, HDR_CALIBRATION_PAPER_WHITE,
		L"How bright white is (the menus, the HUD, the\r\ngrey bars), in nits. Choose what looks right." }
};

struct video_choice
{
	wchar_t shown[VIDEO_MAX][24];
	wchar_t const *pointers[VIDEO_MAX];
	char real[VIDEO_MAX][24];
	short count;
	short loaded;
	short value;
};

static struct video_choice video_choices[VIDEO_CHOICES];
/* the row the injected rows are copies of, kept: the map's own rows are deleted when the first page is built */
static struct widget_instance video_template;
static struct widget_instance *ce_video_list;
static short video_page;
/* the spinner indices depend on which choices are visible on this page */
static short video_places[VIDEO_CHOICES];
static struct widget_instance *video_entries[VIDEO_ENTRIES];

/* the page that has the row which opens this one */
static short video_page_parent(short page)
{
	return page == VIDEO_CALIBRATION ? VIDEO_HDR : VIDEO_MAIN;
}

static void video_choice_add(struct video_choice *choice, char const *shown, char const *real)
{
	short at;

	if (choice->count >= VIDEO_MAX)
		return;
	for (at = 0; shown[at] && at < 23; at++)
		choice->shown[choice->count][at] = (wchar_t)(unsigned char)shown[at];
	choice->shown[choice->count][at] = 0;
	snprintf(choice->real[choice->count], sizeof(choice->real[0]), "%s", real);
	choice->pointers[choice->count] = choice->shown[choice->count];
	choice->count++;
}

/* "SHOWN:real;SHOWN:real" */
static void video_choice_list(struct video_choice *choice, char const *list)
{
	char shown[32], real[32];

	while (*list)
	{
		short at = 0;

		for (; *list && *list != ':' && at < 31; list++)
			shown[at++] = *list;
		shown[at] = 0;
		if (*list == ':')
			list++;
		at = 0;
		for (; *list && *list != ';' && at < 31; list++)
			real[at++] = *list;
		real[at] = 0;
		if (*list == ';')
			list++;
		video_choice_add(choice, shown, real);
	}
}

static void video_choice_number(struct video_choice *choice, long number)
{
	char text[24];

	snprintf(text, sizeof(text), "%ld", number);
	video_choice_add(choice, text, text);
}

static void video_add_sizes(struct video_choice *choice, long *widths, long *heights, int count)
{
	short index, other;

	for (index = 1; index < count; index++)
	{
		long width = widths[index];
		long height = heights[index];

		for (other = index - 1; other >= 0 && (widths[other] * heights[other] > width * height ||
			(widths[other] * heights[other] == width * height && widths[other] > width)); other--)
		{
			widths[other + 1] = widths[other];
			heights[other + 1] = heights[other];
		}
		widths[other + 1] = width;
		heights[other + 1] = height;
	}
	for (index = 0; index < count; index++)
	{
		char label[32], value[32];

		snprintf(label, sizeof(label), "%ld x %ld", widths[index], heights[index]);
		snprintf(value, sizeof(value), "%ldx%ld", widths[index], heights[index]);
		video_choice_add(choice, label, value);
	}
}

static void video_reticle_choices(struct video_choice *choice)
{
	long percent;
	char value[24], label[24];

	video_choice_add(choice, "MATCH FOV", "0");
	for (percent = 50; percent <= 200; percent += 10)
	{
		snprintf(label, sizeof(label), "%ld%%", percent);
		snprintf(value, sizeof(value), "%g", percent / 100.0);
		video_choice_add(choice, label, value);
	}
	if (pc_menu_custom_reticle_size(value, label, sizeof(value)))
		video_choice_add(choice, label, value);
}

static void video_draw_distance_choices(struct video_choice *choice)
{
	char value[24];

	video_choice_list(choice, "DEFAULT:1024;MEDIUM:2048;HIGH:4096");
	if (pc_menu_custom_draw_distance(value, sizeof(value)))
		video_choice_add(choice, value, value);
}

static void video_choices_read(void)
{
	static char const on_off[] = "OFF:false;ON:true";
	long widths[VIDEO_MAX], heights[VIDEO_MAX];
	int sizes;
	long degrees, nits;

	memset(video_choices, 0, sizeof(video_choices));
	video_choice_list(&video_choices[V_MODE], "FULLSCREEN:fullscreen;BORDERLESS:borderless;WINDOWED:windowed");
	sizes = platform_display_resolutions(widths, heights, VIDEO_MAX - 2);
	video_add_sizes(&video_choices[V_RESOLUTION], widths, heights, PIN(sizes, 0, VIDEO_MAX - 2));
	video_choice_add(&video_choices[V_RESOLUTION], "NATIVE", "native");
	sizes = platform_window_sizes(widths, heights, VIDEO_MAX);
	video_add_sizes(&video_choices[V_WINDOW], widths, heights, PIN(sizes, 0, VIDEO_MAX));
	if (!video_choices[V_WINDOW].count)
		video_choice_add(&video_choices[V_WINDOW], "1280 x 960", "1280x960");
	video_choice_list(&video_choices[V_SCALING], "NATIVE:native;75%:75%;50%:50%;25%:25%;ORIGINAL:original");
	video_choice_list(&video_choices[V_VSYNC], on_off);
	video_choice_list(&video_choices[V_FPS], "AUTO:0;30:30;60:60;120:120;144:144;165:165;240:240;NONE:-1");
	video_choice_list(&video_choices[V_SMOOTH], "ON:true;OFF:false");
	video_choice_list(&video_choices[V_MENUS], "PC:pc;XBOX:xbox");
	video_choice_list(&video_choices[V_MENU_STYLE], "DEFAULT:original;MODERN:filmstrip;XBOX:xbox");
	video_choice_list(&video_choices[V_THUMBNAIL_STYLE], "DEFAULT:default;ORIGINAL:original");
	video_choice_list(&video_choices[V_SHOW_FPS], on_off);
	video_choice_list(&video_choices[V_HUD], on_off);
	video_choice_list(&video_choices[V_TEXT], on_off);
	video_choice_list(&video_choices[V_WIDE], on_off);
	video_choice_list(&video_choices[V_AA],
		"OFF:off;FXAA:fxaa;SMAA:smaa;SSAA 2X:ssaa2x;MSAA 2X:msaa2x;MSAA 4X:msaa4x;MSAA 8X:msaa8x");
	video_choice_list(&video_choices[V_TEXFILTER], "OFF:0;2X:2;4X:4;8X:8;16X:16");
	video_choice_list(&video_choices[V_SHADOW], "128:128;256:256;512:512;1024:1024");
	video_choice_list(&video_choices[V_PPL], on_off);
	video_choice_list(&video_choices[V_MODEL], "STOCK:stock;NATIVE:native;HIGHEST:highest");
	video_draw_distance_choices(&video_choices[V_DRAW]);
	video_choice_list(&video_choices[V_DITHER], on_off);
	video_choice_add(&video_choices[V_FOV], "DEFAULT", "0");
	video_choice_add(&video_choices[V_VMFOV], "DEFAULT", "0");
	for (degrees = 80; degrees <= 150; degrees += 5)
	{
		video_choice_number(&video_choices[V_FOV], degrees);
		video_choice_number(&video_choices[V_VMFOV], degrees);
	}
	video_reticle_choices(&video_choices[V_RETICLE]);
	video_choice_list(&video_choices[V_VIEWMODELS], on_off);
	video_choice_list(&video_choices[V_PASSENGER], on_off);
	video_choice_list(&video_choices[V_ARMSHIELD], on_off);
	video_choice_list(&video_choices[V_SHIELDLOOK], "CLASSIC:classic;ENHANCED:classic_with_sprinkles");
	video_choice_list(&video_choices[V_LEGS], on_off);
	video_choice_list(&video_choices[V_OVERSHIELD], on_off);
	video_choice_list(&video_choices[V_GLOW], on_off);
	video_choice_list(&video_choices[V_GLOWINT], "DEFAULT:default;LIGHT SHOW:light_show");
	video_choice_list(&video_choices[V_DEPTH], "8-BIT:8;10-BIT:10");
	video_choice_list(&video_choices[V_HDR], on_off);
	video_choice_list(&video_choices[V_HDRDISPLAY], on_off);
	video_choice_list(&video_choices[V_TONE], "NEUTRAL:neutral;GT7:gt7;ACES:aces;REINHARD:reinhard");
	/* (as port_settings.py's PAPER_WHITES and PEAK_BRIGHTNESSES) */
	video_choice_add(&video_choices[V_PAPER], "AUTO", "0");
	for (nits = 80; nits <= 400; nits++)
	{
		if ((nits < 200 && nits % 10 == 0) || nits == 200 || nits == 203 || nits == 250 ||
			(nits >= 220 && nits % 20 == 0))
			video_choice_number(&video_choices[V_PAPER], nits);
	}
	video_choice_add(&video_choices[V_PEAK], "AUTO", "0");
	for (nits = 250; nits < 600; nits += 25)
		video_choice_number(&video_choices[V_PEAK], nits);
	for (nits = 600; nits < 1200; nits += 50)
		video_choice_number(&video_choices[V_PEAK], nits);
	for (nits = 1200; nits <= 2000; nits += 100)
		video_choice_number(&video_choices[V_PEAK], nits);
	video_choice_number(&video_choices[V_PEAK], 2500);
	video_choice_number(&video_choices[V_PEAK], 3000);
	video_choice_number(&video_choices[V_PEAK], 4000);
	video_choice_number(&video_choices[V_PEAK], 5000);
	video_choice_number(&video_choices[V_PEAK], 6000);
	video_choice_number(&video_choices[V_PEAK], 8000);
	video_choice_number(&video_choices[V_PEAK], 10000);
}

/* the spinner of a choice on the page shown, else NULL */
static struct widget_instance *video_choice_spinner(struct widget_instance *list, short choice)
{
	if (video_places[choice] == NONE)
		return NULL;
	return row_spinner(named(list, "op_specular", video_places[choice]));
}

/* the choice nearest a brightness config.toml has between the choices: AUTO is
the display's, not a number near it */
static short video_brightness_nearest(short choice, char const *text)
{
	double wanted, number, distance = 0.0;
	short index, nearest = 0;

	if (!text_is_number(text, &wanted) || wanted <= 0.0)
		return 0;
	for (index = 1; index < video_choices[choice].count; index++)
	{
		if (!text_is_number(video_choices[choice].real[index], &number))
			continue;
		number = number > wanted ? number - wanted : wanted - number;
		if (!nearest || number < distance)
		{
			distance = number;
			nearest = index;
		}
	}
	return nearest;
}

/* the value a setting has (or, with defaults, its default) */
static short video_value_index(short choice, boolean defaults)
{
	char text[128];
	short index, found = 0;

	if (setting_text(video_rows[choice].key, text, sizeof(text), defaults))
	{
		for (index = 0; index < video_choices[choice].count; index++)
		{
			if (!strcmp(text, video_choices[choice].real[index]))
				found = index;
		}
		if (!found && (choice == V_PAPER || choice == V_PEAK))
			found = video_brightness_nearest(choice, text);
	}
	return found;
}

/* the values the settings have (or, with defaults, their defaults) */
static void video_values_read(boolean defaults)
{
	short choice;

	for (choice = 0; choice < VIDEO_CHOICES; choice++)
	{
		short found = video_value_index(choice, defaults);

		video_choices[choice].value = found;
		if (!defaults)
			video_choices[choice].loaded = found;
	}
}

/* the spinners of the page shown set to the values held */
static void video_apply(struct widget_instance *list)
{
	short choice;

	for (choice = 0; choice < VIDEO_CHOICES; choice++)
	{
		struct widget_instance *spinner = video_choice_spinner(list, choice);

		if (spinner)
			spinner->parameters.list.selected_index = video_choices[choice].value;
	}
}

/* the values the spinners of the page shown have, held (before the page changes, or OK) */
static void video_capture(struct widget_instance *list)
{
	short choice;

	for (choice = 0; choice < VIDEO_CHOICES; choice++)
	{
		struct widget_instance *spinner = video_choice_spinner(list, choice);

		if (spinner && video_choices[choice].count)
			video_choices[choice].value = (short)PIN(spinner->parameters.list.selected_index, 0,
				video_choices[choice].count - 1);
	}
}

/* the rows of a page made (those there deleted), the focus on its row `focus` */
static boolean video_build(struct widget_instance *list, short page, short focus)
{
	struct widget_instance *bar = settings_button_bar(list, &video_template, "video_button_bar");
	struct widget_instance *row, *last_old;
	struct widget_instance *entries[NUMBEROF(video_entries)] = { NULL };
	short places[VIDEO_CHOICES];
	short choice, nth = 0, index;

	if (!bar)
		return FALSE;
	last_old = bar->previous;
	for (choice = 0; choice < VIDEO_CHOICES; choice++)
	{
		places[choice] = NONE;
		if (video_rows[choice].page != page)
			continue;
		if ((choice == V_MENU_STYLE || choice == V_THUMBNAIL_STYLE) && video_choices[V_MENUS].value != 0)
			continue;
#if defined(HALO_ANDROID) || defined(HALO_WEB)
		if (choice == V_DITHER || choice == V_HDRDISPLAY || choice == V_PAPER || choice == V_PEAK)
			continue;
#endif
		if (choice == V_DEPTH && !video_choices[V_DEPTH].value && !platform_ten_bit_color_offered())
			continue;
		places[choice] = nth;
		row = ui_widget_port_inject_row(&video_template, bar, (short)(73 + (page == VIDEO_DISPLAY ? 23 : 30) * nth),
			video_rows[choice].label, video_rows[choice].help, video_choices[choice].pointers,
			video_choices[choice].count);
		if (!row)
			goto failed;
		nth++;
	}
	for (index = 0; page == VIDEO_CALIBRATION && index < VIDEO_CALIBRATION_ROWS; index++)
	{
		choice = video_calibration_rows[index].choice;
		places[choice] = nth;
		row = ui_widget_port_inject_row(&video_template, bar, (short)(73 + 30 * nth), video_rows[choice].label,
			video_calibration_rows[index].help, video_choices[choice].pointers, video_choices[choice].count);
		if (!row)
			goto failed;
		nth++;
	}
	for (index = 0; index < VIDEO_ENTRIES; index++)
	{
		if (page == VIDEO_CALIBRATION || video_page_parent((short)(index + 1)) != page ||
			(index + 1 == VIDEO_CALIBRATION && !halo_hdr_calibration_available()))
			continue;
		row = ui_widget_port_inject_row(&video_template, bar, (short)(73 + 30 * nth),
			video_entry_labels[index], video_entry_helps[index], settings_open_names, 2);
		if (!row)
			goto failed;
		entries[index] = row_spinner(row);
		nth++;
	}
	settings_replace_rows(list, last_old, focus, FALSE);
	memcpy(video_entries, entries, sizeof(entries));
	memcpy(video_places, places, sizeof(places));
	video_page = page;
	video_apply(list);
	return TRUE;

failed:
	settings_discard_rows(list, last_old, bar);
	return FALSE;
}

/* A map's list still tabs to hidden rows. Color Depth is the last
option, so only it and the buttons need their focus adjusted. */
static void video_display_update(struct widget_instance *list)
{
	boolean shown = video_places[V_DEPTH] != NONE;
	struct widget_instance *depth;
	short focus;

	if (shown == platform_ten_bit_color_offered())
		return;
	depth = video_choice_spinner(list, V_DEPTH);
	if (depth && depth->parameters.list.selected_index == 1)
		return;
	video_capture(list);
	focus = list->focused_child ? sibling_index(list->focused_child) : 0;
	if (shown && focus >= video_places[V_DEPTH])
		focus--;
	else if (!shown && list->focused_child && !list->focused_child->next)
		focus++;
	video_build(list, VIDEO_DISPLAY, focus);
}

/* the HDR page's row for the calibration, its last, is there only with an HDR display */
static void video_hdr_update(struct widget_instance *list)
{
	boolean shown = video_entries[VIDEO_CALIBRATION - 1] != NULL;
	short focus;

	if (shown == (halo_hdr_calibration_available() != 0))
		return;
	video_capture(list);
	focus = list->focused_child ? sibling_index(list->focused_child) : 0;
	/* (from the row to the one before; the buttons keep the focus) */
	if (focus >= VIDEO_CALIBRATION_PLACE)
		focus += shown ? -1 : 1;
	video_build(list, VIDEO_HDR, focus);
}

/* the number a choice's spinner shows (0: Windows' own) */
static int video_number_shown(struct widget_instance *list, short choice)
{
	struct widget_instance *spinner = video_choice_spinner(list, choice);
	short index = spinner ? spinner->parameters.list.selected_index : NONE;

	return index >= 0 && index < video_choices[choice].count ? atoi(video_choices[choice].real[index]) : 0;
}

/* the calibration page's pattern: that of the row with the focus (the buttons keep the last one's) */
static void video_calibration_update(struct widget_instance *list)
{
	static int pattern;
	short row = list->focused_child ? sibling_index(list->focused_child) : NONE;

	if (row >= 0 && row < VIDEO_CALIBRATION_ROWS)
		pattern = video_calibration_rows[row].pattern;
	halo_hdr_calibration_show(pattern, video_number_shown(list, V_PAPER), video_number_shown(list, V_PEAK));
}

/* the calibration page's Defaults: its own rows' spinners alone. The values held stay, for its Cancel */
static void video_calibration_defaults(struct widget_instance *list)
{
	short index;

	for (index = 0; index < VIDEO_CALIBRATION_ROWS; index++)
	{
		short choice = video_calibration_rows[index].choice;
		struct widget_instance *spinner = video_choice_spinner(list, choice);

		if (spinner)
			spinner->parameters.list.selected_index = video_value_index(choice, TRUE);
	}
}

/* each frame (the description's update): an entry row stepped opens its page */
static void video_pages_update(struct widget_instance *list)
{
	short index;

	if (list != ce_video_list)
		return;
	if (video_page == VIDEO_DISPLAY)
	{
		video_display_update(list);
		return;
	}
	if (video_page == VIDEO_INTERFACE)
	{
		struct widget_instance *menus = video_choice_spinner(list, V_MENUS);

		/* (a map's list still tabs to hidden rows, so rebuild it when Main Menu changes) */
		if (menus && (menus->parameters.list.selected_index == 0) != (video_places[V_MENU_STYLE] != NONE))
		{
			video_capture(list);
			video_build(list, VIDEO_INTERFACE, 0);
		}
		return;
	}
	if (video_page == VIDEO_CALIBRATION)
	{
		video_calibration_update(list);
		return;
	}
	if (video_page == VIDEO_HDR)
		video_hdr_update(list);
	for (index = 0; index < VIDEO_ENTRIES; index++)
	{
		if (!video_entries[index])
			continue;
		video_entries[index]->visible = FALSE;
		if (video_entries[index]->parameters.list.selected_index != 0)
		{
			ui_play_audio_feedback_sound(SOUND_FORWARD);
			video_capture(list);
			video_build(list, (short)(index + 1), 0);
			return;
		}
	}
}

/* A on an entry row's (hidden) spinner: steps it, which opens the page (ui_widget.c's A handling calls this
by way of pc_menu_network_open). FALSE for any other widget. */
boolean pc_menu_video_open(struct widget_instance *widget)
{
	short index;

	if (!widget || !widget->name || !settings_list(widget, "video_settings_screen", "video_options_menu"))
		return FALSE;
	for (index = 0; index < VIDEO_ENTRIES; index++)
	{
		if (video_entries[index] == widget)
		{
			widget->parameters.list.selected_index = 1;
			return TRUE;
		}
	}
	return FALSE;
}

/* from a submenu to the page that opened it, the focus on its row there */
static void video_leave(struct widget_instance *list)
{
	short from = video_page;

	video_build(list, video_page_parent(from),
		(short)(from == VIDEO_CALIBRATION ? VIDEO_CALIBRATION_PLACE : from - 1));
}

/* back (the button, and B): from a submenu to the page that opened it; FALSE on the main page, which the screen then
leaves as usual (called from pc_menu_network_back, which both back paths already call) */
boolean pc_menu_video_back(struct widget_instance *widget)
{
	struct widget_instance *list;

	if (!widget || !widget->name || video_page == VIDEO_MAIN || strcmp(screen_of(widget)->name, "video_settings_screen"))
		return FALSE;
	list = settings_list(widget, "video_settings_screen", "video_options_menu");
	if (!list)
		return FALSE;
	/* (Cancel on the calibration: its rows' values are not held, and the HDR page shows those it had) */
	if (video_page != VIDEO_CALIBRATION)
		video_capture(list);
	video_leave(list);
	return TRUE;
}

static boolean video_inject(struct widget_instance *list)
{
	struct widget_instance *source = named(list, "op_specular", 0);
	struct widget_instance *bar = named(list, "video_button_bar", 0);

	if (!named(list, "op_resolution", 0) || !source || !bar)
		return FALSE;
	video_template = *source;
	video_choices_read();
	video_values_read(FALSE);
	return video_build(list, VIDEO_MAIN, 0);
}

/* OK: every value that changed, on any page; the calibration's, its own rows' alone, what the HDR page has
changed staying unsaved until its own OK */
static void video_save(void)
{
	short choice;
	boolean changed = FALSE;

	for (choice = 0; choice < VIDEO_CHOICES; choice++)
	{
		short index = video_choices[choice].value;

		if (video_page == VIDEO_CALIBRATION && video_places[choice] == NONE)
			continue;
		if (index < 0 || index >= video_choices[choice].count || index == video_choices[choice].loaded)
			continue;
		video_choices[choice].loaded = index;
		setting_write(video_rows[choice].key, video_choices[choice].real[index]);
		changed = TRUE;
	}
	if (changed)
		platform_display_apply();
}

/* NONE if the function is not this screen's, else its result */
short pc_menu_video_function(struct widget_instance *widget, word function, boolean *widget_deleted)
{
	struct widget_instance *list = settings_list(widget, "video_settings_screen", "video_options_menu");

	if (!list || (function != _halo_pc_function_video_init && ce_video_list != list))
		return NONE;
	if (function == _halo_pc_function_video_init)
	{
		video_page = VIDEO_MAIN;
		memset(video_entries, 0, sizeof(video_entries));
		ce_video_list = NULL;
		if (!video_inject(list))
			return FALSE;
		ce_video_list = list;
	}
	else if (function == _halo_pc_function_video_ok)
	{
		/* (saved, then back, as the audio screen's OK does: its own opens another widget) */
		video_capture(list);
		video_save();
		if (video_page != VIDEO_MAIN)
		{
			/* port: a submenu's OK saves and returns to the page that opened it. widget_deleted stops the
			OK handler opening its own widget, as it is stopped when the screen is left. */
			video_leave(list);
			*widget_deleted = TRUE;
			return TRUE;
		}
		ui_widget_port_go_back(widget);
		*widget_deleted = TRUE;
	}
	else if (function == _halo_pc_function_video_defaults)
	{
		if (video_page == VIDEO_CALIBRATION)
			video_calibration_defaults(list);
		else
		{
			video_values_read(TRUE);
			video_apply(list);
		}
	}
	else
		return NONE;
	return TRUE;
}

/* port: a Custom Edition map's network screen is Halo PC's own: created 166, OK 167, Defaults 187. Its rows
(connection type, server port, client port) are all removed, and the port's own are made as copies of the
connection type row (it has a string list): internet play, join from clipboard, the multiplayer HUD's four,
and an entry row that opens a second page of the same screen (streamer mode's four). A page is built by
deleting the rows of the other (a hidden row of a map's own list would still take the focus). */
struct net_row
{
	char const *key;
	wchar_t const *label;
	wchar_t const *help;
	wchar_t const *const *shown;
	char const *const *real;
	short count;
	short page;
	short value;
	short loaded;
};

static wchar_t const *const net_players_names[4] = { L"ALL", L"ALLIES", L"ENEMIES", L"NONE" };
static char const *const net_players_values[4] = { "all", "allies", "enemies", "none" };
static wchar_t const *const net_size_names[6] = { L"0.5x", L"0.75x", L"1x", L"1.25x", L"1.5x", L"2x" };
static char const *const net_size_values[6] = { "0.5", "0.75", "1", "1.25", "1.5", "2" };
static wchar_t const *const net_layout_names[2] = { L"TEAMS", L"BY SCORE" };
static char const *const net_layout_values[2] = { "teams", "score" };
static char const *const net_open_values[2] = { "", "" };
static wchar_t const *const net_level_names[4] = { L"OFF", L"SEVERE", L"STRONG+", L"MILD+" };
static char const *const net_level_values[4] = { "off", "severe", "strong", "mild" };

#define NET_ENTRY 6

static struct net_row net_rows[] =
{
	{ "network.online", L"INTERNET PLAY:",
		L"Host and join games over the internet by invite\r\nlinks; off keeps to the local network.",
		settings_off_on_names, settings_off_on_values, 2, 0, 0, 0 },
	{ "network.join_from_clipboard", L"JOIN FROM CLIPBOARD:",
		L"Join the game of an invite link copied before\r\nswitching to the game.",
		settings_off_on_names, settings_off_on_values, 2, 0, 0, 0 },
	{ "display.player_names", L"PLAYER NAMES:",
		L"In multiplayer, whose names are drawn above\r\ntheir heads.",
		net_players_names, net_players_values, 4, 0, 0, 0 },
	{ "display.player_name_scale", L"PLAYER NAME SIZE:", L"How large the players' names are drawn.",
		net_size_names, net_size_values, 6, 0, 0, 0 },
	{ "display.scoreboard_team_layout", L"SCOREBOARD LAYOUT:",
		L"A team game's scoreboard: a column for each\r\nteam, or every player in order of score.",
		net_layout_names, net_layout_values, 2, 0, 0, 0 },
	{ "display.scoreboard_background", L"SCOREBOARD PANEL:",
		L"Draw a panel behind the scoreboard, for clearer\r\ntext.",
		settings_off_on_names, settings_off_on_values, 2, 0, 0, 0 },
	/* (the entry row: stepping it opens the second page) */
	{ NULL, L"STREAMER MODE:",
		L"Hide offensive words in names and text from\r\nother players, maps and mods, as stars.\r\nStep it left or right to open.",
		settings_open_names, net_open_values, 2, 0, 0, 0 },
	{ "streamer.enabled", L"STREAMER MODE:",
		L"Hide offensive words in names and text from\r\nother players, maps and mods, as stars.",
		settings_off_on_names, settings_off_on_values, 2, 1, 0, 0 },
	{ "streamer.slurs", L"CENSOR SLURS:",
		L"Slurs about race, sexuality, gender and\r\ndisability. STRONG+ and MILD+ include the\r\nlevels above them.",
		net_level_names, net_level_values, 4, 1, 0, 0 },
	{ "streamer.swearing", L"CENSOR SWEARING:",
		L"Swearing and sexual words (STRONG+ leaves the\r\nmildest showing).",
		net_level_names, net_level_values, 4, 1, 0, 0 },
	{ "streamer.insults", L"CENSOR INSULTS:",
		L"Name-calling and insults that are not slurs.",
		net_level_names, net_level_values, 4, 1, 0, 0 },
};

void pc_menu_video_description(struct widget_instance *list);

static short net_page;

/* a row's place among the rows of its page */
static short net_nth(short row)
{
	short index, nth = 0;

	for (index = 0; index < row; index++)
	{
		if (net_rows[index].page == net_rows[row].page)
			nth++;
	}
	return nth;
}

static struct widget_instance *ce_network_list;

static struct widget_instance *net_row_spinner(struct widget_instance *list, short row)
{
	return ce_network_list == list && net_rows[row].page == net_page ? row_spinner(named(list, "op_connection_type", net_nth(row))) : NULL;
}

/* the values the settings have (or, with defaults, their defaults), by the place of each among its row's */
static void net_values_read(boolean defaults)
{
	short row, index;

	for (row = 0; row < (short)NUMBEROF(net_rows); row++)
	{
		char text[64];
		short found = 0;

		if (!net_rows[row].key)
			continue;
		if (setting_text(net_rows[row].key, text, sizeof(text), defaults))
		{
			for (index = 0; index < net_rows[row].count; index++)
			{
				if (!strcmp(text, net_rows[row].real[index]) ||
					(atof(text) > 0.0 && atof(text) == atof(net_rows[row].real[index])))
				{
					found = index;
				}
			}
		}
		net_rows[row].value = found;
		if (!defaults)
			net_rows[row].loaded = found;
	}
}

/* the spinners of the page shown set to the values held */
static void net_apply(struct widget_instance *list)
{
	short row;

	for (row = 0; row < (short)NUMBEROF(net_rows); row++)
	{
		struct widget_instance *spinner = net_row_spinner(list, row);

		if (spinner && net_rows[row].key)
			spinner->parameters.list.selected_index = net_rows[row].value;
	}
}

/* the values the spinners of the page shown have, held (before the page changes, or OK) */
static void net_capture(struct widget_instance *list)
{
	short row;

	for (row = 0; row < (short)NUMBEROF(net_rows); row++)
	{
		struct widget_instance *spinner = net_row_spinner(list, row);

		if (spinner && net_rows[row].key)
			net_rows[row].value = (short)PIN(spinner->parameters.list.selected_index, 0, net_rows[row].count - 1);
	}
}

/* the rows of a page made (those there deleted, with the map's own), the focus on its row `focus` */
static boolean net_build(struct widget_instance *list, short page, short focus)
{
	struct widget_instance *source = named(list, "op_connection_type", 0);
	struct widget_instance *bar = settings_button_bar(list, source, "network_button_bar");
	struct widget_instance *last_old;
	short index, nth = 0;

	if (!bar)
		return FALSE;
	last_old = bar->previous;
	for (index = 0; index < (short)NUMBEROF(net_rows); index++)
	{
		if (net_rows[index].page != page)
			continue;
		if (!ui_widget_port_inject_row(source, bar, (short)(73 + 30 * nth), net_rows[index].label,
			net_rows[index].help, net_rows[index].shown, net_rows[index].count))
			goto failed;
		nth++;
	}
	settings_replace_rows(list, last_old, focus, FALSE);
	ce_network_list = list;
	net_page = page;
	net_apply(list);
	return TRUE;

failed:
	settings_discard_rows(list, last_old, bar);
	return FALSE;
}


/* back (the button, and B: ui_widget.c): from the second page to the first; FALSE on the first, which the
screen then leaves as usual */
boolean pc_menu_network_back(struct widget_instance *widget)
{
	struct widget_instance *list;

	/* port: the video and audio screens' submenus go back to their main pages */
	if (pc_menu_video_back(widget) || pc_menu_audio_back(widget))
		return TRUE;
	if (!widget || !widget->name || net_page == 0 || strcmp(screen_of(widget)->name, "network_settings_screen"))
		return FALSE;
	list = settings_list(widget, "network_settings_screen", "network_options_menu");
	if (!list)
		return FALSE;
	net_capture(list);
	net_build(list, 0, NET_ENTRY);
	return TRUE;
}

/* NONE if the function is not this screen's, else its result */
short pc_menu_network_function(struct widget_instance *widget, word function)
{
	struct widget_instance *list = settings_list(widget, "network_settings_screen", "network_options_menu");
	short row;

	if (!list)
		return NONE;
	if (function == _halo_pc_function_network_init)
	{
		ce_network_list = NULL;
		net_page = 0;
		net_values_read(FALSE);
		return net_build(list, 0, 0);
	}
	else if (function == _halo_pc_function_network_ok)
	{
		if (ce_network_list != list)
			return FALSE;
		net_capture(list);
		for (row = 0; row < (short)NUMBEROF(net_rows); row++)
		{
			if (net_rows[row].key && net_rows[row].value != net_rows[row].loaded)
			{
				net_rows[row].loaded = net_rows[row].value;
				setting_write(net_rows[row].key, net_rows[row].real[net_rows[row].value]);
			}
		}
		/* port: the streamer mode page's OK returns to the main page (failing skips the OK handler's own
		go back, as audio's does: "event handler function 167 failed" in the log is harmless) */
		if (net_page != 0)
		{
			net_build(list, 0, NET_ENTRY);
			return FALSE;
		}
	}
	else if (function == _halo_pc_function_network_defaults)
	{
		net_values_read(TRUE);
		net_apply(list);
	}
	else
		return NONE;
	return TRUE;
}

/* port: A on the network screen's entry row (its spinner is hidden, ui_widget.c calls this): steps it, which
opens the second page. FALSE for any other widget. */
boolean pc_menu_network_open(struct widget_instance *widget)
{
	struct widget_instance *list;
	struct widget_instance *entry;

	/* port: the video and audio screens' entry rows */
	if (pc_menu_video_open(widget) || pc_menu_audio_open(widget))
		return TRUE;
	if (!widget || !widget->name || net_page != 0)
		return FALSE;
	list = settings_list(widget, "network_settings_screen", "network_options_menu");
	if (!list)
		return FALSE;
	entry = net_row_spinner(list, NET_ENTRY);
	if (!entry || entry != widget)
		return FALSE;
	entry->parameters.list.selected_index = 1;
	return TRUE;
}

/* port: the network screen's side text (Halo PC's game data function 58, each frame): the entry row stepped
opens the second page; the text is the video screen's, moved below the rows added
(ui_widget_port_description_clear) */
void pc_menu_network_description(struct widget_instance *list)
{
	extern void ui_widget_port_description_clear(struct widget_instance *list);
	struct widget_instance *entry = net_row_spinner(list, NET_ENTRY);

	if (entry)
		entry->visible = FALSE;

	if (entry && entry->parameters.list.selected_index != 0)
	{
		ui_play_audio_feedback_sound(SOUND_FORWARD);
		net_capture(list);
		net_build(list, 1, 0);
	}
	ui_widget_port_description_clear(list);
	pc_menu_video_description(list);
}

/* port: the video screen's side text for the row with the focus (Halo PC's game data function 44) */
void pc_menu_video_description(struct widget_instance *list)
{
	extern short ui_widget_port_row_description(struct widget_instance *row);
	extern void ui_widget_port_description_clear(struct widget_instance *list);
	struct widget_instance *description = list->parameters.list.extended_description;
	short index;

	/* port: the video screen's pages, and its description below the rows */
	if (!strcmp(list->name, "video_options_menu"))
	{
		video_pages_update(list);
		ui_widget_port_description_clear(list);
	}
	if (!description || description->type != 1 || !list->focused_child)
		return;
	index = ui_widget_port_row_description(list->focused_child);
	if (index != NONE)
		description->parameters.text_box.string_list_index = index;
}

/* port: the audio screen's side text for the row with the focus (Halo PC's game data function 49) */
void pc_menu_audio_description(struct widget_instance *list)
{
	extern short ui_widget_port_row_description(struct widget_instance *row);
	struct widget_instance *description = list->parameters.list.extended_description;
	struct widget_instance *row;
	short index;

	/* port: Sound Processing opens from here; the focus is read after, as the rows may have been rebuilt */
	audio_pages_update(list);
	row = list->focused_child;
	{
		extern void ui_widget_port_description_clear(struct widget_instance *list);

		ui_widget_port_description_clear(list);
	}
	if (!description || description->type != 1 || !row)
		return;
	index = ui_widget_port_row_description(row);
	if (index == NONE)
	{
		if (!strcmp(row->name, "op_master_volume"))
			index = 0;
		else if (!strcmp(row->name, "op_effects_volume"))
			index = 1;
		else if (!strcmp(row->name, "op_music_volume"))
			index = 2;
		else if (!strcmp(row->name, "op_environmental_sound"))
			index = 5;
		else
			return;
	}
	description->parameters.text_box.string_list_index = index;
}
