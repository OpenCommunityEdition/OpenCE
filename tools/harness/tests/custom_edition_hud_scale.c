#include "harness.h"

struct bitmap_group
{
	unsigned short flags;
};
static struct bitmap_group groups[4];
static boolean tags_loaded = TRUE;
static boolean custom_edition_cache_tags_loaded(void) { return tags_loaded; }
static struct bitmap_group *bitmap_group_get(long index)
{
	CHECK(index >= 0 && index < 4, "bitmap group %ld read", index);
	return &groups[index];
}
#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argv[1];

	/* 0: no flags, 1: half HUD scale, 2: force high resolution scale, 3: both */
	groups[1].flags = FLAG(4);
	groups[2].flags = FLAG(7);
	groups[3].flags = FLAG(4) | FLAG(7) | FLAG(0);
	CASE("no-flags")
	{
		CHECK(custom_edition_hud_bitmap_scale(0) == 1.0f, "a bitmap without the flags scaled");
	}
	CASE("half")
	{
		CHECK(custom_edition_hud_bitmap_scale(1) == 0.5f, "half HUD scale not halved");
	}
	CASE("force")
	{
		CHECK(custom_edition_hud_bitmap_scale(2) == 0.5f, "force high resolution scale not halved");
	}
	CASE("both")
	{
		/* (halved once, as the placements are: cache_file_formats.c) */
		CHECK(custom_edition_hud_bitmap_scale(3) == 0.5f, "both flags not halved once");
	}
	CASE("none")
	{
		CHECK(custom_edition_hud_bitmap_scale(NONE) == 1.0f, "no bitmap scaled");
	}
	CASE("xbox-map")
	{
		/* an Xbox (or MCC) map's bitmaps: their flags are not Halo PC's */
		tags_loaded = FALSE;
		CHECK(custom_edition_hud_bitmap_scale(1) == 1.0f && custom_edition_hud_bitmap_scale(2) == 1.0f,
			"an Xbox map's bitmap scaled");
	}
	return 0;
}
