/*
TEXTURE_PREUPLOAD.C

Priority-ordered map-load and BSP-switch texture pre-upload.

Eliminates first-view gameplay hitches across retail Xbox and Custom Edition
maps by loading and uploading the active scene's textures during map load
(and mid-level BSP transitions), strictly bounded within the active cache's
headroom so pre-upload never triggers LRU self-eviction. MCC maps keep their
own dedicated mcc_bitmaps_prepare_gpu() pathway.
*/

#include "cseries.h"
#include "errors.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "cache/texture_cache.h"
#include "objects/object_definitions.h"
#include <xtl.h>
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_internal.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

#include "custom_edition_cache.h"
#include "loading_screen.h"
#include "texture_preupload.h"

#ifdef HALO_ANDROID
#include "../../android/include/android_render_policy.h"
#endif

#include <stdlib.h>
#include <string.h>

/* cseries redirects free() to debug_free while calloc/malloc/realloc come from
the C runtime; match all temporary allocations to the C runtime heap */
#undef malloc
#undef calloc
#undef realloc
#undef free

extern int config_boolean(char const *name);
extern int config_server_mode_enabled(void);
extern boolean mcc_cache_tags_loaded(void);
extern void *cache_files_tag_instances(long *count);
extern int halo_texture_prepare(const void *d3d_texture);
extern void platform_log(const char *format, ...);

/* cache_files.c tag instance table entry (identical layout to custom_edition_bitmaps.c). */
struct preupload_tag_instance
{
	long group_tag;
	long parent_group_tags[2];
	long tag_index;
	char *name;
	void *base_address;
	unsigned long unused[2];
};

typedef char verify_preupload_tag_instance_size[
	sizeof(struct preupload_tag_instance) == 0x20 ? 1 : -1];

enum
{
	PREUPLOAD_OBJECT_GROUP_TAG = 'obje',
	PREUPLOAD_PIPELINE_WINDOW = 32,
	PREUPLOAD_BITMAP_CACHED_BIT = 7,
	PREUPLOAD_ANDROID_CE_BUDGET = 96UL * 1024UL * 1024UL
};

struct preupload_list
{
	struct bitmap_data **items;
	unsigned long count;
	unsigned long capacity;
	struct bitmap_data **seen;
	unsigned long seen_mask;
	unsigned long seen_count;
};

static unsigned long preupload_ptr_hash(const void *ptr)
{
	unsigned long v = (unsigned long)ptr;

	v = (v >> 4) ^ (v >> 13);
	return v * 2654435761UL;
}

static boolean preupload_seen_grow(struct preupload_list *list)
{
	unsigned long new_cap = list->seen_mask ? (list->seen_mask + 1) * 2 : 1024;
	struct bitmap_data **table = calloc(new_cap, sizeof(*table));
	unsigned long i, mask = new_cap - 1;

	if (!table)
		return FALSE;
	if (list->seen)
	{
		unsigned long old_cap = list->seen_mask + 1;

		for (i = 0; i < old_cap; i++)
		{
			struct bitmap_data *bmp = list->seen[i];

			if (bmp)
			{
				unsigned long slot = preupload_ptr_hash(bmp) & mask;

				while (table[slot])
					slot = (slot + 1) & mask;
				table[slot] = bmp;
			}
		}
		free(list->seen);
	}
	list->seen = table;
	list->seen_mask = mask;
	return TRUE;
}

static void preupload_list_add(struct preupload_list *list, struct bitmap_data *bitmap)
{
	unsigned long slot;

	if (!bitmap || bitmap->width <= 0 || bitmap->height <= 0 || bitmap->depth <= 0)
		return;
	/* (only pre-upload map-owned cached bitmaps; skip synthetic non-cached
	placeholders from menu_tags.c / text_hires.c / hud_hires_tags.c) */
	if (!TEST_FLAG(bitmap->flags, PREUPLOAD_BITMAP_CACHED_BIT))
		return;
	if (!list->seen || (list->seen_count + 1) * 2 >= (list->seen_mask + 1))
	{
		if (!preupload_seen_grow(list))
			return;
	}
	slot = preupload_ptr_hash(bitmap) & list->seen_mask;
	while (list->seen[slot])
	{
		if (list->seen[slot] == bitmap)
			return;
		slot = (slot + 1) & list->seen_mask;
	}
	if (list->count == list->capacity)
	{
		unsigned long new_cap = list->capacity ? list->capacity * 2 : 512;
		struct bitmap_data **grown = realloc(list->items, new_cap * sizeof(*grown));

		if (!grown)
			return;
		list->items = grown;
		list->capacity = new_cap;
	}
	list->seen[slot] = bitmap;
	list->seen_count++;
	list->items[list->count++] = bitmap;
}

static void preupload_list_dispose(struct preupload_list *list)
{
	free(list->items);
	free(list->seen);
	memset(list, 0, sizeof(*list));
}

static void preupload_add_bitmap_tag(struct preupload_list *list, long tag_index)
{
	struct bitmap_group *group;
	long i;

	if (tag_index == NONE || !tag_index_is_group(tag_index, BITMAP_GROUP_TAG))
		return;
	group = bitmap_group_get(tag_index);
	if (!group)
		return;
	for (i = 0; i < group->bitmaps.count; i++)
	{
		struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(tag_index, i);

		if (bitmap)
			preupload_list_add(list, bitmap);
	}
}

static void preupload_add_predicted_block(struct preupload_list *list, struct tag_block const *block)
{
	long i;

	if (!block || block->count <= 0 || !block->address)
		return;
	for (i = 0; i < block->count; i++)
	{
		struct predicted_resource const *res = TAG_BLOCK_GET_ELEMENT(
			(struct tag_block *)block, i, struct predicted_resource);

		if (res->type == _predicted_resource_bitmap &&
			res->tag_index != NONE &&
			tag_index_is_group(res->tag_index, BITMAP_GROUP_TAG))
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(
				res->tag_index, res->resource_index);

			if (bitmap)
				preupload_list_add(list, bitmap);
		}
	}
}

static void preupload_collect_bsp(struct preupload_list *list)
{
	struct structure_bsp *bsp = global_structure_bsp_get();
	long c;

	if (!bsp)
		return;
	if (bsp->lightmap_group.index != NONE)
		preupload_add_bitmap_tag(list, bsp->lightmap_group.index);
	for (c = 0; c < bsp->clusters.count; c++)
	{
		struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(
			&bsp->clusters, c, struct structure_cluster);

		preupload_add_predicted_block(list, &cluster->predicted_resources);
	}
}

static void preupload_collect_map(struct preupload_list *list)
{
	struct scenario *scenario = global_scenario_try_and_get();
	struct preupload_tag_instance *instances;
	long count = 0, i;

	/* Tier 1a: active structure BSP lightmaps & cluster predicted resources. */
	preupload_collect_bsp(list);

	/* Tier 1b: scenario UI predicted resources. */
	if (scenario)
		preupload_add_predicted_block(list, &scenario->predicted_ui_resources);

	instances = (struct preupload_tag_instance *)cache_files_tag_instances(&count);
	if (!instances || count <= 0)
		return;

	/* tier 1c: object predicted bitmaps (scenery, vehicles, bipeds, weapons,
	equipment, devices) */
	for (i = 0; i < count; i++)
	{
		struct preupload_tag_instance const *inst = &instances[i];

		if (!inst->base_address)
			continue;
		if (inst->group_tag == PREUPLOAD_OBJECT_GROUP_TAG ||
			inst->parent_group_tags[0] == PREUPLOAD_OBJECT_GROUP_TAG ||
			inst->parent_group_tags[1] == PREUPLOAD_OBJECT_GROUP_TAG)
		{
			struct object_definition const *obj = (struct object_definition const *)inst->base_address;

			preupload_add_predicted_block(list, &obj->object.predicted_resources);
		}
	}

	/* tier 2: remaining bitmap tags in the map (fills remaining budget
	without evicting tier 1) */
	for (i = 0; i < count; i++)
	{
		struct preupload_tag_instance const *inst = &instances[i];

		if (inst->base_address && inst->group_tag == BITMAP_GROUP_TAG)
			preupload_add_bitmap_tag(list, inst->tag_index);
	}
}

static unsigned long preupload_budget_bytes(void)
{
#ifdef HALO_ANDROID
	if (android_texture_fixes && custom_edition_cache_tags_loaded())
		return PREUPLOAD_ANDROID_CE_BUDGET;
#endif
	/* 75% of xbox_texture_cache: 192 MiB Desktop, 16.5 MiB Android/WebGL. */
	return (unsigned long)((HALO_PORT_TEXTURE_CACHE_SIZE / 4UL) * 3UL);
}

static unsigned long preupload_bitmap_charge(struct bitmap_data *bitmap)
{
	long hw_size;
	unsigned long size;

	if (!bitmap || !TEST_FLAG(bitmap->flags, PREUPLOAD_BITMAP_CACHED_BIT))
		return 0;
	hw_size = rasterizer_xbox_bitmap_get_pixel_data_size(bitmap);
	if (hw_size < bitmap->pixels_size)
		hw_size = bitmap->pixels_size;
	if (hw_size <= 0)
		return 0;
	size = (unsigned long)hw_size;
	/* (xbox_texture_cache allocates in 16 KiB lruv pages; charge exact page
	occupancy so pre-upload never overflows the arena and self-evicts) */
#ifdef HALO_ANDROID
	if (!(android_texture_fixes && custom_edition_cache_tags_loaded()))
#endif
	{
		size = (size + 0x3fffUL) & ~0x3fffUL;
	}
	return size;
}

static int preupload_compare_offset(const void *a, const void *b)
{
	const struct bitmap_data *ba = *(const struct bitmap_data * const *)a;
	const struct bitmap_data *bb = *(const struct bitmap_data * const *)b;
	unsigned long oa = (unsigned long)ba->pixels_offset;
	unsigned long ob = (unsigned long)bb->pixels_offset;

	if (oa < ob)
		return -1;
	if (oa > ob)
		return 1;
	return 0;
}

static void preupload_execute(struct preupload_list *list, const char *label, boolean pulse_loading)
{
	unsigned long budget = preupload_budget_bytes();
	unsigned long spent = 0, uploaded = 0, skipped_budget = 0;
	unsigned long i, queued = 0;
	struct bitmap_data **selected;
	unsigned long selected_count = 0;
	DWORD start_ms;

	if (!list->count)
		return;
	selected = malloc(list->count * sizeof(*selected));
	if (!selected)
		return;

	/* (select in priority order within budget so the total pinned working
	set in this tick never exceeds 75% of cache capacity) */
	for (i = 0; i < list->count; i++)
	{
		struct bitmap_data *bitmap = list->items[i];
		unsigned long charge = preupload_bitmap_charge(bitmap);

		if (charge > budget - spent)
		{
			skipped_budget++;
			continue;
		}
		spent += charge;
		selected[selected_count++] = bitmap;
	}

	/* (selected bitmaps fit without evicting one another; sort by file
	offset so disk reads stream sequentially) */
	if (selected_count > 1)
		qsort(selected, selected_count, sizeof(*selected), preupload_compare_offset);

	start_ms = GetTickCount();
	/* Overlap async cache reads (window of 32) with hot-cache CPU decode and GL upload. */
	for (i = 0; i < selected_count; i++)
	{
		void *hardware_format;

		while (queued < selected_count && queued < i + PREUPLOAD_PIPELINE_WINDOW)
		{
			_texture_cache_bitmap_get_hardware_format(selected[queued], FALSE, TRUE);
			queued++;
		}
		hardware_format = _texture_cache_bitmap_get_hardware_format(selected[i], TRUE, TRUE);
		if (hardware_format && halo_texture_prepare(hardware_format))
			uploaded++;
		if (pulse_loading && selected_count > 0)
		{
			float p = 0.25f + 0.70f * ((float)(i + 1) / (float)selected_count);

			loading_screen_set_progress(p);
		}
	}

	free(selected);
	platform_log("textures: pre-uploaded %lu/%lu bitmaps (%lu KiB, %lu over budget) for %s in %lu ms",
		uploaded, list->count, spent / 1024UL, skipped_budget, label ? label : "map",
		(unsigned long)(GetTickCount() - start_ms));
}

void texture_preupload_new_map(void)
{
	struct preupload_list list;

	if (mcc_cache_tags_loaded() ||
		!config_boolean("display.texture_preupload") ||
		config_boolean("debug.null_renderer") ||
		config_server_mode_enabled())
		return;
	memset(&list, 0, sizeof(list));
	preupload_collect_map(&list);
	preupload_execute(&list, "map", TRUE);
	preupload_list_dispose(&list);
}

void texture_preupload_structure_bsp(void)
{
	struct preupload_list list;

	if (mcc_cache_tags_loaded() ||
		!config_boolean("display.texture_preupload") ||
		config_boolean("debug.null_renderer") ||
		config_server_mode_enabled())
		return;
	/* (advance the cache tick before pre-uploading the new BSP so
	previous-frame blocks from the old BSP can be evicted while newly
	loaded BSP blocks stay protected against self-eviction) */
	texture_cache_idle();
	memset(&list, 0, sizeof(list));
	preupload_collect_bsp(&list);
	preupload_execute(&list, "bsp", FALSE);
	preupload_list_dispose(&list);
}
