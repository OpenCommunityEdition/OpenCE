/*
DRIVER_THREADING.C

NVIDIA reads the OpenGL threading policy, and on Windows how it presents
frames, when the process loads its driver. Hold the override only until the
first context is current, so a game started later (including by the updater)
gets its own choice.
*/

#if !defined(HALO_ANDROID) && !defined(HALO_WEB) && !defined(HALO_MACOS)
#include "driver_threading.h"
#include "port_config.h"

#include <stdlib.h>
#include <SDL3/SDL.h>
#include <string.h>

void platform_log(const char *format, ...);
void platform_show_message(const char *title, const char *message);

#define THREADING_SETTING "display.nvidia_threading"
#define PRESENT_SETTING "display.nvidia_present"
#define THREADING_TITLE "NVIDIA driver settings"

static int started;
static int finished;
static int requested;
static int applied;

#ifdef _WIN32
static int present_requested;
static int present_applied;

/* The driver's own way of presenting a fullscreen OpenGL window takes the
display out of HDR: black, then Windows' HDR colors oversaturated. "auto"
asks for DXGI's where that can happen: where Windows has HDR on, or the
game is to show HDR itself. */
static int dxgi_present_wanted(void)
{
	const char *choice = config_string(PRESENT_SETTING);

	if (!strcmp(choice, "dxgi"))
		return 1;
	if (!strcmp(choice, "driver"))
		return 0;
	return (config_boolean("display.hdr") && config_boolean("display.hdr_output")) || win32_display_hdr();
}
#endif

#ifndef _WIN32
#define NVIDIA_THREADS "__GL_THREADED_OPTIMIZATIONS"
static int set_by_game;

static int linux_threading_start(void)
{
	if (SDL_setenv_unsafe(NVIDIA_THREADS, "1", 0) != 0)
		return 0;
	set_by_game = 1;
	return 1;
}

static int linux_threading_finish(void)
{
	if (set_by_game)
	{
		const char *value = getenv(NVIDIA_THREADS);

		/* SDL also caches the environment for SDL_CreateProcess. */
		if (value && !strcmp(value, "1") && SDL_unsetenv_unsafe(NVIDIA_THREADS) != 0)
			return 0;
		set_by_game = 0;
	}
	return 1;
}
#endif

int driver_threading_start(void)
{
	if (started || config_server_mode_enabled() || config_boolean("debug.null_renderer"))
		return 1;
#ifndef _WIN32
	/* (a driver setting inherited from the launcher takes precedence) */
	if (getenv(NVIDIA_THREADS))
		return 1;
#endif
	started = 1;
	requested = !strcmp(config_string(THREADING_SETTING), "on");
#ifdef _WIN32
	present_requested = dxgi_present_wanted();
	applied = win32_threading_start((requested ? DRIVER_THREADING : 0) | (present_requested ? DRIVER_DXGI_PRESENT : 0));
	if (applied < 0)
	{
		started = 0;
		return 0;
	}
	present_applied = !present_requested || (applied & DRIVER_DXGI_PRESENT);
	applied = !requested || (applied & DRIVER_THREADING);
#else
	/* Set this before probing egl-wayland as well as before SDL_Init.
	SDL's X11 backend calls XInitThreads before opening the display. */
	applied = !requested || linux_threading_start();
#endif
	return 1;
}

void driver_threading_context(const char *vendor)
{
	int restored;

	if (!started || finished)
		return;
	finished = 1;
#ifdef _WIN32
	restored = win32_threading_finish();
#else
	restored = linux_threading_finish();
#endif
	if (!restored)
	{
		platform_show_message(THREADING_TITLE,
			"OpenCE could not restore the temporary driver setting. Close OpenCE and check "
			"the NVIDIA settings for this game before restarting.");
		return;
	}
	if (!vendor || strcmp(vendor, "NVIDIA Corporation"))
		return;
	platform_log("NVIDIA threading: requested %s, %s", requested ? "Forced On" : "Default",
		!applied ? "driver request failed, keeping the driver's settings" :
		requested ? "On at driver startup" : "using the driver's settings");
#ifdef _WIN32
	platform_log("NVIDIA present: requested %s, %s", present_requested ? "DXGI" : "Default",
		!present_applied ? "driver request failed: for HDR, set this game's Vulkan/OpenGL present method to "
			"\"Prefer layered on DXGI Swapchain\" in the NVIDIA Control Panel" :
		present_requested ? "On at driver startup" : "using the driver's settings");
#endif
}
#endif
