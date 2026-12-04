/*
CUSTOM_EDITION_HUD_SCALE.C

Halo PC's high resolution HUD bitmaps on Custom Edition maps, where nothing
places them. A bitmap made for Halo PC's high resolution HUD (Invader's
bitmap.json: "half hud scale" or "force hud use highres scale", as the
halopc-restored resource maps' are) has twice the pixels of the Xbox's.
Loading the map halves the placements of the HUD's elements that draw one
(hud_placement_convert, cache_file_formats.c), but a few things are drawn
from a bitmap with no placement of their own: the triangle over each
teammate and the gap between it and their name (hud.c), the waypoints'
arrows (hud_nav_points.c) and the damage indicators (hud_unit.c); and the
digits, which a number's placement does not scale (hud_draw_numbers). Those
are drawn at half their size here, by the same rule: either flag halves the
bitmap. A map whose flags Halo PC ignores
(disable_bitmap_hud_scale_flags) has them cleared as it loads.

From ChupathingyCE's Halo PC HD HUD support (pull request #352, by Boom Pen,
GPL-3.0-or-later), which scales them as it draws them.
*/

#include "cseries.h"
#include "bitmaps/bitmap_group.h"
#include "tag_files/tag_groups.h"
#include "custom_edition_cache.h"
#include "custom_edition_hud_scale.h"

/* ---------- constants */

/* Halo PC's bitmap group flags (cache_file_formats.c's
BITMAP_HALF_HUD_SCALE_BIT and BITMAP_FORCE_HUD_HIGH_RESOLUTION_SCALE_BIT) */
enum
{
	CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT = 4,
	CUSTOM_EDITION_BITMAP_FORCE_HUD_HIGH_RESOLUTION_SCALE_BIT = 7,
};

/* ---------- public code */

real custom_edition_hud_bitmap_scale(
	long bitmap_group_index)
{
	struct bitmap_group const *group;

	if (!custom_edition_cache_tags_loaded() || bitmap_group_index == NONE)
		return 1.0f;
	group = bitmap_group_get(bitmap_group_index);
	if (TEST_FLAG(group->flags, CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT) ||
		TEST_FLAG(group->flags, CUSTOM_EDITION_BITMAP_FORCE_HUD_HIGH_RESOLUTION_SCALE_BIT))
	{
		return 0.5f;
	}

	return 1.0f;
}
