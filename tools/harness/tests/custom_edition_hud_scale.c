#include "harness.h"

struct bitmap_group
{
	unsigned short flags;
};
static struct bitmap_group groups[5];
static boolean tags_loaded = TRUE;
static boolean custom_edition_cache_tags_loaded(void) { return tags_loaded; }
static struct bitmap_group *bitmap_group_get(long index)
{
	CHECK(index >= 0 && index < 5, "bitmap group %ld read", index);
	return &groups[index];
}
#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argv[1];

	/* 0: no flags, 1: half HUD scale, 2: quarter HUD scale, 3: both (as the
	halopc-restored HUD's are), 4: disable high resolution scale alone */
	groups[1].flags = FLAG(4);
	groups[2].flags = FLAG(7);
	groups[3].flags = FLAG(4) | FLAG(7) | FLAG(0);
	groups[4].flags = FLAG(8);
	CASE("no-flags")
	{
		CHECK(custom_edition_hud_bitmap_scale(0) == 1.0f, "a bitmap without the flags scaled");
		CHECK(!custom_edition_hud_bitmap_ignores_high_resolution_scale(0), "a bitmap without the flags ignores it");
	}
	CASE("half")
	{
		CHECK(custom_edition_hud_bitmap_scale(1) == 0.5f, "half HUD scale not halved");
	}
	CASE("quarter")
	{
		CHECK(custom_edition_hud_bitmap_scale(2) == 0.25f, "quarter HUD scale not a quarter");
	}
	CASE("both")
	{
		/* (the halopc-restored HUD's: a quarter, the stock HUD's size, not
		the eighth the two would multiply to) */
		CHECK(custom_edition_hud_bitmap_scale(3) == 0.25f, "both flags not a quarter");
	}
	CASE("disable")
	{
		CHECK(custom_edition_hud_bitmap_scale(4) == 1.0f, "disable high resolution scale scaled the bitmap");
		CHECK(custom_edition_hud_bitmap_ignores_high_resolution_scale(4), "disable high resolution scale not read");
		CHECK(!custom_edition_hud_bitmap_ignores_high_resolution_scale(3), "another flag read as it");
	}
	CASE("none")
	{
		CHECK(custom_edition_hud_bitmap_scale(NONE) == 1.0f, "no bitmap scaled");
		CHECK(!custom_edition_hud_bitmap_ignores_high_resolution_scale(NONE), "no bitmap ignores it");
	}
	CASE("xbox-map")
	{
		/* an Xbox (or MCC) map's bitmaps: their flags are not Halo PC's */
		tags_loaded = FALSE;
		CHECK(custom_edition_hud_bitmap_scale(1) == 1.0f && custom_edition_hud_bitmap_scale(2) == 1.0f &&
			custom_edition_hud_bitmap_scale(3) == 1.0f, "an Xbox map's bitmap scaled");
		CHECK(!custom_edition_hud_bitmap_ignores_high_resolution_scale(4), "an Xbox map's bitmap ignores it");
	}
	return 0;
}
