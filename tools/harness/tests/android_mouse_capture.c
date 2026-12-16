/*
ANDROID_MOUSE_CAPTURE.C

The window starts with no relative mouse mode. SDL records the requests
that reach it, including the ones made before the first menu.
*/

#include "harness.h"
#include <stdbool.h>

#define HALO_ANDROID 1
#define BOOL int
#define pthread_mutex_lock(lock) ((void)0)
#define pthread_mutex_unlock(lock) ((void)0)

enum { SDL_SCANCODE_F12 = 69 };
static struct { BOOL ui_pointer, mouse_released; } input_state;
static struct { struct { int down, repeat, scancode; } key; } event = {{1, 0, SDL_SCANCODE_F12}};
static int platform_window = 1, scoreboard_pointer_active;
static int captured, requests, touch_menu;

static void SDL_SetWindowRelativeMouseMode(int window, bool enabled)
{
	captured = enabled;
	requests++;
}

static void touch_input_menu_set_active(int active)
{
	touch_menu = active;
}

#include "under_test.inc"

int main(int argc, char **argv)
{
	int previous;

	CHECK(start_window(), "window creation");
	platform_ui_pointer_set_active(FALSE);
	CHECK(captured && !touch_menu, "direct map start");
	platform_ui_pointer_set_active(TRUE);
	CHECK(!captured && touch_menu, "menu");
	platform_ui_pointer_set_active(FALSE);
	CHECK(captured && !touch_menu, "return to play");
	previous = requests;
	platform_ui_pointer_set_active(FALSE);
	CHECK(requests == previous, "repeated capture during play");

	press_f12();
	CHECK(!captured, "manual release");
	platform_ui_pointer_set_active(TRUE);
	platform_ui_pointer_set_active(FALSE);
	CHECK(!captured && !touch_menu, "manual release survives a menu");
	press_f12();
	CHECK(captured, "manual recapture");
	platform_ui_pointer_set_active(TRUE);
	CHECK(!captured && touch_menu, "postgame");
	return 0;
}
