#ifndef ADVANCED_DECALS_H
#define ADVANCED_DECALS_H

#include "halo_decal_projection.h"

enum
{
	ADVANCED_DECAL_MAXIMUM_COUNT = 1024,
	ADVANCED_DECAL_MAXIMUM_BYTES = 1024 * 1024,
	ADVANCED_DECAL_MAXIMUM_RECORD_BYTES = 16 * 1024,
	ADVANCED_DECAL_NONE = -1
};

/* the record owns its entire variable-sized geometry and attachment data.
The pool lives outside saved game memory; indices are only valid until removal. */
struct advanced_decal_record
{
	long object_index;
	unsigned int bytes;
	void *data;
	int previous, next;
};

struct advanced_decal_statistics
{
	unsigned int count, bytes, peak_count, peak_bytes;
	unsigned long created, evicted, rejected, allocation_failures;
	unsigned long projections, no_mesh, no_hit, too_complex, expired, invalidated, rendered, hidden;
};

enum advanced_decal_event
{
	_advanced_decal_projection,
	_advanced_decal_no_mesh,
	_advanced_decal_no_hit,
	_advanced_decal_too_complex,
	_advanced_decal_expired,
	_advanced_decal_invalidated,
	_advanced_decal_rendered,
	_advanced_decal_hidden
};

void advanced_decals_note(enum advanced_decal_event event);
void advanced_decals_begin_map(int requested_mode);
void advanced_decals_end_map(void);
void advanced_decals_clear(void);
void advanced_decals_update_mode(int requested_mode, int menu_open);
int advanced_decals_mode(void);
int advanced_decals_allocate(long object_index, unsigned int bytes);
void advanced_decals_remove(int index);
struct advanced_decal_record *advanced_decals_get(int index);
int advanced_decals_first(void);
struct advanced_decal_statistics const *advanced_decals_statistics(void);

#endif
