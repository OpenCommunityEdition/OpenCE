#include "harness.h"
#define modern_shadows_soft_available() 1
#include <wchar.h>
/* Draw Distance's rows, Custom Edition's Video Setup's and the main menu's
Graphics screen's, with the distance config.toml has: shown, kept by OK, and
1024 written by Defaults */

#define V_DRAW 0
#define V_PAPER 1 /* (no row here) */
#define V_PEAK 2
#define VIDEO_CHOICES 1
#define VIDEO_MAX 64
#include "choice.inc"
static struct video_choice video_choices[VIDEO_CHOICES];
enum { VIDEO_MAIN, VIDEO_CALIBRATION };
static short video_page = VIDEO_MAIN, video_places[VIDEO_CHOICES];
static const struct { char const *key; } video_rows[] = {{"display.draw_distance"}};
static char current[24];
static int writes;

struct halo_menu_widget { char const *setting, *strings, *values; };
#define MAXIMUM_STRINGS 64
#define allocate(size) calloc(1, size)
#define platform_audio_devices(recording,names,max) 0
#define platform_window_sizes(widths,heights,max) 0
#define platform_display_resolutions(widths,heights,max) 0
#include "setting.inc"

/* (menu_functions.c's matching ignores case; Windows has no strcasecmp) */
static int harness_stricmp(char const *a, char const *b)
{
	while (*a && (*a | 32) == (*b | 32))
		a++, b++;
	return (*a | 32) - (*b | 32);
}
#define _stricmp harness_stricmp

static boolean setting_text(char const *key, char *text, unsigned int size, boolean defaults)
{
	CHECK(!strcmp(key, "display.draw_distance"), "unexpected setting %s", key);
	snprintf(text, size, "%s", defaults ? "1024" : current);
	return TRUE;
}

static void setting_write(char const *key, char const *value)
{
	CHECK(!strcmp(key, "display.draw_distance"), "unexpected save of %s", key);
	snprintf(current, sizeof(current), "%s", value);
	writes++;
}

static void platform_display_apply(void) {}
static int config_text(char const *key, char *out, unsigned int capacity)
{
	if (strcmp(key, "display.draw_distance"))
		return FALSE;
	return setting_text(key, out, capacity, FALSE);
}
#include "menu.inc"

static void check_distance(char const *value, wchar_t const *label, short count)
{
	struct video_choice *row = &video_choices[V_DRAW];
	struct halo_menu_widget spinner = {"display.draw_distance",
#include "spinner.inc"
	};
	struct pc_menu_setting setting;
	char const *labels[MAXIMUM_STRINGS], *values[MAXIMUM_STRINGS];
	short index;

	memset(row, 0, sizeof(*row));
	memset(&setting, 0, sizeof(setting));
	snprintf(current, sizeof(current), "%s", value);
	writes = 0;
	video_draw_distance_choices(row);
	video_values_read(FALSE);
	CHECK(row->count == count && !wcscmp(row->shown[row->value], label), "Custom Edition's row shows %s wrongly", value);
	CHECK(spinner_split(&spinner, FALSE, labels) == count && spinner_split(&spinner, TRUE, values) == count,
		"the main menu's choices are not Custom Edition's for %s", value);
	setting.value_count = count;
	for (index = 0; index < count; index++)
	{
		wchar_t wide[24];

		mbstowcs(wide, labels[index], 24);
		CHECK(!wcscmp(wide, row->shown[index]) && !strcmp(values[index], row->real[index]),
			"the main menu's and Custom Edition's choice %d differ for %s", index, value);
		setting.values[index] = values[index];
	}
	CHECK(setting_value_index(&setting, value) == row->value, "the main menu shows another choice for %s", value);
	CHECK(setting_value_index(&setting, "1024") == 0, "the main menu's Defaults is not Default for %s", value);
	for (index = 0; index < count; index++)
	{
		free((void *)labels[index]);
		free((void *)values[index]);
	}
	/* (OK with the row as it was, as when another row changed) */
	video_save();
	CHECK(!writes && !strcmp(current, value), "OK changed %s", value);
	video_values_read(TRUE);
	video_save();
	CHECK(!strcmp(current, "1024") && writes == (strcmp(value, "1024") ? 1 : 0),
		"Defaults and OK did not write 1024 over %s", value);
}

int main(void)
{
	check_distance("1024", L"DEFAULT", 3);
	check_distance("2048", L"MEDIUM", 3);
	check_distance("4096", L"HIGH", 3);
	check_distance("1536", L"1536", 4);
	check_distance("8192", L"8192", 4);
	check_distance("256", L"256", 4);
	return 0;
}
