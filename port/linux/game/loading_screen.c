/*
LOADING_SCREEN.C

Synchronous loading-screen driver using Halo's progress_bar. Shared by MCC
map conversion (mcc_loading.c) and map-load initialization / texture
pre-upload so long loads stay visibly animated without flashing on fast
warm reloads.
*/
#include "cseries.h"
#include "loading_screen.h"
#include "interface/progress_bar.h"
#include <xtl.h>
#include "rasterizer/xbox/rasterizer_xbox.h"
#include <string.h>

int config_boolean(char const *name);
int config_server_mode_enabled(void);
void halo_loading_screen_set_pulsing(int pulsing);

enum
{
	LOADING_SCREEN_DEFER_MS = 250,
	LOADING_SCREEN_FRAME_MS = 50,
	LOADING_SCREEN_PRECACHE_GRACE_MS = 1000
};

static struct
{
	int active;
	int visible;
	int presented;
	int drawing;
	DWORD start_time;
	DWORD last_frame;
	DWORD last_precache_time;
	int has_precache_time;
	real progress;
} loading_screen;

void loading_screen_note_precached(void)
{
	loading_screen.last_precache_time = GetTickCount();
	loading_screen.has_precache_time = 1;
}

static void loading_screen_show_now(int skip_frame_capture)
{
	if (loading_screen.visible || progress_bar_is_active())
		return;
	/* (release prior progress_bar state so initial_progress/last_t reset
	cleanly on the next display call; skip_frame_capture=TRUE keeps the
	front-buffer trails without clearing to black on precache handoff) */
	progress_bar_eachframe();
	progress_bar_begin(skip_frame_capture ? TRUE : FALSE);
	loading_screen.visible = 1;
	loading_screen.last_frame = GetTickCount() - LOADING_SCREEN_FRAME_MS;
}

int loading_screen_begin(int immediate)
{
	DWORD now;
	int from_precache = 0;

	if (loading_screen.active)
	{
		if (immediate && !loading_screen.visible)
			loading_screen_show_now(0);
		return loading_screen.visible;
	}
	if (!global_d3d_device || config_boolean("debug.null_renderer") ||
		config_server_mode_enabled() || progress_bar_is_active())
		return 0;

	now = GetTickCount();
	if (!immediate && loading_screen.has_precache_time &&
		(DWORD)(now - loading_screen.last_precache_time) < LOADING_SCREEN_PRECACHE_GRACE_MS)
	{
		immediate = 1;
		from_precache = 1;
	}
	loading_screen.has_precache_time = 0;

	loading_screen.active = 1;
	loading_screen.visible = 0;
	loading_screen.presented = 0;
	loading_screen.drawing = 0;
	loading_screen.start_time = now;
	loading_screen.last_frame = now - LOADING_SCREEN_FRAME_MS;
	loading_screen.progress = 0.001f;
	if (immediate)
		loading_screen_show_now(from_precache);
	return loading_screen.visible;
}

void loading_screen_pulse(void)
{
	DWORD now;
	D3DVIEWPORT8 viewport;
	IDirect3DSurface8 *surface;
	D3DSURFACE_DESC description;

	if (!loading_screen.active || loading_screen.drawing)
		return;
	now = GetTickCount();
	if (!loading_screen.visible)
	{
		if ((DWORD)(now - loading_screen.start_time) < LOADING_SCREEN_DEFER_MS)
			return;
		loading_screen_show_now(0);
		if (!loading_screen.visible)
			return;
	}
	else if ((DWORD)(now - loading_screen.last_frame) < LOADING_SCREEN_FRAME_MS)
	{
		return;
	}

	loading_screen.last_frame = now;
	loading_screen.drawing = 1;
	/* (standalone progress_bar draw on the backbuffer without depth target,
	widgets, simulation, or network dispatch; progress_bar_render() calls
	rasterizer_forget_hardware_state() when finished) */
	surface = NULL;
	if (IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, 0, &surface) < 0 || !surface)
	{
		loading_screen.drawing = 0;
		return;
	}
	if (IDirect3DSurface8_GetDesc(surface, &description) < 0)
	{
		IDirect3DSurface8_Release(surface);
		loading_screen.drawing = 0;
		return;
	}
	IDirect3DDevice8_SetRenderTarget(global_d3d_device, surface, NULL);
	IDirect3DSurface8_Release(surface);
	memset(&viewport, 0, sizeof(viewport));
	viewport.Width = description.Width;
	viewport.Height = description.Height;
	viewport.MaxZ = 1.f;
	IDirect3DDevice8_SetViewport(global_d3d_device, &viewport);
	halo_loading_screen_set_pulsing(1);
	IDirect3DDevice8_BeginScene(global_d3d_device);
	progress_bar_display(loading_screen.progress);
	IDirect3DDevice8_EndScene(global_d3d_device);
	IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, NULL, NULL);
	halo_loading_screen_set_pulsing(0);
	loading_screen.presented = 1;
	loading_screen.last_frame = GetTickCount();
	loading_screen.drawing = 0;
}

void loading_screen_set_progress(float progress)
{
	if (!loading_screen.active)
		return;
	/* (keep below 1.0f so progress_bar_display's first call never sets
	initial_progress = 1.0f and divides (1 - 1) / (1 - 1) -> NaN) */
	if (progress < 0.001f)
		progress = 0.001f;
	if (progress > 0.99f)
		progress = 0.99f;
	if (progress > loading_screen.progress)
		loading_screen.progress = progress;
	loading_screen_pulse();
}

void loading_screen_end(int success)
{
	if (!loading_screen.active)
		return;
	if (loading_screen.visible)
	{
		if (success && loading_screen.presented)
		{
			loading_screen.progress = 1.f;
			loading_screen.last_frame = GetTickCount() - LOADING_SCREEN_FRAME_MS;
			loading_screen_pulse();
		}
		progress_bar_end();
		progress_bar_eachframe();
	}
	loading_screen.active = 0;
	loading_screen.visible = 0;
	loading_screen.presented = 0;
	loading_screen.drawing = 0;
	loading_screen.progress = 0.f;
}

int loading_screen_is_active(void)
{
	return loading_screen.active;
}
