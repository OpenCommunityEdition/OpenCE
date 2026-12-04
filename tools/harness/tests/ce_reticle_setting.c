#include "harness.h"
#include <wchar.h>

#define V_RETICLE 0
#define VIDEO_CHOICES 1
#define VIDEO_MAX 64
#include "choice.inc"
static struct video_choice video_choices[VIDEO_CHOICES];
static const struct { char const *key; } video_rows[] = {{"display.reticle_scale"}};
static char current[24];
static int writes;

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
#include "menu.inc"

static void check_size(char const *value, wchar_t const *label, short count)
{
	struct video_choice *row = &video_choices[V_RETICLE];

	memset(row, 0, sizeof(*row));
	video_choice_add(row, "MATCH FOV", "0");
	video_choice_add(row, "120%", "1.2");
	snprintf(current, sizeof(current), "%s", value);
	writes = 0;
	video_values_read(FALSE);
	CHECK(row->count == count && !wcscmp(row->shown[row->value], label), "wrong display for %s", value);
	video_save();
	CHECK(!writes && !strcmp(current, value), "opening and saving changed %s", value);
	video_values_read(TRUE);
	video_save();
	CHECK(writes == 1 && !strcmp(current, "0"), "Defaults did not save Match FOV for %s", value);
}

int main(void)
{
	check_size("1.25", L"125%", 3);
	check_size("0.25", L"25%", 3);
	check_size("4", L"400%", 3);
	check_size("1.2", L"120%", 2);
	return 0;
}
