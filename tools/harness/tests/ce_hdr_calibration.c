#include "harness.h"
/* Video Setup in a Custom Edition map (custom_edition_menu_settings.inl):
the HDR page's row for the calibration, there only with an HDR display, the
page it opens, whose patterns take the values shown, and the way back */

#include <stdlib.h>
#define NUMBEROF(array) ((short)(sizeof(array) / sizeof((array)[0])))
enum { V_HDR, V_OUTPUT, V_TONE, V_PAPER, V_PEAK, V_MENUS, V_MENU_STYLE, VIDEO_CHOICES };
#include "pages.inc"
enum { HDR_CALIBRATION_PEAK, HDR_CALIBRATION_PAPER_WHITE };

struct widget_instance
{
	struct widget_instance *parent, *child, *next, *previous, *focused_child;
	struct { struct { short selected_index; } list; } parameters;
	boolean visible;
};
struct video_choice
{
	short count, value, loaded;
	/* (one past the count, which must not be read) */
	char const *real[4];
};
static struct video_choice video_choices[VIDEO_CHOICES] =
{
	[V_PAPER] = { 3, 0, 0, { "0", "100", "203", "999" } },
	[V_PEAK] = { 3, 0, 0, { "0", "800", "1000", "9999" } },
};
static struct { char const *key; } video_rows[VIDEO_CHOICES] =
{
	[V_HDR] = { "hdr" }, [V_OUTPUT] = { "output" }, [V_TONE] = { "tone" }, [V_PAPER] = { "paper" }, [V_PEAK] = { "peak" },
	[V_MENUS] = { "menus" }, [V_MENU_STYLE] = { "style" },
};
static char const *paper_text = "0", *peak_text = "0";
static boolean setting_text(char const *key, char *text, int size, boolean defaults)
{
	snprintf(text, size, "%s", defaults ? "0" : !strcmp(key, "paper") ? paper_text : !strcmp(key, "peak") ? peak_text : "999");
	return TRUE;
}
static short video_page;
static struct widget_instance *video_entries[VIDEO_ENTRIES];
static struct widget_instance *ce_video_list;
static short video_places[VIDEO_CHOICES];
enum { SOUND_FORWARD };
static void ui_play_audio_feedback_sound(int sound) { }
static void video_display_update(struct widget_instance *list) { }
static struct widget_instance spinners[VIDEO_CHOICES];
static int available, captured, builds, built_page, built_focus;
static int shows, pattern_shown, paper_shown, peak_shown;

static struct widget_instance *video_choice_spinner(struct widget_instance *list, short choice)
{
	return choice == V_PAPER || choice == V_PEAK ? &spinners[choice] : NULL;
}
static void video_capture(struct widget_instance *list) { captured++; }
static boolean video_build(struct widget_instance *list, short page, short focus)
{
	builds++;
	built_page = page;
	built_focus = focus;
	return TRUE;
}
static int halo_hdr_calibration_available(void) { return available; }
static void halo_hdr_calibration_show(int pattern, int paper_white, int peak_brightness)
{
	shows++;
	pattern_shown = pattern;
	paper_shown = paper_white;
	peak_shown = peak_brightness;
}
#include "calibration.inc"

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";
	/* (more than either page's rows, the last the buttons' bar) */
	struct widget_instance list = { NULL }, rows[8] = { { NULL } }, entry = { NULL };
	int index;

	list.child = &rows[0];
	for (index = 0; index < 8; index++)
	{
		rows[index].parent = &list;
		rows[index].previous = index ? &rows[index - 1] : NULL;
		rows[index].next = index < 7 ? &rows[index + 1] : NULL;
	}
	if (!strcmp(name, "row"))
	{
		video_page = VIDEO_HDR;
		list.focused_child = &rows[2];
		video_hdr_update(&list);
		CHECK(!builds, "made again with nothing changed");
		/* HDR turned on in Windows, a setting's row with the focus, then the buttons */
		available = 1;
		video_hdr_update(&list);
		CHECK(builds == 1 && captured == 1 && built_page == VIDEO_HDR && built_focus == 2, "the focus moved off a setting");
		list.focused_child = &rows[VIDEO_CALIBRATION_PLACE];
		video_hdr_update(&list);
		CHECK(builds == 2 && built_focus == VIDEO_CALIBRATION_PLACE + 1, "the focus moved off the buttons");
		video_entries[VIDEO_CALIBRATION - 1] = &entry;
		video_hdr_update(&list);
		CHECK(builds == 2, "made again with the row there");
		/* and off: the row goes, the focus to the one before it */
		available = 0;
		video_hdr_update(&list);
		CHECK(builds == 3 && captured == 3 && built_focus == VIDEO_CALIBRATION_PLACE - 1, "the focus is on a removed row");
		list.focused_child = &rows[VIDEO_CALIBRATION_PLACE + 1];
		video_hdr_update(&list);
		CHECK(built_focus == VIDEO_CALIBRATION_PLACE, "the focus moved off the buttons");
	}
	else if (!strcmp(name, "pattern"))
	{
		spinners[V_PEAK].parameters.list.selected_index = 1;
		spinners[V_PAPER].parameters.list.selected_index = 2;
		list.focused_child = &rows[0];
		video_calibration_update(&list);
		CHECK(shows == 1 && pattern_shown == HDR_CALIBRATION_PEAK, "not the peak's pattern on its row");
		CHECK(peak_shown == 800 && paper_shown == 203, "shown at %d and %d", peak_shown, paper_shown);
		list.focused_child = &rows[1];
		spinners[V_PEAK].parameters.list.selected_index = 0;
		video_calibration_update(&list);
		CHECK(pattern_shown == HDR_CALIBRATION_PAPER_WHITE && peak_shown == 0, "not paper white's pattern on its row");
		list.focused_child = &rows[2];
		video_calibration_update(&list);
		CHECK(shows == 3 && pattern_shown == HDR_CALIBRATION_PAPER_WHITE, "the buttons changed the pattern");
		spinners[V_PEAK].parameters.list.selected_index = NONE;
		spinners[V_PAPER].parameters.list.selected_index = 3;
		video_calibration_update(&list);
		CHECK(!peak_shown && !paper_shown, "a value read outside the choices");
	}
	else if (!strcmp(name, "between"))
	{
		peak_text = "850";
		paper_text = "203";
		video_values_read(FALSE);
		CHECK(video_choices[V_PEAK].value == 1 && video_choices[V_PEAK].loaded == 1, "850 is not shown as 800");
		CHECK(video_choices[V_PAPER].value == 2, "a choice's own number is not shown as it");
		CHECK(!video_choices[V_TONE].value, "another setting took a near number");
		peak_text = "5000";
		paper_text = "1";
		video_values_read(FALSE);
		CHECK(video_choices[V_PEAK].value == 2, "past the choices, not the last");
		CHECK(video_choices[V_PAPER].value == 1, "a low number is shown as AUTO");
		peak_text = "0";
		paper_text = "?";
		video_values_read(FALSE);
		CHECK(!video_choices[V_PEAK].value && !video_choices[V_PAPER].value, "AUTO is not shown as AUTO");
		video_values_read(TRUE);
		CHECK(!video_choices[V_PEAK].value, "the default is not AUTO");
	}
	else if (!strcmp(name, "back"))
	{
		video_page = VIDEO_CALIBRATION;
		video_leave(&list);
		CHECK(built_page == VIDEO_HDR && built_focus == VIDEO_CALIBRATION_PLACE, "not back to the calibration's row");
		video_page = VIDEO_HDR;
		video_leave(&list);
		CHECK(built_page == VIDEO_MAIN && built_focus == VIDEO_HDR - 1, "not back to HDR's row");
		video_page = VIDEO_EFFECTS;
		video_leave(&list);
		CHECK(built_page == VIDEO_MAIN && built_focus == VIDEO_EFFECTS - 1, "not back to the page's row");
	}
	else if (!strcmp(name, "frame"))
	{
		/* each frame's update: the page with the focus's own part, for Video Setup's list alone */
		video_page = VIDEO_CALIBRATION;
		list.focused_child = &rows[1];
		video_pages_update(&list);
		CHECK(!shows, "another list's");
		ce_video_list = &list;
		video_pages_update(&list);
		CHECK(shows == 1 && pattern_shown == HDR_CALIBRATION_PAPER_WHITE, "the calibration's page shows no pattern");
		video_page = VIDEO_HDR;
		available = 1;
		video_pages_update(&list);
		CHECK(shows == 1 && builds == 1 && built_page == VIDEO_HDR, "the HDR page does not take the calibration's row");
		/* A on the row, which steps its spinner */
		video_entries[VIDEO_CALIBRATION - 1] = &entry;
		entry.parameters.list.selected_index = 1;
		video_pages_update(&list);
		CHECK(builds == 2 && built_page == VIDEO_CALIBRATION, "the row does not open the calibration");
	}
	else
		CHECK(0, "unknown case %s", name);
	return 0;
}
