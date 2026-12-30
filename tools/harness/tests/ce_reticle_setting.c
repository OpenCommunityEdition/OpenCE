#include "harness.h"
#define modern_shadows_soft_available() 1
#include <wchar.h>

#define V_RETICLE 0
#define V_PAPER 1 /* (no row here) */
#define V_PEAK 2
#define VIDEO_CHOICES 1
#define VIDEO_MAX 64
#include "choice.inc"
static struct video_choice video_choices[VIDEO_CHOICES];
enum { VIDEO_MAIN, VIDEO_CALIBRATION };
static short video_page = VIDEO_MAIN, video_places[VIDEO_CHOICES];
static const struct { char const *key; } video_rows[] = {{"display.reticle_scale"}};
static char current[24];
static int writes;

struct halo_menu_widget { char const *setting, *strings, *values; };
#define MAXIMUM_STRINGS 64
#define allocate(size) calloc(1, size)
#define platform_audio_devices(recording,names,max) 0
#define platform_window_sizes(widths,heights,max) 0
#define platform_display_resolutions(widths,heights,max) 0

static boolean setting_text(char const *key, char *text, unsigned int size, boolean defaults)
{
	CHECK(!strcmp(key, "display.reticle_scale"), "unexpected setting");
	snprintf(text, size, "%s", defaults ? "0.0" : current);
	return TRUE;
}

static void setting_write(char const *key, char const *value)
{
	CHECK(!strcmp(key, "display.reticle_scale"), "unexpected save");
	snprintf(current, sizeof(current), "%s", value);
	writes++;
}

static void platform_display_apply(void) {}
static int config_text(char const *key, char *out, unsigned int capacity)
{
	return setting_text(key, out, capacity, FALSE);
}
#include "menu.inc"

static void check_size(char const *value, wchar_t const *label, short count)
{
	struct video_choice *row = &video_choices[V_RETICLE];
	struct halo_menu_widget spinner = {"display.reticle_scale",
#include "spinner.inc"
	};
	char const *labels[MAXIMUM_STRINGS], *values[MAXIMUM_STRINGS];
	short index;

	memset(row, 0, sizeof(*row));
	snprintf(current, sizeof(current), "%s", value);
	writes = 0;
	video_reticle_choices(row);
	video_values_read(FALSE);
	CHECK(row->count == count && !wcscmp(row->shown[row->value], label), "wrong display for %s", value);
	CHECK(spinner_split(&spinner, FALSE, labels) == count && spinner_split(&spinner, TRUE, values) == count,
		"main menu label and value counts must agree");
	for (index = 0; index < count; index++)
	{
		wchar_t wide[24];
		mbstowcs(wide, labels[index], 24);
		CHECK(!wcscmp(wide, row->shown[index]) && !strcmp(values[index], row->real[index]),
			"main menu and CE menu disagree at index %d for %s", index, value);
		free((void *)labels[index]);
		free((void *)values[index]);
	}
	video_save();
	CHECK(!writes && !strcmp(current, value), "opening and saving changed %s", value);
	video_values_read(TRUE);
	video_save();
	CHECK(writes == 1 && !strcmp(current, "0"), "Defaults did not save Match FOV for %s", value);
}

int main(void)
{
	check_size("1.25", L"125%", 18);
	check_size("0.25", L"25%", 18);
	check_size("4", L"400%", 18);
	check_size("1.2", L"120%", 17);
	return 0;
}
