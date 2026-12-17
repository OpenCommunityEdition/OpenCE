/* The initial load's visual lifetime and the shadow gate that survives a restart. */
#include "harness.h"
#include <stdint.h>
#include <math.h>
#include "../../../port/linux/game/map_loading.h"

typedef uint32_t DWORD;
static uint64_t now;
typedef struct { long long QuadPart; } LARGE_INTEGER;
static int QueryPerformanceCounter(LARGE_INTEGER *value) { value->QuadPart=now*1000; return 1; }
static int QueryPerformanceFrequency(LARGE_INTEGER *value) { value->QuadPart=1000000; return 1; }
static DWORD draw_time;
static int global_d3d_device = 1, headless, server, bar, begins, ends, frames;
static float shown;
static float visible;

static int config_server_mode_enabled(void) { return server; }
static int config_boolean(const char *name) { return !strcmp(name,"debug.null_renderer") && headless; }
static int progress_bar_is_active(void) { return bar; }
static void progress_bar_eachframe(void) {}
static void progress_bar_begin(int skip) { CHECK(!bar, "nested bar"); bar=1; begins++; }
static void progress_bar_end(void) { CHECK(bar, "unowned bar"); bar=0; ends++; }
static int progress_bar_present_standalone(float value)
{
    CHECK(bar && value >= shown && value <= 1.f, "progress outside this load");
    CHECK(map_loading_active(), "standalone screen waited for a second clock");
    CHECK(!map_loading_frame_due(), "a redraw reentered itself");
    shown=value;
    CHECK(map_loading_advance_sweep(&value), "initial sweep was not animated");
    CHECK(value>=visible && value<=shown, "sweep passed completed work or moved backwards");
    visible=value; frames++; now+=draw_time; return 1;
}
#include "loading.inc"

static int prepare_pending, allow=1, bsp=1;
static int *cached_bsp;
static int game_engine_allow_dynamic_lighting(void) { return allow; }
static int *global_structure_bsp_get(void) { return &bsp; }
static int lighting_fixture_shadows_enabled(void) { return 0; }
static int config_integer(const char *name) { return 0; }
static const char *config_string(const char *name) { return ""; }
static void sun_classify_surfaces(void) {}
static void prepare_fixture_patches(void) {}
static void modern_shadow_preload(int a,int b,int c,long d,int e) { now+=100; }
#include "initial_shadow.inc"

int main(void)
{
    int previous;
    now=UINT32_MAX-20;
    CHECK(map_loading_begin(0,1), "initial conversion");
    CHECK(!map_loading_begin(0,1), "second owner");
    map_loading_conversion(.5f);
    CHECK(frames==1, "throttle");
    now+=16;
    CHECK(!map_loading_frame_due(), "early conversion frame");
    now++;
    map_loading_pulse();
    CHECK(frames==2 && shown>.3f && visible>0 && visible<shown, "no interpolated conversion frame");
    CHECK(map_loading_conversion_fraction(.7f)>.45f, "Xbox copy lost its share");
    now+=17;
    map_loading_pulse();
    CHECK(shown>.45f && map_loading_conversion_fraction(.2f)==shown, "a redraw lost Xbox copy progress");
    now+=43;
    map_loading_conversion(.8f);
    CHECK(shown>0 && shown<.8f, "reserved shadow range");
    map_loading_cached_programs(0,4);
    now+=17;
    map_loading_cached_programs(2,4);
    CHECK(fabs(shown-.585f)<.0001f, "cached programs did not use the remaining conversion range");
    now+=17;
    map_loading_cached_programs(3,4);
    CHECK(shown>.585f && shown<.65f, "cached programs entered the shadow range");
    prepare_pending=1;
    CHECK(modern_shadows_prepare_loaded_map(), "initial shadow work");
    now+=60;
    map_loading_shadows(.8f);
    CHECK(shown>.8f && shown<1.f && begins==1, "continuous shadow progress");
    previous=frames;
    draw_time=10;
    now+=17;
    map_loading_shadows(.85f);
    map_loading_shadows(.87f);
    CHECK(frames==previous+1, "a slow swap consumed the next work interval");
    now+=8;
    map_loading_shadows(.9f);
    CHECK(frames==previous+2, "shadow work missed a refresh");
    draw_time=0;
    map_loading_end(1);
    CHECK(shown==1.f && visible==1.f && begins==ends, "finished");
    CHECK(!map_loading_active() && !map_loading_advance_sweep(&shown), "another screen inherited the map clock");
    previous=frames;
    CHECK(!modern_shadows_prepare_loaded_map(), "restart reentered the initial pass");
    map_loading_shadows(.4f);
    map_loading_end(1);
    CHECK(previous==frames && begins==1 && ends==1, "gameplay reopened the bar");
    shown=visible=0;
    prepare_pending=1;
    CHECK(modern_shadows_prepare_loaded_map(), "cached map omitted shadow loading");
    CHECK(shown>.2f && shown<.3f, "cached map starts directly in the shadow range");
    now+=17;
    map_loading_shadows(.95f);
    CHECK(visible>.85f && visible<.95f, "cached load fell too far behind before its last frame");
    map_loading_end(1);
    shown=visible=0;
    CHECK(map_loading_begin(0,0), "conversion without shadows");
    now+=60;
    map_loading_conversion(.5f);
    map_loading_end(0);
    CHECK(shown==.5f && begins==ends, "failed load claimed completion");
    {
        float once;
        shown=visible=0;
        CHECK(map_loading_begin(0,0), "single interval");
        now+=34;
        map_loading_conversion(.4f);
        once=visible;
        map_loading_end(0);
        shown=visible=0;
        CHECK(map_loading_begin(0,0), "split interval");
        now+=17;
        map_loading_conversion(.4f);
        now+=17;
        map_loading_pulse();
        CHECK(fabs(visible-once)<.0001f, "frame rate changed the visible speed");
        previous=frames;
        draw_time=45;
        now+=17;
        map_loading_pulse();
        map_loading_pulse();
        CHECK(frames==previous+1, "missed deadlines starved the loader");
        map_loading_end(0);
    }
    prepare_pending=1; allow=0;
    CHECK(!modern_shadows_prepare_loaded_map() && !bar, "disabled by game policy");
    headless=1;
    CHECK(!map_loading_begin(0,1), "null renderer");
    headless=0; server=1;
    CHECK(!map_loading_begin(0,1), "dedicated server");
    return 0;
}
