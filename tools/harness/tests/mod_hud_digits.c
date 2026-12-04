#include "harness.h"
#include <math.h>

struct bitmap_group { unsigned short flags; struct { long count; } bitmaps; };
struct bitmap_data { unsigned short flags; long cache_block_index; void *hardware_format, *base_address; };
struct mod_bitmap { long tag_index; struct bitmap_group group; struct bitmap_data *bitmaps; real hud_scale; boolean digits; };
struct mod_bitmap_override { struct bitmap_group map_group; struct mod_bitmap *bitmap; };
struct tag_reference { long index; };
struct tag_iterator { long next; };

static struct bitmap_group live_group;
static struct mod_bitmap_override replacement;
static struct tag_reference digit_bitmap = { 0 };
static boolean ce_map;
#define bitmap_group_get(index) (&live_group)
#define override_get(index) (&replacement)
#define custom_edition_cache_tags_loaded() ce_map
#define tag_iterator_new(iterator, group) ((iterator)->next = 0)
#define tag_iterator_next(iterator) ((iterator)->next++ == 0 ? 0 : NONE)
#define tag_get(group, index) (&digit_bitmap)
#define difference(a, b) fabsf((a) - (b))
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define error(...) ((void)0)
#define console_warning(...) ((void)0)
#define bitmap_forget(made) ((void)0)

#include "under_test.inc"

static real digit_bitmap_scale(void)
{
	if (TEST_FLAG(live_group.flags, 4))
		return 0.5f;
	return custom_edition_hud_bitmap_scale(0);
}

int main(int argc, char **argv)
{
	struct mod_bitmap mod = { 0 };
	unsigned short map_flags = (unsigned short)atoi(argv[1]);
	unsigned short mod_flags = (unsigned short)atoi(argv[2]);
	int refused = atoi(argv[5]);
	real original_size, drawn_size;

	ce_map = atoi(argv[3]);
	mod.hud_scale = 1.0f / atoi(argv[4]);
	live_group.flags = map_flags;
	original_size = digit_bitmap_scale();
	mod.group.flags = mod_flags | FLAG(0);
	bitmap_plug(0, &replacement, &mod);
	CHECK(hud_digits_check() == refused, "digit replacement acceptance");
	if (!refused)
	{
		drawn_size = digit_bitmap_scale();
		CHECK(drawn_size / mod.hud_scale == original_size, "digit size changed from %g to %g",
			original_size, drawn_size / mod.hud_scale);
		CHECK(mod.group.flags == live_group.flags && TEST_FLAG(mod.group.flags, 0), "cached replacement flags");
		if (!ce_map)
			CHECK(TEST_FLAG(mod.group.flags, 7) == TEST_FLAG(mod_flags, 7), "non-CE flag changed");
		bitmap_unplug(0, &replacement);
	}
	CHECK(!replacement.bitmap && live_group.flags == map_flags, "map flags not restored");
	return 0;
}
