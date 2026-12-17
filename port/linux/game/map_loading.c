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
#include <math.h>

static int active, presenting;
static long long frame_interval, next_frame, last_sweep;
static float sweep;
static float progress, conversion_end;
static int finishing;

static long long loading_time(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

int map_loading_active(void)
{
    return active;
}

/* Start with the original sweep's 20% per refresh. Reduce its lag toward
the end so a short, cached load need not jump half the bar on its last frame. */
int map_loading_advance_sweep(float *position)
{
    long long now;
    double frames, decay;
    if (!active) return 0;
    now = loading_time();
    frames = (double)(now - last_sweep) / frame_interval;
    last_sweep = now;
    if (finishing) sweep = 1.f;
    else if (*position > sweep && frames > 0)
    {
        decay = .8 * (1. - (double)(*position) * (*position));
        sweep += (float)((*position - sweep) * (1. - pow(decay, frames)));
    }
    *position = sweep;
    return 1;
}

int map_loading_frame_due(void)
{
    return active && !presenting && loading_time() >= next_frame;
}

static void present(float completed, int force)
{
    long long now;
    if (!active || presenting) return;
    if (completed > progress) progress = completed < 1.f ? completed : 1.f;
    now = loading_time();
    if (!force && now < next_frame) return;
    if (force || now - next_frame >= frame_interval) next_frame = now;
    next_frame += frame_interval;
    presenting = 1;
    progress_bar_present_standalone(progress);
    /* A swap that missed its deadline must leave time for the loader. */
    now = loading_time();
    if (next_frame <= now) next_frame = now + frame_interval / 2;
    presenting = 0;
}

void map_loading_pulse(void)
{
    present(progress, 0);
}

int map_loading_begin(int skip_capture, int reserve_shadows)
{
    LARGE_INTEGER frequency;
    if (active || progress_bar_is_active() || !global_d3d_device ||
        config_server_mode_enabled() || config_boolean("debug.null_renderer")) return 0;
    QueryPerformanceFrequency(&frequency);
    frame_interval = (frequency.QuadPart + 30) / 60;
    last_sweep = loading_time();
    active = 1;
    finishing = 0;
    sweep = 0.f;
    progress = .001f;
    conversion_end = reserve_shadows ? .65f : 1.f;
    progress_bar_eachframe();
    progress_bar_begin(skip_capture);
    present(progress, 1);
    return 1;
}

float map_loading_conversion_fraction(float fraction)
{
    if (!active) return fraction;
    fraction *= conversion_end;
    if (fraction > progress) progress = fraction < conversion_end ? fraction : conversion_end;
    return progress;
}

void map_loading_conversion(float fraction)
{
    present(map_loading_conversion_fraction(fraction), 0);
}

/* The map's program list follows its tag conversion. Use the remaining
conversion range without moving an already completed Xbox copy backwards. */
void map_loading_cached_programs(long index, long count)
{
    static float start;
    if (!active || count <= 0) return;
    if (!index) start = progress;
    present(start + (conversion_end - start) * ((float)index / count), 0);
}

void map_loading_begin_shadows(void)
{
    /* An already cached Xbox map can arrive without a copy screen. */
    if (!active && map_loading_begin(1, 0)) conversion_end = 0.f;
    map_loading_shadows(0.f);
}

void map_loading_shadows(float fraction)
{
    present(conversion_end + (1.f - conversion_end) * fraction, 0);
}

void map_loading_end(int success)
{
    if (!active) return;
    finishing = success;
    if (success) present(1.f, 1);
    progress_bar_end();
    progress_bar_eachframe();
    active = 0;
}
