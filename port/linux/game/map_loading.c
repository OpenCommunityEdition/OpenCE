/*
MAP_LOADING.C

Synchronous loads present the loading effect alone. Playing a normal frame
here could touch incomplete tags or dispatch a second map load.
*/
#include "cseries.h"
#include "map_loading.h"
#include "interface/progress_bar.h"
#include <xtl.h>
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "../src/port_config.h"

static int active, presenting;
static DWORD last_frame;
static float progress, conversion_end;
static int shadow_phase;

int map_loading_frame_due(void)
{
    /* Leave time for work after a swap that itself waited for vertical blank. */
    return active && !presenting && (DWORD)(GetTickCount() - last_frame) >= (shadow_phase ? 8u : 50u);
}

static void present(float completed, int force)
{
    if (!active || presenting) return;
    if (completed > progress) progress = completed;
    if (!force && !map_loading_frame_due()) return;
    presenting = 1;
    progress_bar_present_standalone(progress);
    last_frame = GetTickCount();
    presenting = 0;
}

int map_loading_begin(int skip_capture, int reserve_shadows)
{
    if (active || progress_bar_is_active() || !global_d3d_device ||
        config_server_mode_enabled() || config_boolean("debug.null_renderer")) return 0;
    active = 1;
    shadow_phase = 0;
    progress = .001f;
    conversion_end = reserve_shadows ? .65f : 1.f;
    progress_bar_eachframe();
    progress_bar_begin(skip_capture);
    present(progress, 1);
    return 1;
}

float map_loading_conversion_fraction(float fraction)
{
    return active ? fraction * conversion_end : fraction;
}

void map_loading_conversion(float fraction)
{
    present(map_loading_conversion_fraction(fraction), 0);
}

void map_loading_begin_shadows(void)
{
    /* An already cached Xbox map can arrive without a copy screen. */
    if (!active && map_loading_begin(1, 0)) conversion_end = 0.f;
    shadow_phase = active;
    map_loading_shadows(0.f);
}

void map_loading_shadows(float fraction)
{
    present(conversion_end + (1.f - conversion_end) * fraction, 0);
}

void map_loading_end(int success)
{
    if (!active) return;
    if (success) present(1.f, 1);
    progress_bar_end();
    progress_bar_eachframe();
    active = 0;
}
