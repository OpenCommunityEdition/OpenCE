/* the render-geometry decal pool: none of its records or geometry occupy the
stock decal cache or the saved game. */
#include "advanced_decals.h"

#include <stdlib.h>
#include <string.h>

static struct advanced_decal_record records[ADVANCED_DECAL_MAXIMUM_COUNT];
static struct advanced_decal_statistics statistics;
static int first = ADVANCED_DECAL_NONE, last = ADVANCED_DECAL_NONE;
static int mode = _decal_projection_classic;
static int map_active;

struct advanced_decal_record *advanced_decals_get(int index)
{
	if (index < 0 || index >= ADVANCED_DECAL_MAXIMUM_COUNT || !records[index].data)
		return NULL;
	return &records[index];
}

int advanced_decals_first(void)
{
	return first;
}

struct advanced_decal_statistics const *advanced_decals_statistics(void)
{
	return &statistics;
}

void advanced_decals_note(enum advanced_decal_event event)
{
	if (mode != _decal_projection_advanced) return;
	switch (event)
	{
	case _advanced_decal_projection: statistics.projections++; break;
	case _advanced_decal_no_mesh: statistics.no_mesh++; statistics.rejected++; break;
	case _advanced_decal_no_hit: statistics.no_hit++; statistics.rejected++; break;
	case _advanced_decal_too_complex: statistics.too_complex++; statistics.rejected++; break;
	case _advanced_decal_expired: statistics.expired++; break;
	case _advanced_decal_invalidated: statistics.invalidated++; break;
	case _advanced_decal_rendered: statistics.rendered++; break;
	case _advanced_decal_hidden: statistics.hidden++; break;
	}
}

void advanced_decals_remove(int index)
{
	struct advanced_decal_record *record = advanced_decals_get(index);

	if (!record)
		return;
	if (record->previous != ADVANCED_DECAL_NONE)
		records[record->previous].next = record->next;
	else
		first = record->next;
	if (record->next != ADVANCED_DECAL_NONE)
		records[record->next].previous = record->previous;
	else
		last = record->previous;
	statistics.count--;
	statistics.bytes -= record->bytes;
	free(record->data);
	memset(record, 0, sizeof(*record));
}

void advanced_decals_clear(void)
{
	while (first != ADVANCED_DECAL_NONE)
		advanced_decals_remove(first);
	memset(&statistics, 0, sizeof(statistics));
}

void advanced_decals_update_mode(int requested_mode, int menu_open)
{
	if (!map_active || menu_open)
		return;
	if (requested_mode < _decal_projection_classic || requested_mode > _decal_projection_advanced)
		requested_mode = _decal_projection_classic;
	if (requested_mode != mode)
	{
		advanced_decals_clear();
		mode = requested_mode;
	}
}

void advanced_decals_begin_map(int requested_mode)
{
	advanced_decals_end_map();
	map_active = 1;
	advanced_decals_update_mode(requested_mode, 0);
}

void advanced_decals_end_map(void)
{
	advanced_decals_clear();
	map_active = 0;
	mode = _decal_projection_classic;
}

int advanced_decals_mode(void)
{
	return mode;
}

int advanced_decals_allocate(long object_index, unsigned int bytes)
{
	int index;
	struct advanced_decal_record *record;
	void *data;

	if (!map_active || mode != _decal_projection_advanced)
		return ADVANCED_DECAL_NONE;
	if (object_index == -1 || !bytes || bytes > ADVANCED_DECAL_MAXIMUM_RECORD_BYTES)
	{
		statistics.rejected++;
		return ADVANCED_DECAL_NONE;
	}

	/* allocate before evicting: an allocation failure must not erase an
	unrelated mark. At most one record's worth of temporary memory is held. */
	data = malloc(bytes);
	if (!data)
	{
		statistics.allocation_failures++;
		return ADVANCED_DECAL_NONE;
	}
	memset(data, 0, bytes);
	while (statistics.count >= ADVANCED_DECAL_MAXIMUM_COUNT ||
		statistics.bytes > ADVANCED_DECAL_MAXIMUM_BYTES - bytes)
	{
		advanced_decals_remove(first);
		statistics.evicted++;
	}
	for (index = 0; index < ADVANCED_DECAL_MAXIMUM_COUNT; index++)
		if (!records[index].data)
			break;
	record = &records[index];
	record->object_index = object_index;
	record->bytes = bytes;
	record->data = data;
	record->previous = last;
	record->next = ADVANCED_DECAL_NONE;
	if (last != ADVANCED_DECAL_NONE)
		records[last].next = index;
	else
		first = index;
	last = index;
	statistics.count++;
	statistics.bytes += bytes;
	statistics.created++;
	if (statistics.count > statistics.peak_count)
		statistics.peak_count = statistics.count;
	if (statistics.bytes > statistics.peak_bytes)
		statistics.peak_bytes = statistics.bytes;
	return index;
}
