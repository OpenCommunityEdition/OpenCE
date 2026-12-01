/* MCC conversion runs synchronously on the render thread; present only the
standalone loading effect via loading_screen.c since normal frames can
dereference unfinished tags */
#include "cseries.h"
#include "errors.h"
#include "loading_screen.h"
#include "mcc_cache.h"
#include "mcc_loading.h"
#include "mcc_load_network.h"
#include <string.h>

static struct {
    int active, stage;
    real progress;
} mcc_loading;

/* Stage weights describe completed work, not an estimate of seconds left. */
static real const mcc_loading_limits[] = {0.001f, 0.12f, 0.16f, 0.22f,
    0.30f, 0.55f, 0.88f, 0.96f, 0.99f};

void mcc_loading_pulse(void)
{
    mcc_load_network_pulse();
    if (!mcc_loading.active) return;
    loading_screen_pulse();
}

int mcc_loading_begin(char const *name)
{
    if (mcc_loading.active) return 0;
    mcc_load_network_begin(name);
    if (!mcc_level_name(name)) return 0;
    if (!loading_screen_begin(1)) return 0;
    memset(&mcc_loading, 0, sizeof(mcc_loading));
    mcc_loading.active = 1;
    mcc_loading.stage = -1;
    mcc_loading.progress = mcc_loading_limits[0];
    mcc_loading_stage(MCC_LOADING_RESOURCES);
    return 1;
}

void mcc_loading_stage(enum mcc_loading_stage stage)
{
    static char const *const names[] = {"checking resources", "converting tags",
        "converting scripts", "converting geometry", "converting audio",
        "converting textures", "validating tags", "preparing scenario"};
    mcc_load_network_work(stage,0,0);
    if (!mcc_loading.active || stage < 0 || stage >= MCC_LOADING_STAGES ||
        (int)stage <= mcc_loading.stage) return;
    mcc_loading.stage = stage;
    mcc_loading.progress = mcc_loading_limits[stage];
    error(_error_silent, "mcc loading: %s", names[stage]);
    loading_screen_set_progress(mcc_loading.progress);
}

void mcc_loading_update(enum mcc_loading_stage stage, unsigned long done, unsigned long total)
{
    real progress;
    mcc_load_network_work(stage,done,total);
    if (!mcc_loading.active || stage < 0 || stage >= MCC_LOADING_STAGES ||
        (int)stage != mcc_loading.stage || !total || done > total) return;
    progress = mcc_loading_limits[stage] + (mcc_loading_limits[stage + 1] -
        mcc_loading_limits[stage]) * ((real)done / (real)total);
    if (progress > mcc_loading.progress) {
        mcc_loading.progress = progress;
        loading_screen_set_progress(mcc_loading.progress);
    }
}

void mcc_loading_end(int success)
{
    mcc_load_network_end();
    if (!mcc_loading.active) return;
    loading_screen_end(success);
    memset(&mcc_loading, 0, sizeof(mcc_loading));
}
