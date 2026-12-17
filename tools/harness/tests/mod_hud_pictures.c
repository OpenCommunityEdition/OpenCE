#include "harness.h"

/* Both mods supply the same tag. Put their pictures in one hash bucket. */
#define FILE_BUCKET_COUNT 1
#define MAXIMUM_PATH_LENGTH 64
#define HIRES_FILE_EXTENSION ".hires.png"
#define _bitmap_type_2d 0
struct port_mod_file { long next, mod; const char *key; };
static struct {
	long file_count, buckets[1];
	struct port_mod_file files[3];
} port_mods = {3, {1}, {{-1, 2, "icon.bitmap"}, {2, 1, "icon.hires.png"}, {-1, 2, "other.hires.png"}}};
struct bitmap_data { long type, cache_block_index; void *base_address; };
struct mod_bitmap
{
	struct { struct { long count; } bitmaps; } group;
	struct bitmap_data bitmaps[1];
	long file, hires_file;
	struct mod_bitmap *next_hires;
};
static struct {
	long override_count;
	struct { struct mod_bitmap *bitmap; } overrides[1];
	struct mod_bitmap *hires;
	unsigned long hires_scan;
} mod_bitmaps_globals;

static unsigned long scan, uploads, deletes, reads;
static unsigned long port_mods_scans(void) { return scan; }
#define PLATFORM_PHYSICAL_TO_VIRTUAL(data) ((void *)(data))
#define platform_log(...) ((void)0)
#define xgpu_gl_ready() 1
static int port_mods_file_stamp(long file, unsigned long *size, unsigned long *stamp)
{
	*size = 200;
	return 1;
}
static int port_mods_file_read(long file, unsigned long offset, unsigned char *out, unsigned long bytes)
{
	reads++;
	return 1;
}
static int png_decode_ihdr(const unsigned char *png, unsigned long size, unsigned long *w,
	unsigned long *h, unsigned long *channels, unsigned long *bytes)
{
	*w = *h = 1024;
	return 1;
}
static unsigned char *png_decode(const unsigned char *png, unsigned long size, unsigned long *w, unsigned long *h)
{
	return malloc(1);
}
static unsigned int png_pixels_texture(unsigned char *pixels, unsigned long w, unsigned long h, unsigned long *levels)
{
	free(pixels);
	*levels = 11;
	return ++uploads;
}
static void glDeleteTextures(int count, unsigned int *texture) { deletes += count; }

#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argv[1];
	struct mod_bitmap bitmap = {0};
	unsigned long resource[2] = {0, 4096}, levels = 0;
	long i;

	bitmap.group.bitmaps.count = 1;
	bitmap.bitmaps[0].base_address = (void *)resource[1];
	mod_bitmaps_globals.override_count = 1;
	mod_bitmaps_globals.overrides[0].bitmap = &bitmap;
	hires_files_find();
	CASE("owner")
	{
		CHECK(hud_hires_mod_file(resource) == NONE, "borrowed a lower-priority picture");
		port_mods.files[2].key = "icon.hires.png";
		hires_files_find();
		CHECK(hud_hires_mod_file(resource) == 2, "missed the supplying mod's picture");
		bitmap.bitmaps[0].cache_block_index = NONE;
		CHECK(hud_hires_mod_file(resource) == NONE, "used a nonresident bitmap");
	}
	else CASE("reload")
	{
		port_mods.files[2].key = "icon.hires.png";
		scan++;
		hires_files_find();
		CHECK(hud_hires_mod_file(resource) == 2, "an added picture was missed");
		CHECK(hud_hires_mod_texture(2, 128, 128, &levels) == 1, "first upload failed");
		scan++;
		CHECK(hud_hires_mod_file(resource) == NONE, "old index used during rescan");
		port_mods.files[2].key = "other.hires.png";
		hires_files_find();
		CHECK(hud_hires_mod_file(resource) == NONE, "removed picture became its successor");
		CHECK(hud_hires_mod_texture(2, 128, 128, &levels) == 2, "reused the old slot's pixels");
		CHECK(!deletes, "deleted during draw");
		hud_hires_mod_end_frame();
		CHECK(deletes == 1, "old scan survived the frame");
	}
	else CASE("fit")
	{
		CHECK(!hud_hires_mod_texture(0, 128, 64, &levels), "unequal scale accepted");
		CHECK(hud_hires_mod_texture(0, 128, 128, &levels) && levels == 11, "mismatch poisoned a valid fit");
		CHECK(!hud_hires_mod_texture(0, 1024, 1024, &levels), "1x accepted on cache hit");
		CHECK(!hud_hires_mod_texture(0, 100, 100, &levels), "fractional scale accepted");
	}
	else CASE("budget")
	{
		unsigned long first_reads;

		for (i = 0; i < 9; i++)
			CHECK(hud_hires_mod_texture(i, 128, 128, &levels), "picture %ld did not fit", i);
		first_reads = reads;
		hud_hires_mod_end_frame();
		for (i = 0; i < 9; i++)
			CHECK(hud_hires_mod_texture(i, 128, 128, &levels), "picture %ld lost", i);
		CHECK(uploads == 9 && reads == first_reads, "nine pictures thrashed");
		for (; i < 12; i++)
			CHECK(hud_hires_mod_texture(i, 128, 128, &levels), "picture %ld did not fit", i);
		CHECK(mod_texture_bytes == 12UL * 5592404UL, "wrong mip charge");
		CHECK(!hud_hires_mod_texture(12, 128, 128, &levels) && !deletes, "mid-frame eviction or overcommit");
		hud_hires_mod_end_frame();
		CHECK(!deletes, "evicted active pictures");
		hud_hires_mod_texture(0, 128, 128, &levels);
		hud_hires_mod_texture(12, 128, 128, &levels);
		hud_hires_mod_end_frame();
		CHECK(deletes == 11 && hud_hires_mod_texture(0, 128, 128, &levels) == 1, "lost the active picture");
		CHECK(hud_hires_mod_texture(12, 128, 128, &levels), "did not retry after space became available");
	}
	else return 2;
	return 0;
}
