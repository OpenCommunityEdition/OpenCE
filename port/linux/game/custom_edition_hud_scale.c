/*
CUSTOM_EDITION_HUD_SCALE.C

Halo PC's high resolution HUD bitmaps on Custom Edition maps, by the bitmap
flags the halopc-restored tags are made for (Invader's bitmap.json): "half
hud scale" draws a HUD bitmap at half its size and "quarter hud scale" at a
quarter, so that a bitmap with two or four times the pixels keeps the HUD's
480p size. The halopc-restored HUD's bitmaps set both, the half for MCC and
the quarter for Halo PC (README, "HUD scale is still 480p"), and draw at a
quarter: the stock HUD's size. "disable highres scale" keeps an element's
high resolution scale from halving the bitmap as well.

Loading the map scales the placements of the HUD's elements that draw one
(hud_placement_convert, cache_file_formats.c), but a few things are drawn
from a bitmap with no placement of their own: the triangle over each
teammate and the gap between it and their name (hud.c), the waypoints'
arrows (hud_nav_points.c), the damage indicators (hud_unit.c), and the
digits, which a number's placement does not scale (hud_draw_numbers). Those
take the bitmap's scale here. MCC maps have their own HUD canvas (mcc_hud.c)
and Xbox maps no such flags: neither is scaled. A map whose flags Halo PC
ignores (disable_bitmap_hud_scale_flags) has them cleared as it loads.

From ChupathingyCE's Halo PC HD HUD support (pull request #352, by Boom Pen,
GPL-3.0-or-later), which scales them as it draws them; the flags are those
Chimera (SnowyMouse) reads, as cache_file_formats.c has them.
*/

#include "cseries.h"
#include "bitmaps/bitmap_group.h"
#include "tag_files/tag_groups.h"
#include "custom_edition_cache.h"
#include "custom_edition_hud_scale.h"

/* ---------- public code */

real custom_edition_hud_bitmap_scale(
	long bitmap_group_index)
{
	struct bitmap_group const *group;

	if (!custom_edition_cache_tags_loaded() || bitmap_group_index == NONE)
		return 1.0f;
	group = bitmap_group_get(bitmap_group_index);
	if (TEST_FLAG(group->flags, CUSTOM_EDITION_BITMAP_QUARTER_HUD_SCALE_BIT))
		return 0.25f;
	if (TEST_FLAG(group->flags, CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT))
		return 0.5f;

	return 1.0f;
}

boolean custom_edition_hud_bitmap_ignores_high_resolution_scale(
	long bitmap_group_index)
{
	return custom_edition_cache_tags_loaded() && bitmap_group_index != NONE &&
		TEST_FLAG(bitmap_group_get(bitmap_group_index)->flags, CUSTOM_EDITION_BITMAP_DISABLE_HIGH_RESOLUTION_SCALE_BIT);
}
