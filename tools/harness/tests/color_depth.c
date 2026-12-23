#include "harness.h"
#include <stdbool.h>
/* display.color_depth: the window's pixels by the settings and the display
(sdl_platform.c), the window of 8 bits where the driver refuses more, when
the menus show the row, and the back buffer's format (d3d8_gl.c) */

typedef int BOOL;
typedef unsigned int GLenum;
typedef unsigned long long Uint64;
#define GL_RGBA8 0x8058
#define GL_RGBA16 0x805B
#define GL_RGBA16F 0x881A
enum
{
	SDL_GL_FLOATBUFFERS, SDL_GL_RED_SIZE, SDL_GL_GREEN_SIZE, SDL_GL_BLUE_SIZE, SDL_GL_ALPHA_SIZE,
	NUMBER_OF_ATTRIBUTES
};

static long depth;
static int hdr_on, display_bits, asked;
static int attributes[NUMBER_OF_ATTRIBUTES];
static Uint64 ticks;
static int destroyed;
static int window_storage;
static void *platform_window;
typedef unsigned int SDL_DisplayID;
typedef unsigned int SDL_WindowID;
typedef struct { int x, y; } SDL_Point;
typedef struct { int w, h; } SDL_DisplayMode;
static SDL_DisplayID display = 1, pointer;
static int other_bits, moves, ignore_move, modes;
static SDL_WindowID window_id = 1;
enum { _display_mode_fullscreen = 1 };
static int platform_display_mode(void) { return _display_mode_fullscreen; }
static void platform_resolution_setting(long *w, long *h) { *w = 1280; *h = 720; }
static SDL_WindowID SDL_GetWindowID(void *window) { return window_id; }
static SDL_DisplayID SDL_GetDisplayForWindow(void *window) { return display; }
static const SDL_DisplayMode *SDL_GetDesktopDisplayMode(SDL_DisplayID id) { return NULL; }
static int SDL_GetClosestFullscreenDisplayMode(SDL_DisplayID id, int w, int h, float hz, bool high, SDL_DisplayMode *mode)
{
	mode->w = w;
	mode->h = h;
	return TRUE;
}
static void SDL_SetWindowFullscreenMode(void *window, const SDL_DisplayMode *mode)
{
	CHECK(mode && mode->w == 1280 && mode->h == 720, "lost the selected resolution");
	modes++;
}
static void SDL_GetGlobalMouseState(float *x, float *y) { *x = 1; *y = 2; }
static SDL_DisplayID SDL_GetDisplayForPoint(const SDL_Point *point) { return pointer; }
#define SDL_WINDOWPOS_CENTERED_DISPLAY(id) (id)
static int SDL_SetWindowPosition(void *window, int x, int y)
{
	CHECK(x == y && x == (int)pointer, "wrong display");
	moves++;
	if (!ignore_move)
		display = pointer;
	return TRUE;
}
static int SDL_SyncWindow(void *window) { return TRUE; }
#define SDL_SetError(...) ((void)0)

static long config_integer(const char *name)
{
	CHECK(!strcmp(name, "display.color_depth"), "unexpected setting %s", name);
	return depth;
}
static BOOL config_boolean(const char *name)
{
	CHECK(!strcmp(name, "display.hdr") || !strcmp(name, "display.hdr_output"), "unexpected setting %s", name);
	return hdr_on;
}
static int platform_display_color_bits(SDL_DisplayID id) { asked++; return id == 1 ? display_bits : other_bits; }
static Uint64 SDL_GetTicks(void) { return ticks; }
static const char *SDL_GetError(void) { return "refused"; }
static void SDL_GL_SetAttribute(int attribute, int value) { attributes[attribute] = value; }
static void SDL_DestroyWindow(void *window) { destroyed++; }
#define platform_log(...) ((void)0)

#include "window.inc"

struct widget_instance
{
	const char *name;
	struct widget_instance *parent, *child, *next, *previous, *focused_child;
	boolean visible;
	struct { struct { short selected_index; } list; } parameters;
};
#include "menu.inc"

enum { V_DEPTH, VIDEO_DISPLAY };
static short video_places[1] = { 1 };
static int captured, rebuilt, focus;
static struct widget_instance *video_choice_spinner(struct widget_instance *list, short choice)
{
	return video_places[choice] == NONE ? NULL : named(list, "color_depth_spinner", 0);
}
static void video_capture(struct widget_instance *list) { captured++; }
static int video_build(struct widget_instance *list, short page, short index)
{
	CHECK(page == VIDEO_DISPLAY && captured == rebuilt + 1, "other display choices lost");
	rebuilt++;
	focus = index;
	return TRUE;
}
#include "ce.inc"

static struct { BOOL active, ten_bit_window, dithering; } hdr;
#include "format.inc"

static int color_for(long setting, int bits, int hdr_output)
{
	depth = setting;
	display_bits = bits;
	hdr_on = hdr_output;
	platform_window_color = platform_window_color_setting();
	if (platform_window_color == _window_color_10_bit && !platform_ten_bit_window_place())
		platform_window_color_refused();
	return platform_window_color;
}

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";

	platform_window = &window_storage;
	if (!strcmp(name, "web"))
	{
		depth = 10;
		CHECK(!platform_ten_bit_color_offered(), "web offered a saved desktop setting");
		CHECK(platform_window_color_setting() == _window_color_8_bit, "web requested 10 bits");
	}
	else if (!strcmp(name, "window"))
	{
		CHECK(color_for(8, 10, 0) == _window_color_8_bit, "10 bits without the setting");
		CHECK(color_for(10, 10, 0) == _window_color_10_bit, "no 10 bits on a 10-bit display");
		CHECK(color_for(10, 12, 0) == _window_color_10_bit, "no 10 bits on a 12-bit display");
		CHECK(color_for(10, 0, 0) == _window_color_10_bit, "not tried where the display does not say");
		CHECK(color_for(10, 8, 0) == _window_color_8_bit, "10 bits on an 8-bit display");
		CHECK(color_for(10, 10, 1) == _window_color_float, "HDR's window taken by 10 bits");
	}
	else if (!strcmp(name, "displays"))
	{
		pointer = 2;
		other_bits = 10;
		CHECK(color_for(8, 8, 0) == _window_color_8_bit && !moves, "stock window moved");
		CHECK(color_for(10, 10, 0) == _window_color_10_bit && !moves, "left a suitable display");
		CHECK(color_for(10, 0, 0) == _window_color_10_bit && !moves, "moved on unknown output");
		CHECK(color_for(10, 8, 0) == _window_color_10_bit && display == 2, "ignored the pointer display");
		pointer = 1;
		CHECK(color_for(10, 8, 0) == _window_color_10_bit && moves == 1, "ignored actual launch display");
		display = 1;
		pointer = 2;
		ignore_move = TRUE;
		CHECK(color_for(10, 8, 0) == _window_color_8_bit && moves == 2, "ignored a refused move");
		platform_window = &window_storage;
		other_bits = 0;
		CHECK(color_for(10, 8, 0) == _window_color_8_bit && moves == 2, "moved without known support");
	}
	else if (!strcmp(name, "refused"))
	{
		platform_fullscreen_kind_apply();
		platform_fullscreen_kind_apply();
		CHECK(modes == 1, "unchanged window mode reapplied");
		platform_window_color = _window_color_10_bit;
		platform_window_color_attributes(platform_window_color);
		CHECK(attributes[SDL_GL_RED_SIZE] == 10 && attributes[SDL_GL_BLUE_SIZE] == 10 &&
			attributes[SDL_GL_ALPHA_SIZE] == 0 && !attributes[SDL_GL_FLOATBUFFERS], "not a 10-bit window's attributes");
		CHECK(platform_window_color_refused(), "a refused window was not made again");
		CHECK(destroyed == 1 && !platform_window, "the refused window was kept");
		CHECK(platform_window_color == _window_color_8_bit && attributes[SDL_GL_RED_SIZE] == 8 &&
			attributes[SDL_GL_ALPHA_SIZE] == 8, "the window made again has not 8 bits");
		CHECK(!platform_window_color_refused(), "an 8-bit window that fails is tried for ever");
		/* (SDL may reuse the address of a window it just destroyed) */
		window_id++;
		platform_window = &window_storage;
		platform_fullscreen_kind_apply();
		CHECK(modes == 2, "the fallback window lost exclusive fullscreen");
	}
	else if (!strcmp(name, "menu"))
	{
		struct widget_instance list = { "options_menu" }, previous = { "op_interpolation" };
		struct widget_instance row = { "op_color_depth" }, spinner = { "color_depth_spinner" }, bar = { "button_bar" };

		list.child = row.previous = &previous;
		previous.parent = row.parent = &list;
		previous.next = list.focused_child = spinner.parent = &row;
		row.child = &spinner;
		row.next = &bar;
		bar.parent = &list;
		depth = 8;
		display_bits = 10;
		other_bits = 8;
		color_depth_row_show(&list);
		CHECK(row.visible, "missing on a 10-bit display");
		display = 2;
		spinner.parameters.list.selected_index = 1;
		color_depth_row_show(&list);
		CHECK(row.visible && list.focused_child == &row, "pending choice hidden");
		video_display_update(&list);
		CHECK(!rebuilt, "Custom Edition dropped the pending choice");
		spinner.parameters.list.selected_index = 0;
		video_display_update(&list);
		CHECK(rebuilt == 1 && focus == 0, "Custom Edition kept focus on the removed row");
		color_depth_row_show(&list);
		CHECK(!row.visible && list.focused_child == &previous, "focus stayed on a hidden row");
		display = 1;
		color_depth_row_show(&list);
		CHECK(row.visible, "display change ignored until the cache expired");
		video_places[V_DEPTH] = NONE;
		list.focused_child = previous.next = &bar;
		video_display_update(&list);
		CHECK(rebuilt == 2 && focus == 2, "Custom Edition moved focus off the buttons");
	}
	else if (!strcmp(name, "offered"))
	{
		depth = 8;
		display_bits = 8;
		CHECK(!platform_ten_bit_color_offered(), "offered on an 8-bit display");
		display_bits = 10;
		ticks = 100;
		CHECK(!platform_ten_bit_color_offered() && asked == 1, "the system asked every frame");
		ticks = 5000;
		CHECK(platform_ten_bit_color_offered(), "not offered on a 10-bit display");
		display_bits = 0;
		ticks = 10000;
		CHECK(platform_ten_bit_color_offered(), "not offered where the display does not say");
		display_bits = 8;
		ticks = 15000;
		CHECK(!platform_ten_bit_color_offered(), "still offered once the display has 8 bits");
		depth = 10;
		CHECK(platform_ten_bit_color_offered(), "10 bits cannot be turned off again");
	}
	else if (!strcmp(name, "format"))
	{
		CHECK(back_buffer_format() == GL_RGBA8, "stock is not 8 bits");
		hdr.dithering = 1;
		CHECK(back_buffer_format() == GL_RGBA16, "nothing finer than the window to dither");
		hdr.dithering = 0;
		hdr.ten_bit_window = 1;
		CHECK(back_buffer_format() == GL_RGBA16, "a 10-bit window is drawn from another format");
		hdr.active = 1;
		CHECK(back_buffer_format() == GL_RGBA16F, "HDR lost its half floats");
	}
	else
		CHECK(0, "unknown case %s", name);
	return 0;
}
