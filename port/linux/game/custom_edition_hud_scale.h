#ifndef CUSTOM_EDITION_HUD_SCALE_H
#define CUSTOM_EDITION_HUD_SCALE_H

/* Halo PC bitmap group flags (cache_file_formats.c). */
enum
{
	CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT = 4,
	CUSTOM_EDITION_BITMAP_FORCE_HUD_HIGH_RESOLUTION_SCALE_BIT = 7,
};

/* the scale a Custom Edition map's HUD draws a bitmap at when nothing places
it: the triangle over a teammate, its gap to their name, the waypoints'
arrows, the damage indicators, the digits (hud.c, hud_nav_points.c,
hud_unit.c, hud_draw.c). 1 for any other map, or a bitmap without
Halo PC's HUD scale flags */
real custom_edition_hud_bitmap_scale(long bitmap_group_index);

#endif
