/* The initial load's visual lifetime and the shadow gate that survives a restart. */
#include "harness.h"
#include <stdint.h>
#include "../../../port/linux/game/map_loading.h"

typedef uint32_t DWORD;
static DWORD now;
static DWORD draw_time;
static int global_d3d_device = 1, headless, server, bar, begins, ends, frames;
static float shown;
static DWORD GetTickCount(void) { return now; }
static int config_server_mode_enabled(void) { return server; }
static int config_boolean(const char *name) { return !strcmp(name,"debug.null_renderer") && headless; }
static int progress_bar_is_active(void) { return bar; }
static void progress_bar_eachframe(void) {}
static void progress_bar_begin(int skip) { CHECK(!bar, "nested bar"); bar=1; begins++; }
static void progress_bar_end(void) { CHECK(bar, "unowned bar"); bar=0; ends++; }
static int progress_bar_present_standalone(float value)
{
    CHECK(bar && value >= shown && value <= 1.f, "progress outside this load");
    shown=value; frames++; now+=draw_time; return 1;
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
    now+=60;
    map_loading_conversion(.8f);
    CHECK(shown>0 && shown<.8f, "reserved shadow range");
    prepare_pending=1;
    CHECK(modern_shadows_prepare_loaded_map(), "initial shadow work");
    now+=60;
    map_loading_shadows(.8f);
    CHECK(shown>.8f && shown<1.f && begins==1, "continuous shadow progress");
    previous=frames;
    draw_time=10;
    now+=16;
    map_loading_shadows(.85f);
    map_loading_shadows(.87f);
    CHECK(frames==previous+1, "a slow swap consumed the next work interval");
    now+=8;
    map_loading_shadows(.9f);
    CHECK(frames==previous+2, "shadow work missed a refresh");
    draw_time=0;
    map_loading_end(1);
    CHECK(shown==1.f && begins==ends, "finished");
    previous=frames;
    CHECK(!modern_shadows_prepare_loaded_map(), "restart reentered the initial pass");
    map_loading_shadows(.4f);
    map_loading_end(1);
    CHECK(previous==frames && begins==1 && ends==1, "gameplay reopened the bar");
    shown=0;
    prepare_pending=1;
    CHECK(modern_shadows_prepare_loaded_map(), "cached map omitted shadow loading");
    CHECK(shown>.2f && shown<.3f, "cached map starts directly in the shadow range");
    map_loading_end(1);
    shown=0;
    CHECK(map_loading_begin(0,0), "conversion without shadows");
    now+=60;
    map_loading_conversion(.5f);
    map_loading_end(0);
    CHECK(shown==.5f && begins==ends, "failed load claimed completion");
    prepare_pending=1; allow=0;
    CHECK(!modern_shadows_prepare_loaded_map() && !bar, "disabled by game policy");
    headless=1;
    CHECK(!map_loading_begin(0,1), "null renderer");
    headless=0; server=1;
    CHECK(!map_loading_begin(0,1), "dedicated server");
    return 0;
}
