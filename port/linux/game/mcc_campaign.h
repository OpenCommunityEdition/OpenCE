#ifndef MCC_CAMPAIGN_H
#define MCC_CAMPAIGN_H
#include "cseries.h"
struct hs_function_definition;
#define MCC_CAMPAIGN_SNAPSHOT_V1_BYTES 752u
#define MCC_CAMPAIGN_SNAPSHOT_V4_BYTES 764u
#define MCC_CAMPAIGN_SNAPSHOT_V5_BYTES 768u
#define MCC_CAMPAIGN_SNAPSHOT_BYTES 772u
#define MCC_HS_CAMPAIGN_FIRST 0x7010
struct hs_function_definition *mcc_campaign_function(short index);
short mcc_campaign_find(char const *name);
boolean mcc_campaign_global_settable(short index);
void mcc_campaign_begin(void);
struct mcc_runtime;
/* Room for an MCC map's squads and platoons beyond the native arrays'. */
int mcc_campaign_encounters_prepare(struct mcc_runtime *runtime);
void mcc_campaign_encounters_dispose(void);
/* The storage (its 16-byte header first), or NULL for the native arrays;
 * counts holds the squads in its high 16 bits and the platoons in its low. */
void *mcc_campaign_encounter_storage(unsigned long *bytes, unsigned long *counts);
short mcc_campaign_squads_per_map(void);
short mcc_campaign_platoons_per_map(void);
void mcc_campaign_dispose(void);
void mcc_campaign_reset_model_lighting(void);
boolean mcc_campaign_fade_active(void);
void mcc_campaign_render(short local_player);
void mcc_campaign_snapshot(void *out);
real mcc_campaign_effects_gain(void);
boolean mcc_campaign_unlimited_ammo(void);
real mcc_campaign_mix_gain(boolean music);
int mcc_campaign_validate(void const *in, unsigned long bytes);
int mcc_campaign_restore(void const *in, unsigned long bytes);
/* Implemented beside the native interpreter's private stack declarations. */
void mcc_sleep_forever_evaluate(short function, long thread, boolean initialize);
void mcc_script_finished_evaluate(short function, long thread, boolean initialize);
#endif
