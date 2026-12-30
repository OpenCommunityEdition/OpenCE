/*
RASTERIZER_XBOX_DECALS.C

symbols in this file:
0014A5F0 01b0:
	_D3DDevice_SetRenderState (0000)
0014A7A0 0050:
	_D3DDevice_SetTextureStageState (0000)
0014A7F0 0120:
	_rasterizer_decal_vertices_purge_proc (0000)
0014A910 0090:
	_rasterizer_decal_vertices_locked_proc (0000)
0014A9A0 0040:
	__rasterizer_decals_update_function_pointers (0000)
0014A9E0 0220:
	_IDirect3DDevice8_SetRenderState@12 (0000)
0014AC00 0010:
	__rasterizer_decals_initialize_for_new_map (0000)
0014AC10 0040:
	__rasterizer_decals_dispose_from_old_map (0000)
0014AC50 0040:
	__rasterizer_decals_flush (0000)
0014AC90 0010:
	_rasterizer_decal_vertices_begin_update (0000)
0014ACA0 0010:
	_rasterizer_decal_vertices_end_update (0000)
0014ACB0 0070:
	__rasterizer_decal_vertices_new (0000)
0014AD20 0060:
	_IDirect3DDevice8_SetTextureStageState@16 (0000)
0014AD80 0030:
	_IDirect3DDevice8_DrawPrimitive@16 (0000)
0014ADB0 0070:
	__rasterizer_decal_vertices_delete (0000)
0014AE20 0010:
	_IDirect3DDevice8_SetStreamSource@16 (0000)
0014AE30 0070:
	__rasterizer_decals_end (0000)
0014AEA0 0020:
	_IDirect3DDevice8_SetVertexData4ub@24 (0000)
0014AEC0 0010:
	_D3DVertexBuffer_Unlock@4 (0000)
0014AED0 0010:
	_IDirect3DVertexBuffer8_Release@4 (0000)
0014AEE0 0010:
	_IDirect3DVertexBuffer8_Register@8 (0000)
0014AEF0 0020:
	_IDirect3DVertexBuffer8_Lock@20 (0000)
0014AF10 0010:
	_IDirect3DVertexBuffer8_Unlock@4 (0000)
0014AF20 0110:
	__rasterizer_decals_initialize (0000)
0014B030 00b0:
	__rasterizer_decals_dispose (0000)
0014B0E0 00d0:
	__rasterizer_decal_vertices_lock (0000)
0014B1B0 0010:
	__rasterizer_decal_vertices_unlock (0000)
0014B1C0 02d0:
	__rasterizer_decals_begin (0000)
0014B490 0350:
	__rasterizer_decals_draw (0000)
0028DD18 0058:
	_D3DPRIMITIVETOVERTEXCOUNT (0000)
0028DD70 0012:
	??_C@_0BC@JENGFNKJ@decal_index?$CB?$DNNONE?$AA@ (0000)
0028DD88 005d:
	??_C@_0FN@KMDPMKOA@?$CD?$CD?$CD?5ERROR?5decals?3?5deleting?5perma@ (0000)
0028DDE8 005a:
	??_C@_0FK@BJHCLOEJ@?$CD?$CD?$CD?5ERROR?5decals?3?5deleting?5locke@ (0000)
0028DE44 000f:
	??_C@_0P@MKLHCCBN@decal_index?$CB?$DN0?$AA@ (0000)
0028DE54 000c:
	??_C@_0M@LJKLFPHM@decal_index?$AA@ (0000)
0028DE60 0029:
	??_C@_0CJ@FLPDNPAK@lruv_has_locked_proc?$CIlocal_verte@ (0000)
0028DE8C 0038:
	??_C@_0DI@DFPBIFJA@c?3?2halo?2SOURCE?2rasterizer?2xbox?2r@ (0000)
0028DEC4 0013:
	??_C@_0BD@GMDLIMJM@local_vertex_cache?$AA@ (0000)
0028DED8 002a:
	??_C@_0CK@DKKOCKIP@cache_size?$CFsizeof?$CIstruct?5decal_v@ (0000)
0028DF04 0027:
	??_C@_0CH@FLDEKCGM@cache_size?$DOsizeof?$CIstruct?5decal_v@ (0000)
0028DF2C 0012:
	??_C@_0BC@NONEJICN@cache_index?$CB?$DNNONE?$AA@ (0000)
0028DF40 0013:
	??_C@_0BD@NBMEPDOH@decal?5vertex?5cache?$AA@ (0000)
0028DF54 001e:
	??_C@_0BO@OHOOIFNI@local_d3d_vertex_buffer?9?$DOData?$AA@ (0000)
0028DF74 000f:
	??_C@_0P@PKAEFIHO@decal?5vertices?$AA@ (0000)
0028DF84 0018:
	??_C@_0BI@PCGDDGMG@local_d3d_vertex_buffer?$AA@ (0000)
0028DF9C 0032:
	??_C@_0DC@BMDAFKAI@vertex_data_offset?$CFsizeof?$CIstruct@ (0000)
0028DFD0 0022:
	??_C@_0CC@GHCFEIDO@intensity?$DM?$DNPIXEL32_COMPONENT_MAS@ (0000)
0028DFF4 0031:
	??_C@_0DB@GLODBMEM@?$CD?$CD?$CD?5ERROR?5unsupported?5framebuffe@ (0000)
0030CEF4 0004:
	_last_decal_index_queried_by_lruv_cache (0000)
0045E8E8 0002:
	_local_layer (0000)
0045E8EC 0004:
	_rasterizer_decal_cached_bitmap_group_index (0000)
0045E8F0 0002:
	_rasterizer_decal_cached_bitmap_index (0000)
0045E8F4 0002:
	_local_framebuffer_blend_function (0000)
0045E8F8 0004:
	_local_d3d_vertex_buffer (0000)
0045E8FC 0004:
	_local_vertex_cache (0000)
0045E900 0001:
	_locked_decal_reported (0000)
0045E901 0001:
	_permanent_decal_reported (0000)
0045E902 0001:
	_local_filthy_decal_fog_hack_enabled (0000)
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "advanced_biped_decals.h" /* port: port/linux/game/advanced_biped_decals.c */
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_console_vars.h"
#include "render/render.h" /* port: per-view diagnostic limit */
/* The XDK's stock D3DINLINE (static __forceinline) definitions supply both the
 * inline expansions used below and the out-of-line wrapper bodies January
 * retains in this object. Do not redefine D3DINLINE, take a wrapper's address
 * or hand-write a wrapper body: any of those changes the emitted ABI. */
#include <xtl.h>
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "saved games/game_state.h"

/* ---------- constants */

enum
{
	NUMBER_OF_DECAL_LAYERS = 5
};

enum
{
	_decal_layer_primary = 0,
	_decal_layer_secondary,
	_decal_layer_light,
	_decal_layer_alpha_tested,
	_decal_layer_water
};

enum
{
	_decal_locked_bit,
	_decal_permanent_bit
};

enum
{
	_shader_framebuffer_blend_function_alpha_blend = 0,
	_shader_framebuffer_blend_function_multiply,
	_shader_framebuffer_blend_function_double_multiply,
	_shader_framebuffer_blend_function_add,
	_shader_framebuffer_blend_function_reverse_subtract,
	_shader_framebuffer_blend_function_min,
	_shader_framebuffer_blend_function_max,
	_shader_framebuffer_blend_function_alpha_multiply_add,
	NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS
};

enum
{
	_rasterizer_drawing_mode_normal = 0
};

enum
{
	_rasterizer_statistics_mode_geometry = 2
};

enum
{
	PIXEL32_COMPONENT_MASK = 0xff
};

enum
{
	RASTERIZER_STENCIL_MODE_REJECT = 2,
	RASTERIZER_STENCIL_MODE_WRITE_ALPHA_TESTED_DECAL = 4
};

enum
{
	MAXIMUM_DECALS_PER_MAP = 2048,
	DECAL_VERTEX_CACHE_PAGE_SIZE_BITS = 6,
	DECAL_VERTEX_CACHE_PAGE_COUNT = 2560,
	DECAL_VERTEX_CACHE_SIZE = DECAL_VERTEX_CACHE_PAGE_COUNT << DECAL_VERTEX_CACHE_PAGE_SIZE_BITS
};

/* ---------- macros */

#define DECAL_GET(index) ((struct decal_datum *)datum_get(global_decal_data, (index)))

/* ---------- structures */

struct decal_vertex
{
	real_point3d position;
	unsigned long texcoord;
};

struct decal_datum
{
	short identifier;
	unsigned short flags;
	short cluster_index;
	short layer;
	real_point3d position;
	long creation_time;
	byte sequence_index;
	byte unused_was_frames_remaining;
	byte sprite_index;
	byte bitmap_index;
	real lifetime;
	real decay_time;
	pixel32 color;
	byte intensity;
	byte unused;
	short quad_count;
	long definition_index;
	long previous_decal_index;
	long next_decal_index;
};

typedef char verify_decal_datum_size[
	sizeof(struct decal_datum) == 0x38 ? 1 : -1];

/* Only the fields the rasterizer touches are recovered; the complete decal
   tag definition is not yet authenticated. */
struct decal_shader_definition
{
	byte reserved0000[4];
	short framebuffer_blend_function;
	byte reserved0006[0x16];
	struct tag_reference map;
};

struct decal_definition
{
	byte reserved0000[0xbc];
	struct decal_shader_definition shader;
};

typedef char verify_decal_definition_framebuffer_blend_function_offset[
	offsetof(
		struct decal_definition,
		shader.framebuffer_blend_function) == 0xc0 ? 1 : -1];
typedef char verify_decal_definition_map_index_offset[
	offsetof(
		struct decal_definition,
		shader.map.index) == 0xe4 ? 1 : -1];

/* ---------- prototypes */

static void rasterizer_decal_vertices_purge_proc(
	long decal_index);
static boolean rasterizer_decal_vertices_locked_proc(
	long decal_index);

/* ---------- globals */

extern struct data_array *global_decal_data;
extern D3DDevice *global_d3d_device;
static short local_layer = 0;
static long rasterizer_decal_cached_bitmap_group_index = 0;
static short rasterizer_decal_cached_bitmap_index = 0;
static short local_framebuffer_blend_function = 0;
static D3DVertexBuffer *local_d3d_vertex_buffer = NULL;
static struct lruv_cache *local_vertex_cache = NULL;
static boolean locked_decal_reported = FALSE;
static boolean permanent_decal_reported = FALSE;
static boolean local_filthy_decal_fog_hack_enabled = FALSE;
extern struct pixel_shader_definition pixel_shader;

static long last_decal_index_queried_by_lruv_cache = NONE;

/* port: the decals drawn one after another with the same blend function and
bitmap are one draw, a list of their quads with each decal's color in its
vertices, instead of a draw each. A long fight leaves hundreds of decals in
view, and a draw is a call into the browser on the web and work for the
driver everywhere; on the Xbox each was a few words of push buffer. The
vertices are the decal's own (position, then its texture coordinates as the
declaration's normalized shorts), given as immediate data. */
#define DECAL_BATCH_MAXIMUM_DECALS 256
static struct
{
	struct decal_vertex const *vertices;
	short vertex_count;
	byte color[4];
} decal_batch[DECAL_BATCH_MAXIMUM_DECALS];
static short decal_batch_count = 0;

static void rasterizer_decals_draw_batch(void);
/* port: an object decal has a node transform rather than world coordinates */
static void rasterizer_object_decal_draw(
	struct decal_vertex const *vertices, short count, byte const *color,
	real_matrix4x3 const *matrix);

/* port: the order the decals of a cluster are drawn in. Where it makes no
difference (a run of decals whose blend functions commute: they do not
write depth, and multiplying, adding, the least or the most of the
framebuffer and them comes to the same in any order, but for rounding in
the last bit), they go by their
blend function and bitmap, so that more of them share a batch
(decal_batch): a definition's decals pick among its bitmaps at random. */
static long decal_draw_order[MAXIMUM_DECALS_PER_MAP];
static unsigned long decal_draw_keys[MAXIMUM_DECALS_PER_MAP];
static long decal_sort_scratch[MAXIMUM_DECALS_PER_MAP];
static unsigned long decal_sort_scratch_keys[MAXIMUM_DECALS_PER_MAP];

static boolean rasterizer_decal_blend_function_commutes(
	short framebuffer_blend_function)
{
	return framebuffer_blend_function == _shader_framebuffer_blend_function_multiply ||
		framebuffer_blend_function == _shader_framebuffer_blend_function_add ||
		framebuffer_blend_function == _shader_framebuffer_blend_function_min ||
		framebuffer_blend_function == _shader_framebuffer_blend_function_max ||
		framebuffer_blend_function == _shader_framebuffer_blend_function_reverse_subtract;
}

/* sorts first to last (exclusive) of decal_draw_order by decal_draw_keys,
keeping the order of equal keys (a merge sort) */
static void rasterizer_decals_sort_run(
	long first,
	long last)
{
	long width, start;

	for (width = 1; width < last - first; width *= 2)
	{
		for (start = first; start < last; start += 2 * width)
		{
			long middle = MIN(start + width, last);
			long end = MIN(start + 2 * width, last);
			long left = start, right = middle, out = start;

			while (left < middle || right < end)
			{
				long from = right < end && (left >= middle || decal_draw_keys[right] < decal_draw_keys[left]) ?
					right++ : left++;

				decal_sort_scratch[out] = decal_draw_order[from];
				decal_sort_scratch_keys[out] = decal_draw_keys[from];
				out++;
			}
		}
		csmemcpy(&decal_draw_order[first], &decal_sort_scratch[first], (last - first) * sizeof(long));
		csmemcpy(&decal_draw_keys[first], &decal_sort_scratch_keys[first], (last - first) * sizeof(unsigned long));
	}

	return;
}

/* the cluster's decals of the layer in the order they are drawn, into
decal_draw_order; their count */
static long rasterizer_decals_draw_order(
	short cluster_index)
{
	long count = 0, first, decal_index;

	for (decal_index = decal_get_first_decal_index(cluster_index, local_layer);
		decal_index != NONE && count < MAXIMUM_DECALS_PER_MAP;
		decal_index = DECAL_GET(decal_index)->next_decal_index)
	{
		struct decal_datum *decal = DECAL_GET(decal_index);
		struct decal_definition *definition = decal_definition_get(decal->definition_index);
		short framebuffer_blend_function = definition->shader.framebuffer_blend_function;

		decal_draw_order[count] = decal_index;
		decal_draw_keys[count] = rasterizer_decal_blend_function_commutes(framebuffer_blend_function) &&
			local_layer != _decal_layer_alpha_tested ?
			((unsigned long)(framebuffer_blend_function & 0xF) << 28) |
				((unsigned long)(definition->shader.map.index & 0xFFFFF) << 8) |
				(decal->bitmap_index & 0xFF) :
			0xFFFFFFFF;
		count++;
	}
	for (first = 0; first < count; )
	{
		long last = first;

		while (last < count && decal_draw_keys[last] != 0xFFFFFFFF)
			last++;
		if (last - first > 1)
			rasterizer_decals_sort_run(first, last);
		first = last + 1;
	}

	return count;
}

/* ---------- public code */

void rasterizer_decal_vertices_end_update(
	void)
{
	return;
}

void *_rasterizer_decal_vertices_lock(
	long cache_index,
	long cache_size)
{
	byte *vertex_data = NULL;
	unsigned long vertex_data_offset;

	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		217,
		cache_index!=NONE);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		218,
		local_vertex_cache);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		219,
		global_d3d_device);
	vertex_data_offset = (unsigned long)lruv_block_get_address(
		local_vertex_cache,
		cache_index);
	rasterizer_globals.current_lock_operation = _rasterizer_lock_decal_vertices;
	IDirect3DVertexBuffer8_Lock(
		local_d3d_vertex_buffer,
		vertex_data_offset,
		cache_size,
		&vertex_data,
		D3DLOCK_READONLY);
	rasterizer_globals.current_lock_operation = _rasterizer_lock_none;

	return vertex_data;
}

void _rasterizer_decal_vertices_unlock(
	void)
{
	IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer);

	return;
}

void _rasterizer_decals_initialize_for_new_map(
	void)
{
	return;
}

void _rasterizer_decals_dispose_from_old_map(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		131,
		local_vertex_cache);
	decals_unlock(TRUE);
	lruv_flush(local_vertex_cache);

	return;
}

void rasterizer_decal_vertices_begin_update(
	void)
{
	lruv_idle(local_vertex_cache);

	return;
}

void _rasterizer_decals_update_function_pointers(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		116,
		local_vertex_cache);
	lruv_update_function_pointers(
		local_vertex_cache,
		rasterizer_decal_vertices_purge_proc,
		rasterizer_decal_vertices_locked_proc);

	return;
}

void _rasterizer_decals_initialize(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		89,
		global_d3d_device);
	local_d3d_vertex_buffer = match_malloc(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		91,
		sizeof(D3DVertexBuffer));
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		92,
		local_d3d_vertex_buffer);
	local_d3d_vertex_buffer->Common = 1;
	local_d3d_vertex_buffer->Data = (unsigned long)game_state_gpu_malloc(
		"decal vertices",
		NULL,
		DECAL_VERTEX_CACHE_SIZE);
	local_d3d_vertex_buffer->Lock = 0;
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		96,
		local_d3d_vertex_buffer->Data);
	IDirect3DVertexBuffer8_Register(
		local_d3d_vertex_buffer,
		NULL);
	local_vertex_cache = game_state_lruv_cache_new(
		"decal vertex cache",
		DECAL_VERTEX_CACHE_PAGE_COUNT,
		DECAL_VERTEX_CACHE_PAGE_SIZE_BITS,
		MAXIMUM_DECALS_PER_MAP,
		rasterizer_decal_vertices_purge_proc,
		rasterizer_decal_vertices_locked_proc);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		106,
		local_vertex_cache);

	return;
}

void _rasterizer_decals_dispose(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		0x99,
		local_vertex_cache);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		0x9A,
		local_d3d_vertex_buffer);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		0x9B,
		global_d3d_device);
	if (local_d3d_vertex_buffer)
	{
		IDirect3DVertexBuffer8_Release(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer = NULL;
	}
	lruv_delete(local_vertex_cache);

	return;
}

long _rasterizer_decal_vertices_new(
	long cache_size)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		204,
		cache_size>sizeof(struct decal_vertex));
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		205,
		cache_size%sizeof(struct decal_vertex)==0);

	return lruv_block_new(local_vertex_cache, cache_size);
}

void _rasterizer_decal_vertices_delete(
	long cache_index)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		0x106,
		cache_index!=NONE);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		0x107,
		local_vertex_cache);
	lruv_block_delete(local_vertex_cache, cache_index);

	return;
}

/* port: count occupied LRU pages, including page rounding, without touching the cache. */
void rasterizer_decal_cache_usage(long *bytes, long *capacity)
{
	struct data_iterator iterator;
	struct lruv_cache_block *block;

	*bytes = *capacity = 0;
	if (!local_vertex_cache || !local_vertex_cache->blocks || !local_vertex_cache->blocks->valid)
		return;
	*capacity = local_vertex_cache->page_count << local_vertex_cache->page_size_bits;
	data_iterator_new(&iterator, local_vertex_cache->blocks);
	while ((block = data_iterator_next(&iterator)) != NULL)
		*bytes += block->page_count << local_vertex_cache->page_size_bits;
}

void _rasterizer_decals_begin(
	short layer)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		283,
		global_d3d_device);

	{
		short decal_layer_profiles[NUMBER_OF_DECAL_LAYERS] =
		{
			_rasterizer_profile_environment_decals_primary,
			_rasterizer_profile_environment_decals_secondary,
			_rasterizer_profile_environment_decals_light,
			_rasterizer_profile_environment_decals_alpha_tested,
			_rasterizer_profile_environment_decals_water
		};

		if (layer >= 0 && layer < NUMBER_OF_DECAL_LAYERS)
			rasterizer_profile_begin(decal_layer_profiles[layer]);
	}

	local_layer = layer;
	if (rasterizer_debug_options.drawing_mode != _rasterizer_drawing_mode_normal)
		return;
	if (!rasterizer_debug_options.draw_environment_decals)
		return;

	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		307,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);
	local_framebuffer_blend_function = NONE;
	rasterizer_decal_cached_bitmap_index = NONE;
	rasterizer_decal_cached_bitmap_group_index = NONE;
	local_filthy_decal_fog_hack_enabled = FALSE;
	rasterizer_set_texture(0, 0, 1, NONE, 0);
	IDirect3DDevice8_SetTextureStageState(
		global_d3d_device,
		0,
		D3DTSS_ADDRESSU,
		D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetTextureStageState(
		global_d3d_device,
		0,
		D3DTSS_ADDRESSV,
		D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetTextureStageState(
		global_d3d_device,
		0,
		D3DTSS_MAGFILTER,
		D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(
		global_d3d_device,
		0,
		D3DTSS_MINFILTER,
		D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(
		global_d3d_device,
		0,
		D3DTSS_MIPFILTER,
		D3DTEXF_LINEAR);
	IDirect3DDevice8_SetRenderState(
		global_d3d_device,
		D3DRS_CULLMODE,
		D3DCULL_CCW);
	IDirect3DDevice8_SetRenderState(
		global_d3d_device,
		D3DRS_ALPHABLENDENABLE,
		TRUE);
	IDirect3DDevice8_SetRenderState(
		global_d3d_device,
		D3DRS_ZENABLE,
		TRUE);
	IDirect3DDevice8_SetRenderState(
		global_d3d_device,
		D3DRS_ZWRITEENABLE,
		FALSE);
	IDirect3DDevice8_SetRenderState(
		global_d3d_device,
		D3DRS_ZFUNC,
		D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(
		global_d3d_device,
		D3DRS_ZBIAS,
		rasterizer_debug_options.zbias);
	if (layer == _decal_layer_alpha_tested)
	{
		IDirect3DDevice8_SetRenderState(
			global_d3d_device,
			D3DRS_ALPHATESTENABLE,
			TRUE);
		IDirect3DDevice8_SetRenderState(
			global_d3d_device,
			D3DRS_ALPHAREF,
			0x7f);
		rasterizer_set_stencil_mode(RASTERIZER_STENCIL_MODE_WRITE_ALPHA_TESTED_DECAL);
	}
	else
	{
		if (rasterizer_debug_options.filthy_decal_fog_hack_enabled &&
			global_window_parameters.fog.atmospheric_maximum_density == 1.0f)
			local_filthy_decal_fog_hack_enabled = TRUE;
		if (local_filthy_decal_fog_hack_enabled)
		{
			IDirect3DDevice8_SetRenderState(
				global_d3d_device,
				D3DRS_ALPHATESTENABLE,
				TRUE);
			IDirect3DDevice8_SetRenderState(
				global_d3d_device,
				D3DRS_ALPHAREF,
				0);
		}
		else
		{
			IDirect3DDevice8_SetRenderState(
				global_d3d_device,
				D3DRS_ALPHATESTENABLE,
				FALSE);
		}
	}
	rasterizer_set_vertex_shader_permutation(1, 10, 0);
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.texture_modes = 1;
	pixel_shader.rgb_outputs[0] = 0xc00;
	pixel_shader.alpha_outputs[1] = 0xc00;
	pixel_shader.rgb_outputs[1] = 0xc00;
	if (local_filthy_decal_fog_hack_enabled)
	{
		pixel_shader.combiner_count = 3;
		pixel_shader.constant_0[0] = 0x1000000;
		pixel_shader.alpha_inputs[2] = 0x1c151115;
		pixel_shader.alpha_outputs[2] = 0xc00;
	}
	else
	{
		pixel_shader.combiner_count = 2;
	}
	pixel_shader.final_combiner_inputs_abcd = 0xc;
	pixel_shader.final_combiner_inputs_efg = 0x1c00;
	IDirect3DDevice8_SetStreamSource(
		global_d3d_device,
		0,
		local_d3d_vertex_buffer,
		sizeof(struct decal_vertex));

	return;
}

/* port: both the cache and render mesh path use the same decal shader and texture state. */
static void rasterizer_decal_set_shader(struct decal_shader_definition const *shader, short bitmap_index)
{
	short framebuffer_blend_function = shader->framebuffer_blend_function;

	if (local_framebuffer_blend_function != framebuffer_blend_function)
	{
		rasterizer_decals_draw_batch(); /* port: (decal_batch) */
		local_framebuffer_blend_function = framebuffer_blend_function;
		if (framebuffer_blend_function == _shader_framebuffer_blend_function_multiply ||
			framebuffer_blend_function == _shader_framebuffer_blend_function_double_multiply)
		{
			IDirect3DDevice8_SetRenderState(
				global_d3d_device,
				D3DRS_COLORWRITEENABLE,
				D3DCOLORWRITEENABLE_ALL);
		}
		else
		{
			IDirect3DDevice8_SetRenderState(
				global_d3d_device,
				D3DRS_COLORWRITEENABLE,
				D3DCOLORWRITEENABLE_RED|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_BLUE);
		}
		switch (local_framebuffer_blend_function)
		{
			case _shader_framebuffer_blend_function_add:
			case _shader_framebuffer_blend_function_reverse_subtract:
			case _shader_framebuffer_blend_function_max:
				pixel_shader.rgb_inputs[0] = 0x08040000;
				pixel_shader.rgb_inputs[1] = 0x340c0000;
				break;

			case _shader_framebuffer_blend_function_multiply:
			case _shader_framebuffer_blend_function_min:
				pixel_shader.rgb_inputs[0] = 0x28240820;
				pixel_shader.rgb_inputs[1] = 0x340c1420;
				pixel_shader.alpha_inputs[1] = 0x341c1420;
				break;

			case _shader_framebuffer_blend_function_double_multiply:
				pixel_shader.rgb_inputs[0] = 0xa8240820;
				pixel_shader.rgb_inputs[1] = 0x340c14a0;
				pixel_shader.alpha_inputs[1] = 0x341c14a0;
				break;

			case _shader_framebuffer_blend_function_alpha_blend:
				pixel_shader.rgb_inputs[0] = 0x08040000;
				pixel_shader.rgb_inputs[1] = 0x200c0000;
				pixel_shader.alpha_inputs[1] = 0x34180000;
				break;

			case _shader_framebuffer_blend_function_alpha_multiply_add:
				pixel_shader.rgb_inputs[0] = 0x08040000;
				pixel_shader.rgb_inputs[1] = 0x340c0000;
				pixel_shader.alpha_inputs[1] = 0x34180000;
				break;

			default:
				match_vassert(
					"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
					470,
					FALSE,
					"### ERROR unsupported framebuffer blend function");
				break;
		}
		rasterizer_set_framebuffer_blend_function(local_framebuffer_blend_function);
		rasterizer_set_pixel_shader(&pixel_shader);
		if (rasterizer_debug_options.statistics_mode == _rasterizer_statistics_mode_geometry)
			rasterizer_frame_statistics.decal_shader_change_count++;
	}

	if (rasterizer_decal_cached_bitmap_group_index != shader->map.index ||
		rasterizer_decal_cached_bitmap_index != bitmap_index)
	{
		rasterizer_decals_draw_batch(); /* port: (decal_batch) */
		rasterizer_decal_cached_bitmap_group_index = shader->map.index;
		rasterizer_decal_cached_bitmap_index = bitmap_index;
		rasterizer_set_texture(
			0,
			0,
			1,
			rasterizer_decal_cached_bitmap_group_index,
			rasterizer_decal_cached_bitmap_index);
		if (rasterizer_debug_options.statistics_mode == _rasterizer_statistics_mode_geometry)
			rasterizer_frame_statistics.decal_texture_change_count++;
	}

}

void _rasterizer_decals_draw(
	short cluster_index)
{
	long decal_index;
	long decal_count, decal_order_index; /* port: (rasterizer_decals_draw_order) */

	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		408,
		global_d3d_device);
	if (rasterizer_debug_options.drawing_mode != _rasterizer_drawing_mode_normal)
		return;
	if (!rasterizer_debug_options.draw_environment_decals)
		return;

	/* port: in the order rasterizer_decals_draw_order gives */
	decal_count = rasterizer_decals_draw_order(cluster_index);
	for (decal_order_index = 0; decal_order_index < decal_count; decal_order_index++)
	{
		struct decal_datum *decal = DECAL_GET(decal_index = decal_draw_order[decal_order_index]);
		struct decal_definition *definition = decal_definition_get(decal->definition_index);
		struct decal_shader_definition *shader = &definition->shader;
		unsigned long vertex_data_offset;
		pixel32 color;
		unsigned long intensity;
		real_matrix4x3 const *object_matrix;

		/* port: a disabled or lost attachment must not draw in node space */
		if (!decal_object_render_matrix(decal_index, &object_matrix))
			continue;

		rasterizer_decal_set_shader(shader, (char)decal->bitmap_index);

		vertex_data_offset = (unsigned long)lruv_block_get_address(local_vertex_cache, decal_index);
		color = decal->color;
		intensity = (decal->intensity * (color >> 24) + 127) >> 8;
		match_assert(
			"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
			510,
			intensity<=PIXEL32_COMPONENT_MASK);
		match_assert(
			"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
			511,
			vertex_data_offset%sizeof(struct decal_vertex)==0);
		/* port: batched (decal_batch), in place of
		SetVertexData4ub(9, color) and DrawPrimitive(D3DPT_QUADLIST) */
		{
			byte *vertex_data;

			IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, 0, 0, &vertex_data, D3DLOCK_READONLY);
			if (vertex_data)
			{
				if (decal_batch_count == DECAL_BATCH_MAXIMUM_DECALS)
					rasterizer_decals_draw_batch();
				/* port: flush before drawing a node-space decal, keeping blend order */
				if (object_matrix)
				{
					byte object_color[4];
					object_color[0] = (byte)(color >> 16);
					object_color[1] = (byte)(color >> 8);
					object_color[2] = (byte)color;
					object_color[3] = (byte)(PIXEL32_COMPONENT_MASK - intensity);
					rasterizer_decals_draw_batch();
					rasterizer_object_decal_draw(
						(struct decal_vertex const *)(vertex_data + vertex_data_offset),
						(short)(4 * decal->quad_count), object_color, object_matrix);
					decal_object_debug_drawn(decal_index); /* port: count first submission */
				}
				else
				{
					decal_batch[decal_batch_count].vertices = (struct decal_vertex const *)(vertex_data + vertex_data_offset);
					decal_batch[decal_batch_count].vertex_count = (short)(4 * decal->quad_count);
					decal_batch[decal_batch_count].color[0] = (byte)(color >> 16);
					decal_batch[decal_batch_count].color[1] = (byte)(color >> 8);
					decal_batch[decal_batch_count].color[2] = (byte)color;
					decal_batch[decal_batch_count].color[3] = (byte)(PIXEL32_COMPONENT_MASK - intensity);
					decal_batch_count++;
				}
			}
		}
		if (rasterizer_debug_options.statistics_mode == _rasterizer_statistics_mode_geometry)
		{
			rasterizer_frame_statistics.decal_draw_count++;
			rasterizer_frame_statistics.decal_triangle_count += 2*decal->quad_count;
			rasterizer_frame_statistics.decal_vertex_count += 4*decal->quad_count;
		}

	}
	/* port: (the batch goes on into the next cluster's decals:
	_rasterizer_decals_end draws it) */

	return;
}

/* port: Only reject a clipped decal when its entire mesh is outside one
   side of the rasterizer camera. A mark crossing the edge still draws. */
static boolean decal_outside_window(
	struct decal_vertex const *vertices,
	short count)
{
	struct render_frustum const *frustum = &global_window_parameters.frustum;
	short side;

	if (!frustum->projection_valid || global_window_parameters.camera.mirrored)
		return FALSE;
	for (side = 0; side < 4; ++side)
	{
		real_plane3d const *plane = &frustum->world_planes[side];
		short i;

		for (i = 0; i < count; ++i)
			if (!(plane3d_distance_to_point(plane, &vertices[i].position) > 0.01f))
				break;
		if (i == count)
			return TRUE;
	}
	return FALSE;
}

/* port: Register zero commits the position and its preceding attributes. */
static void rasterizer_decal_set_vertex(
	struct decal_vertex const *vertex,
	byte const *color)
{
	IDirect3DDevice8_SetVertexData4ub(global_d3d_device, 9, color[0], color[1], color[2], color[3]);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, 4,
		(real)(short)(vertex->texcoord & 0xFFFF) / 32767.0f, (real)(short)(vertex->texcoord >> 16) / 32767.0f);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0,
		vertex->position.x, vertex->position.y, vertex->position.z, 1.0f);
}

/* port: submit the cached collision geometry in the current node pose.
No render-model triangles are used, and the usual depth test remains on. */
static void rasterizer_object_decal_draw(
	struct decal_vertex const *vertices, short count, byte const *color,
	real_matrix4x3 const *matrix)
{
	short i;

	if (count <= 0)
		return;
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	for (i = 0; i < count; i++)
	{
		struct decal_vertex vertex = vertices[i];

		matrix4x3_transform_point(matrix, &vertices[i].position, &vertex.position);
		rasterizer_decal_set_vertex(&vertex, color);
	}
	IDirect3DDevice8_End(global_d3d_device);
}

/* port: the advanced pool supplies posed world-space triangles. They share
all stock depth, blending and texture state, but not the stock cache. */
/* port: diagnostics for the render-mesh path. The first mode
draws independently of the decal shader; the other modes isolate depth
and face culling. None changes the normal decal or model draw state. */
short debug_advanced_decals;
static long advanced_debug_scene = NONE;
static short advanced_debug_triangles;

static void rasterizer_draw_advanced_biped(struct advanced_biped_decal_style const *style, byte fade,
	struct advanced_biped_draw_vertex const *vertices, short count)
{
	struct decal_definition const *definition = decal_definition_get(style->definition_index);
	pixel32 color = style->color;
	unsigned long intensity = (fade * (color >> 24) + 127) >> 8;
	byte vertex_color[4];
	short i;

	if (!count || count % 3) return;
	if (debug_advanced_decals == 1)
	{
		/* Queue a limited number of solid triangles in the engine's debug
		geometry pass, with its own shader and depth test. */
		if (advanced_debug_scene != render.scene_index)
		{
			advanced_debug_scene = render.scene_index;
			advanced_debug_triangles = 0;
		}
		for (i = 0; i < count && advanced_debug_triangles < 96; i += 3)
		{
			rasterizer_debug_triangle(&vertices[i].position, &vertices[i + 1].position,
				&vertices[i + 2].position, global_real_argb_magenta);
			advanced_debug_triangles++;
		}
	}
	rasterizer_decal_set_shader(&definition->shader, style->bitmap_index);
	if (debug_advanced_decals == 2)
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_ALWAYS);
	else if (debug_advanced_decals == 3)
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	vertex_color[0] = (byte)(color >> 16);
	vertex_color[1] = (byte)(color >> 8);
	vertex_color[2] = (byte)color;
	vertex_color[3] = (byte)(PIXEL32_COMPONENT_MASK - intensity);
	/* Use the stock decal quad stream: the fourth vertex closes each triangle. */
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	for (i = 0; i < count; i++)
	{
		struct decal_vertex vertex;
		vertex.position = vertices[i].position;
		vertex.texcoord = vertices[i].texcoord;
		rasterizer_decal_set_vertex(&vertex, vertex_color);
		if (i % 3 == 2)
		{
			vertex.position = vertices[i - 2].position;
			vertex.texcoord = vertices[i - 2].texcoord;
			rasterizer_decal_set_vertex(&vertex, vertex_color);
		}
	}
	IDirect3DDevice8_End(global_d3d_device);
	if (debug_advanced_decals == 2)
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	else if (debug_advanced_decals == 3)
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
	if (rasterizer_debug_options.statistics_mode == _rasterizer_statistics_mode_geometry)
	{
		rasterizer_frame_statistics.decal_draw_count++;
		rasterizer_frame_statistics.decal_triangle_count += count / 3;
		rasterizer_frame_statistics.decal_vertex_count += count / 3 * 4;
	}
}

/* port: Reduce submissions of off-screen quads while preserving batch state. */
static void rasterizer_decals_draw_batch(
	void)
{
	struct decal_vertex const *last_skipped = NULL;
	byte const *last_color = NULL;
	short batch_index;

	if (!decal_batch_count)
		return;
	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_QUADLIST);
	for (batch_index = 0; batch_index < decal_batch_count; batch_index++)
	{
		struct decal_vertex const *vertices = decal_batch[batch_index].vertices;
		byte const *color = decal_batch[batch_index].color;
		short count = decal_batch[batch_index].vertex_count;
		short vertex_index;

		if (count <= 0)
			continue;
		if (decal_outside_window(vertices, count))
		{
			last_skipped = vertices + count - 1;
			last_color = color;
			continue;
		}
		last_skipped = NULL;
		for (vertex_index = 0; vertex_index < count; vertex_index++)
			rasterizer_decal_set_vertex(vertices + vertex_index, color);
	}
	IDirect3DDevice8_End(global_d3d_device);
	/* The next draw can inherit the last vertex's registers, even when
	   that vertex was clipped. Outside Begin/End this emits no vertex. */
	if (last_skipped)
		rasterizer_decal_set_vertex(last_skipped, last_color);
	decal_batch_count = 0;

	return;
}

void _rasterizer_decals_end(
	void)
{
	rasterizer_decals_draw_batch(); /* port: (decal_batch) */
	/* port: visit the mesh pool once per layer and view, independent of
	BSP cluster lists. The normally posed receiver must have written depth. */
	if (rasterizer_debug_options.drawing_mode == _rasterizer_drawing_mode_normal &&
		rasterizer_debug_options.draw_environment_decals)
		advanced_biped_draw(local_layer, rasterizer_debug_options.zoffset,
			&global_window_parameters.camera.position, rasterizer_draw_advanced_biped);
	if (local_layer == _decal_layer_alpha_tested)
		rasterizer_set_stencil_mode(RASTERIZER_STENCIL_MODE_REJECT);

	{
		short decal_layer_profiles[NUMBER_OF_DECAL_LAYERS] =
		{
			_rasterizer_profile_environment_decals_primary,
			_rasterizer_profile_environment_decals_secondary,
			_rasterizer_profile_environment_decals_light,
			_rasterizer_profile_environment_decals_alpha_tested,
			_rasterizer_profile_environment_decals_water
		};

		if (local_layer >= 0 && local_layer < NUMBER_OF_DECAL_LAYERS)
			rasterizer_profile_end(decal_layer_profiles[local_layer]);
	}

	return;
}

void _rasterizer_decals_flush(
	void)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		0x8E,
		local_vertex_cache);
	decals_unlock(FALSE);
	lruv_flush(local_vertex_cache);

	return;
}

/* ---------- private code */

static void rasterizer_decal_vertices_purge_proc(
	long decal_index)
{
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		29,
		lruv_has_locked_proc(local_vertex_cache));
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		30,
		decal_index);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		31,
		decal_index!=NONE);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		32,
		decal_index!=0);
	if (TEST_FLAG(DECAL_GET(decal_index)->flags, _decal_locked_bit) &&
		!locked_decal_reported)
	{
		error(
			2,
			"### ERROR decals: deleting locked decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!",
			decal_index,
			last_decal_index_queried_by_lruv_cache);
		locked_decal_reported = TRUE;
	}
	if (TEST_FLAG(DECAL_GET(decal_index)->flags, _decal_permanent_bit) &&
		!permanent_decal_reported)
	{
		error(
			2,
			"### ERROR decals: deleting permanent decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!",
			decal_index,
			last_decal_index_queried_by_lruv_cache);
		permanent_decal_reported = TRUE;
	}
	decal_delete(decal_index);

	return;
}

static boolean rasterizer_decal_vertices_locked_proc(
	long decal_index)
{
	struct decal_datum *decal;
	boolean locked;

	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		71,
		decal_index);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		72,
		decal_index!=NONE);
	match_assert(
		"c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c",
		73,
		decal_index!=0);
	decal = DECAL_GET(decal_index);
	locked = TEST_FLAG(decal->flags, _decal_locked_bit) ||
		TEST_FLAG(decal->flags, _decal_permanent_bit);
	last_decal_index_queried_by_lruv_cache = decal_index;

	return locked;
}
