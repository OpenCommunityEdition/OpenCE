/* map-load and BSP-switch texture pre-upload (port/linux/game/texture_preupload.c) */
#ifndef HALO_TEXTURE_PREUPLOAD_H
#define HALO_TEXTURE_PREUPLOAD_H

/* pre-upload textures for the newly loaded map in priority order (active BSP,
predicted resources, objects/sky/UI first, then remaining map bitmaps up to
the cache budget), pulsing loading_screen while working */
void texture_preupload_new_map(void);

/* pre-upload the newly active structure BSP's lightmaps and cluster predicted
bitmaps after a mid-level BSP switch */
void texture_preupload_structure_bsp(void);

#endif /* HALO_TEXTURE_PREUPLOAD_H */
