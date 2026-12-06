#include "harness.h"
#include <stdint.h>

struct custom_edition_conversion_report
{
	int32_t hud_placements_rescaled;
};
#include "under_test.inc"

/* a placement: offset (4), width scale, height scale, scaling flags */
static uint8_t placement[0x10];
static struct custom_edition_conversion_report report;

static void placement_set(int high_resolution)
{
	memset(placement, 0, sizeof(placement));
	write_f32(placement + HUD_PLACEMENT_WIDTH_SCALE_OFFSET, 1.0f);
	write_f32(placement + HUD_PLACEMENT_HEIGHT_SCALE_OFFSET, 1.0f);
	write_u16(placement + HUD_PLACEMENT_SCALING_FLAGS_OFFSET,
		(uint16_t)(high_resolution ? 1U << HUD_SCALING_USE_HIGH_RESOLUTION_SCALE_BIT : 0));
	report.hud_placements_rescaled = 0;
}

/* a placement of an element (reads its flag, or an item doesn't) drawing a
bitmap with these flags, converted: its scale */
static float converted(int high_resolution, uint16_t bitmap_flags, int reads_high_resolution)
{
	placement_set(high_resolution);
	hud_placement_convert(placement, hud_bitmap_flags_scale(bitmap_flags),
		flag_is_set(bitmap_flags, BITMAP_DISABLE_HIGH_RESOLUTION_SCALE_BIT), reads_high_resolution, &report);
	CHECK(read_f32(placement + HUD_PLACEMENT_WIDTH_SCALE_OFFSET) == read_f32(placement + HUD_PLACEMENT_HEIGHT_SCALE_OFFSET),
		"width and height scaled apart");
	/* (cleared, so nothing halves it again, but for an item drawing an
	unflagged bitmap, which is left as it is) */
	CHECK(flag_is_set(read_u16(placement + HUD_PLACEMENT_SCALING_FLAGS_OFFSET), HUD_SCALING_USE_HIGH_RESOLUTION_SCALE_BIT) ==
		(high_resolution && !reads_high_resolution && hud_bitmap_flags_scale(bitmap_flags) == 1.0f),
		"the high resolution flag kept or cleared where it shouldn't be");
	return read_f32(placement + HUD_PLACEMENT_WIDTH_SCALE_OFFSET);
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];
	uint16_t const half = 1U << BITMAP_HALF_HUD_SCALE_BIT;
	uint16_t const quarter = 1U << BITMAP_QUARTER_HUD_SCALE_BIT;
	uint16_t const disable = 1U << BITMAP_DISABLE_HIGH_RESOLUTION_SCALE_BIT;

	CASE("stock")
	{
		/* Custom Edition's own HUD: the element's flag halves it */
		CHECK(converted(1, 0, TRUE) == 0.5f, "a high resolution element not halved");
		CHECK(converted(0, 0, TRUE) == 1.0f && !report.hud_placements_rescaled, "a plain element scaled");
	}
	CASE("half")
	{
		/* (a flagged bitmap at its flags' scale, the element's flag or not) */
		CHECK(converted(0, half, TRUE) == 0.5f, "a half scale bitmap not halved");
		CHECK(converted(1, half, TRUE) == 0.5f, "a half scale bitmap halved again by the element's flag");
	}
	CASE("quarter")
	{
		CHECK(converted(0, quarter, TRUE) == 0.25f, "a quarter scale bitmap not at a quarter");
		CHECK(converted(1, quarter, TRUE) == 0.25f, "a quarter scale bitmap halved again by the element's flag");
	}
	CASE("both")
	{
		/* the halopc-restored HUD's bitmaps: half and quarter, four times
		the stock ones' pixels, at a quarter, the ammo icons and meters of
		elements with the high resolution flag too */
		CHECK(converted(0, half | quarter, TRUE) == 0.25f, "both flags not a quarter");
		CHECK(converted(1, half | quarter, TRUE) == 0.25f, "both flags halved again by the element's flag");
	}
	CASE("disable")
	{
		CHECK(converted(1, disable, TRUE) == 1.0f, "disable high resolution scale did not keep it whole");
		CHECK(converted(1, quarter | disable, TRUE) == 0.25f, "disable high resolution scale took the quarter");
		CHECK(converted(1, 0, TRUE) == 0.5f, "the element's flag no longer halving an unflagged bitmap");
	}
	CASE("items")
	{
		/* a crosshair's or overlay's item: its bitmap's flags alone */
		CHECK(converted(1, 0, FALSE) == 1.0f, "an item halved by its placement's flag");
		CHECK(converted(1, quarter, FALSE) == 0.25f, "an item not scaled by its bitmap");
	}
	return 0;
}
