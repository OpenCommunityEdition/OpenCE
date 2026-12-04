#ifndef CUSTOM_EDITION_HUD_SCALE_H
#define CUSTOM_EDITION_HUD_SCALE_H

/* Halo PC bitmap group flags for the HUD, as the halopc-restored tags use
them (Invader's bitmap.json; cache_file_formats.c has the same): MCC's 0.5
HUD scale, Chimera's 0.25 HUD scale, and Chimera's flag that keeps an
element's high resolution scale from halving the bitmap */
enum
{
	CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT = 4,
	CUSTOM_EDITION_BITMAP_QUARTER_HUD_SCALE_BIT = 7,
	CUSTOM_EDITION_BITMAP_DISABLE_HIGH_RESOLUTION_SCALE_BIT = 8,
};

/* the scale a Custom Edition map's HUD draws a bitmap at by its own flags:
a quarter for the 0.25 HUD scale (with the 0.5 or not), else half for the
0.5 one.
Used where the bitmap has no placement to carry it: the triangle over a
teammate, its gap to their name, the waypoints' arrows, the damage
indicators, the digits (hud.c, hud_nav_points.c, hud_unit.c, hud_draw.c).
1 for any other map, or a bitmap without the flags */
real custom_edition_hud_bitmap_scale(long bitmap_group_index);

/* whether a Custom Edition map's bitmap keeps the element drawing it from
halving it for its high resolution scale (FALSE on any other map) */
boolean custom_edition_hud_bitmap_ignores_high_resolution_scale(long bitmap_group_index);

#endif
