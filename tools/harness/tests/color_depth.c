#include "harness.h"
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
static int platform_display_color_bits(void) { asked++; return display_bits; }
static Uint64 SDL_GetTicks(void) { return ticks; }
static const char *SDL_GetError(void) { return "refused"; }
static void SDL_GL_SetAttribute(int attribute, int value) { attributes[attribute] = value; }
static void SDL_DestroyWindow(void *window) { destroyed++; }
#define platform_log(...) ((void)0)

#include "window.inc"

static struct { BOOL active, ten_bit_window; } hdr;
#include "format.inc"

static int color_for(long setting, int bits, int hdr_output)
{
	depth = setting;
	display_bits = bits;
	hdr_on = hdr_output;
	return platform_window_color_setting();
}

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";

	if (!strcmp(name, "window"))
	{
		CHECK(color_for(8, 10, 0) == _window_color_8_bit, "10 bits without the setting");
		CHECK(color_for(10, 10, 0) == _window_color_10_bit, "no 10 bits on a 10-bit display");
		CHECK(color_for(10, 12, 0) == _window_color_10_bit, "no 10 bits on a 12-bit display");
		CHECK(color_for(10, 0, 0) == _window_color_10_bit, "not tried where the display does not say");
		CHECK(color_for(10, 8, 0) == _window_color_8_bit, "10 bits on an 8-bit display");
		CHECK(color_for(10, 10, 1) == _window_color_float, "HDR's window taken by 10 bits");
	}
	else if (!strcmp(name, "refused"))
	{
		platform_window = &window_storage;
		platform_window_color = _window_color_10_bit;
		platform_window_color_attributes(platform_window_color);
		CHECK(attributes[SDL_GL_RED_SIZE] == 10 && attributes[SDL_GL_BLUE_SIZE] == 10 &&
			attributes[SDL_GL_ALPHA_SIZE] == 0 && !attributes[SDL_GL_FLOATBUFFERS], "not a 10-bit window's attributes");
		CHECK(platform_window_color_refused(), "a refused window was not made again");
		CHECK(destroyed == 1 && !platform_window, "the refused window was kept");
		CHECK(platform_window_color == _window_color_8_bit && attributes[SDL_GL_RED_SIZE] == 8 &&
			attributes[SDL_GL_ALPHA_SIZE] == 8, "the window made again has not 8 bits");
		CHECK(!platform_window_color_refused(), "an 8-bit window that fails is tried for ever");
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
		hdr.ten_bit_window = 1;
		CHECK(back_buffer_format() == GL_RGBA16, "a 10-bit window is drawn from another format");
		hdr.active = 1;
		CHECK(back_buffer_format() == GL_RGBA16F, "HDR lost its half floats");
	}
	else
		CHECK(0, "unknown case %s", name);
	return 0;
}
