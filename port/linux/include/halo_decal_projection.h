#ifndef HALO_DECAL_PROJECTION_H
#define HALO_DECAL_PROJECTION_H

enum
{
	_decal_projection_classic,
	_decal_projection_basic,
	_decal_projection_advanced
};

/* the requested setting, before the game commits it on menu close */
int halo_decal_projection_mode(void);

int halo_decals_verbose(void);
short halo_advanced_decal_debug_mode(void);

#endif
