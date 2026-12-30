#include "harness.h"
/* Video Setup's Cancel, Defaults and OK on HDR Calibration, in a Custom
Edition map: the whole of the screen's code (custom_edition_menu_settings.inl),
over a map's list of widgets and settings of this file's own */

#include <wchar.h>
#define NUMBEROF(array) ((short)(sizeof(array) / sizeof((array)[0])))
#define PIN(n, floor, ceiling) ((n) < (floor) ? (floor) : (n) > (ceiling) ? (ceiling) : (n))
typedef unsigned short word;
enum { HDR_CALIBRATION_PEAK, HDR_CALIBRATION_PAPER_WHITE };
enum { SOUND_FORWARD };
#include "functions.inc"

struct widget_instance
{
	struct widget_instance *parent, *child, *next, *previous, *focused_child;
	char const *name;
	short type, vertical_offset;
	union { struct { short selected_index; word number_of_items; } list; } parameters;
	boolean visible;
};

/* the settings: those named, any other its row's first choice */
static struct { char const *key; char value[24]; char const *standard; int writes; } settings[] =
{
	{ "display.hdr", "true", "false" }, { "display.hdr_output", "true", "false" },
	{ "display.hdr_tone_mapping", "aces", "neutral" }, { "display.hdr_paper_white", "203", "0" },
	{ "display.hdr_peak_brightness", "1000", "0" }, { "display.vsync", "true", "false" }, { "display.fov", "100", "0" },
};
static int writes, applied, closed, rows_left = 1000;

static int setting_index(char const *key)
{
	int index;

	for (index = 0; index < NUMBEROF(settings) && strcmp(settings[index].key, key); index++)
		;
	return index;
}
static boolean setting_text(char const *key, char *text, int size, boolean defaults)
{
	int index = setting_index(key);

	if (index == NUMBEROF(settings))
		return FALSE;
	snprintf(text, size, "%s", defaults ? settings[index].standard : settings[index].value);
	return TRUE;
}
static boolean setting_write(char const *key, char const *value)
{
	int index = setting_index(key);

	CHECK(index < NUMBEROF(settings), "%s written", key);
	snprintf(settings[index].value, sizeof(settings[index].value), "%s", value);
	settings[index].writes++;
	writes++;
	return TRUE;
}
#define SAVED(key) settings[setting_index(key)].value
#define WRITES(key) settings[setting_index(key)].writes

int platform_display_resolutions(long *widths, long *heights, int maximum) { return 0; }
int platform_window_sizes(long *widths, long *heights, int maximum) { return 0; }
static void platform_display_apply(void) { applied++; }
static int platform_ten_bit_color_offered(void) { return 0; }
static int halo_hdr_calibration_available(void) { return 1; }
static int shown_paper, shown_peak;
static void halo_hdr_calibration_show(int pattern, int paper_white, int peak_brightness)
{
	shown_paper = paper_white;
	shown_peak = peak_brightness;
}
static void ui_play_audio_feedback_sound(int sound) { }
static void ui_widget_port_go_back(struct widget_instance *widget) { closed++; }
static boolean pc_menu_custom_reticle_size(char *value, char *label, unsigned int capacity) { return FALSE; }
static boolean pc_menu_custom_draw_distance(char *value, unsigned int capacity) { return FALSE; }

/* a widget before another of its parent's (NULL: the last) */
static struct widget_instance *widget_new(struct widget_instance *parent, struct widget_instance *before,
	char const *name, short type)
{
	struct widget_instance *widget = calloc(1, sizeof(*widget)), *last;

	widget->name = name;
	widget->type = type;
	widget->parent = parent;
	widget->next = before;
	if (before)
		widget->previous = before->previous;
	else if (parent)
	{
		for (last = parent->child; last && last->next; last = last->next)
			;
		widget->previous = last;
	}
	if (before)
		before->previous = widget;
	if (widget->previous)
		widget->previous->next = widget;
	else if (parent)
		parent->child = widget;
	return widget;
}
static void ui_widget_delete(struct widget_instance *widget)
{
	while (widget->child)
		ui_widget_delete(widget->child);
	if (widget->previous)
		widget->previous->next = widget->next;
	else
		widget->parent->child = widget->next;
	if (widget->next)
		widget->next->previous = widget->previous;
	free(widget);
}
struct widget_instance *ui_widget_port_inject_row(struct widget_instance *source, struct widget_instance *before,
	short vertical_offset, wchar_t const *label, wchar_t const *description, wchar_t const *const *values,
	short value_count)
{
	struct widget_instance *row, *spinner;

	if (!rows_left)
		return NULL;
	rows_left--;
	row = widget_new(source->parent, before, source->name, 0);
	widget_new(row, NULL, "label", 1);
	spinner = widget_new(row, NULL, "spinner", 2);
	spinner->parameters.list.number_of_items = value_count;
	return row;
}
#include "video.inc"

static struct widget_instance *screen, *list, *cancel, *ok, *defaults;

static struct widget_instance *spinner_of(short choice)
{
	struct widget_instance *spinner = video_choice_spinner(list, choice);

	CHECK(spinner != NULL, "%s has no row on the page", video_rows[choice].key);
	return spinner;
}
static char const *shown(short choice)
{
	return video_choices[choice].real[spinner_of(choice)->parameters.list.selected_index];
}
static void choose(short choice, char const *value)
{
	short index;

	for (index = 0; index < video_choices[choice].count && strcmp(video_choices[choice].real[index], value); index++)
		;
	CHECK(index < video_choices[choice].count, "%s has no %s", video_rows[choice].key, value);
	spinner_of(choice)->parameters.list.selected_index = index;
}
static void open_page(short page)
{
	CHECK(pc_menu_video_open(video_entries[page - 1]), "no row opens page %d", page);
	video_pages_update(list);
	CHECK(video_page == page, "on page %d, not %d", video_page, page);
}
/* a button pressed, by the function its event reaches (custom_edition_menu_events.inl): whether the button's own
back or widget is stopped */
static boolean press(struct widget_instance *button)
{
	boolean deleted = FALSE;

	if (button == cancel)
		return pc_menu_video_back(button);
	CHECK(pc_menu_video_function(button, button == ok ? _halo_pc_function_video_ok : _halo_pc_function_video_defaults,
		&deleted) == TRUE, "the button does nothing");
	return deleted;
}
static void check_calibration(char const *peak, char const *paper)
{
	CHECK(!strcmp(shown(V_PEAK), peak) && !strcmp(shown(V_PAPER), paper), "shows %s and %s, not %s and %s",
		shown(V_PEAK), shown(V_PAPER), peak, paper);
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct widget_instance *bar, *row;
	boolean deleted = FALSE;

	screen = widget_new(NULL, NULL, "video_settings_screen", 0);
	list = widget_new(screen, NULL, "video_options_menu", 3);
	widget_new(list, NULL, "op_resolution", 0);
	row = widget_new(list, NULL, "op_specular", 0);
	widget_new(row, NULL, "spinner", 2);
	bar = widget_new(list, NULL, "video_button_bar", 3);
	defaults = widget_new(bar, NULL, "button_defaults", 1);
	ok = widget_new(bar, NULL, "button_ok", 1);
	cancel = widget_new(bar, NULL, "button_cancel", 1);
	CHECK(pc_menu_video_function(list, _halo_pc_function_video_init, &deleted) == TRUE, "Video Setup does not open");

	/* the HDR page left with choices not saved: HDR off, another curve and Paper White */
	open_page(VIDEO_HDR);
	choose(V_HDR, "false");
	choose(V_TONE, "reinhard");
	choose(V_PAPER, "250");
	open_page(VIDEO_CALIBRATION);
	check_calibration("1000", "250");

	CASE("cancel")
	{
		choose(V_PEAK, "600");
		choose(V_PAPER, "100");
		video_pages_update(list);
		CHECK(shown_peak == 600 && shown_paper == 100, "the pattern is not at the values shown");
		CHECK(press(cancel) && video_page == VIDEO_HDR, "Cancel does not go back to the HDR page");
		check_calibration("1000", "250");
		CHECK(!strcmp(shown(V_HDR), "false") && !strcmp(shown(V_TONE), "reinhard"), "the HDR page's choices were lost");
		/* Defaults, then Cancel */
		open_page(VIDEO_CALIBRATION);
		press(defaults);
		check_calibration("0", "0");
		press(cancel);
		check_calibration("1000", "250");
		CHECK(!writes && !applied, "Cancel saved something");
		/* the page's own OK saves what it had, and nothing of the calibration's */
		CHECK(press(ok) && video_page == VIDEO_MAIN, "OK does not go back to the main page");
		CHECK(writes == 3 && !strcmp(SAVED("display.hdr"), "false") && !strcmp(SAVED("display.hdr_tone_mapping"), "reinhard") &&
			!strcmp(SAVED("display.hdr_paper_white"), "250"), "%d saved", writes);
		CHECK(!press(cancel), "Cancel on the main page does not leave Video Setup");
		press(ok);
		CHECK(closed == 1 && writes == 3, "OK on the main page saved again, or does not leave Video Setup");
	}
	else CASE("defaults")
	{
		press(defaults);
		check_calibration("0", "0");
		CHECK(!writes, "Defaults saved something");
		CHECK(press(ok) && video_page == VIDEO_HDR, "OK does not go back to the HDR page");
		CHECK(writes == 2 && applied == 1 && !strcmp(SAVED("display.hdr_peak_brightness"), "0") &&
			!strcmp(SAVED("display.hdr_paper_white"), "0"), "Defaults and OK saved %d settings", writes);
		CHECK(!strcmp(SAVED("display.hdr"), "true") && !strcmp(SAVED("display.vsync"), "true") &&
			!strcmp(SAVED("display.fov"), "100"), "a setting of another page was reset");
		/* what the HDR page had not saved is there still, and not saved */
		check_calibration("0", "0");
		CHECK(!strcmp(shown(V_HDR), "false") && !strcmp(shown(V_TONE), "reinhard"), "the HDR page's choices were lost");
		press(ok);
		CHECK(writes == 4 && WRITES("display.hdr") == 1 && WRITES("display.hdr_tone_mapping") == 1,
			"the HDR page's OK does not save them");
	}
	else CASE("ok")
	{
		choose(V_PEAK, "600");
		press(ok);
		/* (Paper White too: chosen on the HDR page, shown and accepted here) */
		CHECK(writes == 2 && !strcmp(SAVED("display.hdr_peak_brightness"), "600") &&
			!strcmp(SAVED("display.hdr_paper_white"), "250"), "OK saved %d settings", writes);
		check_calibration("600", "250");
		press(cancel);
		CHECK(writes == 2 && video_page == VIDEO_MAIN, "the HDR page's Cancel saved something");
		open_page(VIDEO_HDR);
		open_page(VIDEO_CALIBRATION);
		press(ok);
		CHECK(writes == 2 && applied == 1, "OK with nothing changed saved something");
	}
	else CASE("whole-screen")
	{
		/* another page's Defaults and OK are for all of Video Setup, as they were */
		press(cancel);
		press(defaults);
		CHECK(!strcmp(shown(V_HDR), "false") && !strcmp(shown(V_TONE), "neutral"), "the HDR page's Defaults changed");
		press(ok);
		CHECK(!strcmp(SAVED("display.vsync"), "false") && !strcmp(SAVED("display.fov"), "0") &&
			!strcmp(SAVED("display.hdr_peak_brightness"), "0") && writes == 7, "saved %d settings, not all", writes);
	}
	else CASE("no-memory")
	{
		/* the HDR page cannot be made: the calibration stays, as it was, and nothing it shows is held */
		choose(V_PEAK, "600");
		rows_left = 3;
		CHECK(press(cancel) && video_page == VIDEO_CALIBRATION, "left with half a page");
		check_calibration("600", "250");
		rows_left = 1000;
		press(cancel);
		check_calibration("1000", "250");
	}
	else
		CHECK(0, "unknown case %s", case_name);
	return 0;
}
