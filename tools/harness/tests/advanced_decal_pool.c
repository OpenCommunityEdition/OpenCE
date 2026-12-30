/* The separate, non-saved render decal pool and its mode lifecycle. */
#include "harness.h"
#include "advanced_decals.h"
#include "advanced_decals.c"

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct advanced_decal_statistics const *stats = advanced_decals_statistics();
	int index, i, first_index, second_index;

	CASE("inactive")
	{
		CHECK(advanced_decals_allocate(1, 64) == ADVANCED_DECAL_NONE, "allocated outside a map");
		advanced_decals_begin_map(_decal_projection_classic);
		CHECK(advanced_decals_allocate(1, 64) == ADVANCED_DECAL_NONE, "allocated in Classic");
		advanced_decals_update_mode(_decal_projection_basic, 0);
		CHECK(advanced_decals_allocate(1, 64) == ADVANCED_DECAL_NONE, "allocated in Basic");
		advanced_decals_update_mode(_decal_projection_advanced, 0);
		CHECK(advanced_decals_allocate(1, 64) != ADVANCED_DECAL_NONE, "could not allocate in Advanced");
		advanced_decals_end_map();
		CHECK(!stats->count && !stats->bytes && advanced_decals_first() == ADVANCED_DECAL_NONE, "map unload leaked decals");
		CHECK(advanced_decals_allocate(1, 64) == ADVANCED_DECAL_NONE, "allocated after map unload");
	}
	else CASE("count")
	{
		advanced_decals_begin_map(_decal_projection_advanced);
		for (i = 0; i < ADVANCED_DECAL_MAXIMUM_COUNT; i++)
			CHECK(advanced_decals_allocate(i + 1, 1) != ADVANCED_DECAL_NONE, "count allocation failed");
		CHECK(stats->count == ADVANCED_DECAL_MAXIMUM_COUNT && stats->bytes == ADVANCED_DECAL_MAXIMUM_COUNT, "incorrect count budget");
		first_index = advanced_decals_first();
		second_index = advanced_decals_get(first_index)->next;
		index = advanced_decals_allocate(99999, 1);
		CHECK(index != ADVANCED_DECAL_NONE && stats->evicted == 1 && stats->count == ADVANCED_DECAL_MAXIMUM_COUNT, "count budget failed to evict");
		CHECK(advanced_decals_first() == second_index && advanced_decals_get(index)->object_index == 99999, "did not evict oldest");
		CHECK(stats->peak_count == ADVANCED_DECAL_MAXIMUM_COUNT && stats->created == ADVANCED_DECAL_MAXIMUM_COUNT + 1, "incorrect count diagnostics");
	}
	else CASE("bytes")
	{
		advanced_decals_begin_map(_decal_projection_advanced);
		for (i = 0; i < ADVANCED_DECAL_MAXIMUM_BYTES / ADVANCED_DECAL_MAXIMUM_RECORD_BYTES; i++)
			CHECK(advanced_decals_allocate(i+1, ADVANCED_DECAL_MAXIMUM_RECORD_BYTES) != ADVANCED_DECAL_NONE, "byte allocation failed");
		CHECK(stats->bytes == ADVANCED_DECAL_MAXIMUM_BYTES && stats->count < ADVANCED_DECAL_MAXIMUM_COUNT, "incorrect bytes budget");
		first_index = advanced_decals_first();
		CHECK(advanced_decals_allocate(9999, ADVANCED_DECAL_MAXIMUM_RECORD_BYTES + 1) == ADVANCED_DECAL_NONE, "oversized decal accepted");
		CHECK(advanced_decals_allocate(9999, 0) == ADVANCED_DECAL_NONE, "zero-sized decal accepted");
		CHECK(advanced_decals_allocate(-1, 8) == ADVANCED_DECAL_NONE, "missing object accepted");
		CHECK(stats->rejected == 3 && !stats->evicted && advanced_decals_first() == first_index, "invalid request evicted a valid mark");
		second_index = advanced_decals_get(first_index)->next;
		CHECK(advanced_decals_allocate(9999, 1) != ADVANCED_DECAL_NONE, "byte budget failed to evict");
		CHECK(stats->evicted == 1 && advanced_decals_first() == second_index && stats->peak_bytes == ADVANCED_DECAL_MAXIMUM_BYTES, "wrong byte eviction order");
		CHECK(stats->bytes == ADVANCED_DECAL_MAXIMUM_BYTES - ADVANCED_DECAL_MAXIMUM_RECORD_BYTES + 1, "wrong remaining byte accounting");
	}
	else CASE("mode")
	{
		advanced_decals_begin_map(_decal_projection_advanced);
		index = advanced_decals_allocate(1, 64);
		CHECK(index != ADVANCED_DECAL_NONE, "allocation failed");
		advanced_decals_update_mode(_decal_projection_basic, 1);
		CHECK(advanced_decals_mode() == _decal_projection_advanced && advanced_decals_get(index), "cleared while menu open");
		advanced_decals_update_mode(_decal_projection_advanced, 1);
		advanced_decals_update_mode(_decal_projection_advanced, 0);
		CHECK(advanced_decals_get(index) && stats->count == 1, "cancelled selection cleared decals");
		advanced_decals_update_mode(_decal_projection_basic, 0);
		CHECK(advanced_decals_mode() == _decal_projection_basic && !advanced_decals_get(index) && !stats->bytes, "mode change did not clear on menu close");
		advanced_decals_update_mode(_decal_projection_advanced, 0);
		CHECK(advanced_decals_allocate(2, 128) != ADVANCED_DECAL_NONE, "failed to reenable");
		advanced_decals_clear(); /* checkpoint restore */
		CHECK(!stats->bytes && !stats->count && advanced_decals_mode() == _decal_projection_advanced, "checkpoint did not clear or disabled mode");
		CHECK(advanced_decals_allocate(3, 128) != ADVANCED_DECAL_NONE, "checkpoint prevented later decals");
		advanced_decals_begin_map(_decal_projection_advanced);
		CHECK(!stats->bytes && !stats->count && advanced_decals_mode() == _decal_projection_advanced, "map restart retained decals");
	}
	else CASE("remove")
	{
		advanced_decals_begin_map(_decal_projection_advanced);
		first_index = advanced_decals_allocate(10, 64);
		index = advanced_decals_allocate(11, 128);
		second_index = advanced_decals_allocate(12, 256);
		CHECK(first_index != ADVANCED_DECAL_NONE && index != ADVANCED_DECAL_NONE && second_index != ADVANCED_DECAL_NONE, "allocation failed");
		memset(advanced_decals_get(second_index)->data, 0x7f, 256);
		advanced_decals_remove(index);
		CHECK(!advanced_decals_get(index) && stats->count == 2 && stats->bytes == 320, "middle removal had wrong accounting");
		CHECK(advanced_decals_get(first_index)->next == second_index && advanced_decals_get(second_index)->previous == first_index, "middle removal broke eviction links");
		CHECK(((unsigned char *)advanced_decals_get(second_index)->data)[255] == 0x7f, "another record's data changed");
		advanced_decals_remove(first_index);
		CHECK(advanced_decals_first() == second_index, "head removal broke links");
		advanced_decals_remove(second_index);
		CHECK(advanced_decals_first() == ADVANCED_DECAL_NONE && !stats->count && !stats->bytes, "last removal broke links");
		advanced_decals_remove(second_index);
		CHECK(stats->count == 0 && stats->bytes == 0, "double remove underflowed stats");
	}
	else
		return 2;
	advanced_decals_end_map();
	return 0;
}
