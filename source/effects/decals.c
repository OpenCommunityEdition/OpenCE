/*
DECALS.C

symbols in this file:
00086FE0 0130:
	_decal_check (0000)
00087110 0080:
	_decal_set_first_decal_index (0000)
00087190 0180:
	_decal_sprite_get_bounds (0000)
00087310 00a0:
	_decals_initialize (0000)
000873B0 00b0:
	_decals_initialize_for_new_map (0000)
00087460 0070:
	_decals_dispose_from_old_map (0000)
000874D0 0010:
	_decals_dispose (0000)
000874E0 0170:
	_decals_unlock (0000)
00087650 0080:
	_decal_get_first_decal_index (0000)
000876D0 0010:
	_decal_new_from_media_collision (0000)
000876E0 01b0:
	_render_debug_decals (0000)
00087890 0050:
	_projection_from_vector3d (0000)
000878E0 0060:
	_projection_sign_from_vector3d (0000)
00087940 00e0:
	_project_point2d (0000)
00087A20 0050:
	_triple_product3d (0000)
00087A70 0090:
	_plane2d_from_points (0000)
00087B00 0040:
	_plane3d_from_point_and_normal (0000)
00087B40 0030:
	_plane3d_negate (0000)
00087B70 0030:
	_plane3d_distance_to_point (0000)
00087BA0 0110:
	_real_a_rgb_color_to_pixel32 (0000)
00087CB0 0070:
	_bsp3d_get_plane_from_designator (0000)
00087D20 0190:
	_decal_update (0000)
00087EB0 0070:
	_decal_reinsert (0000)
00087F20 02c0:
	_decal_insert (0000)
000881E0 01f0:
	_decals_reconnect_to_structure_bsp (0000)
000883D0 0220:
	_decals_disconnect_from_structure_bsp (0000)
000885F0 0050:
	_decals_update (0000)
00088640 0190:
	_decals_delete_permanent_from_cluster (0000)
000887D0 01a0:
	_decal_delete (0000)
00088970 02a0:
	_decal_projection_create (0000)
00088C10 06f0:
	_decal_clip_to_surface (0000)
00089300 1820:
	_decal_new_from_collision (0000)
0008AB20 01a0:
	_decal_new (0000)
00259930 0044:
	_decal_wrap_parameters (0000)
00259974 0024:
	??_C@_0CE@PKGKLMN@?$CBlayer_check?5?$HM?$HM?5layer?$DN?$DNdecal?9?$DOla@ (0000)
00259998 0024:
	??_C@_0CE@PMCDPOFC@cluster_index?$DN?$DNdecal?9?$DOcluster_in@ (0000)
002599BC 0020:
	??_C@_0CA@FFOMHEBD@c?3?2halo?2SOURCE?2effects?2decals?4c?$AA@ (0000)
002599DC 0029:
	??_C@_0CJ@BKINAOBK@layer?$DO?$DN0?5?$CG?$CG?5layer?$DMNUMBER_OF_DECA@ (0000)
00259A08 0041:
	??_C@_0EB@OBNKLKGI@cluster_index?$DO?$DN0?5?$CG?$CG?5cluster_inde@ (0000)
00259A4C 0007:
	??_C@_06FFNMNHIJ@extent?$AA@ (0000)
00259A54 000e:
	??_C@_0O@MAIKJNJC@sprite_bounds?$AA@ (0000)
00259A64 000b:
	??_C@_0L@KFJNHKLL@definition?$AA@ (0000)
00259A70 000e:
	??_C@_0O@EKGCOMJI@decal_globals?$AA@ (0000)
00259A80 000e:
	??_C@_0O@GFHIOAJM@decal?5globals?$AA@ (0000)
00259A90 0012:
	??_C@_0BC@DBAPGLGJ@global_decal_data?$AA@ (0000)
00259AA4 0007:
	??_C@_06FNIEFDBE@decals?$AA@ (0000)
00259AB0 0044:
	??_C@_0EE@OLGOOHOI@?$CD?$CD?$CD?5ERROR?5decals?3?5permanent?5coun@ (0000)
00259AF8 0041:
	??_C@_0EB@DFPFDBH@?$CD?$CD?$CD?5ERROR?5decals?3?5locked?5count?5i@ (0000)
00259B40 0046:
	??_C@_0EG@JHKMCNDN@?$CD?$CD?$CD?5ERROR?5decals?3?5duplicate?5surf@ (0000)
00259B88 0006:
	??_C@_05PEENBMOG@color?$AA@ (0000)
00259B90 001b:
	??_C@_0BL@NGHLOACP@alpha?$DO?$DN0?40f?5?$CG?$CG?5alpha?$DM?$DN1?40f?$AA@ (0000)
00259BAC 001d:
	??_C@_0BN@KCHNANLB@?4?4?2bitmaps?2bitmaps_inlines?4h?$AA@ (0000)
00259BCC 0013:
	??_C@_0BD@LPCEAGAP@f?$DO?$DN0?40f?5?$CG?$CG?5f?$DM?$DN1?40f?$AA@ (0000)
00259BE0 001e:
	??_C@_0BO@HLBLEDNJ@decal?9?$DOdefinition_index?$CB?$DNNONE?$AA@ (0000)
00259C00 0021:
	??_C@_0CB@PFKIGAKK@?$CD?$CD?$CD?5ERROR?5failed?5to?5insert?5decal@ (0000)
00259C24 0023:
	??_C@_0CD@DCCMGEFL@next?9?$DOcluster_index?$DN?$DNcluster_ind@ (0000)
00259C48 0049:
	??_C@_0EJ@NBFMBGG@?$CD?$CD?$CD?5ERROR?5decals?3?5failed?5to?5unlo@ (0000)
00259C94 0031:
	??_C@_0DB@JNHNEGFP@?$CD?$CD?$CD?5ERROR?5decals?3?5infinite?5loop?5@ (0000)
00259CC8 003b:
	??_C@_0DL@ENKJDMFL@decal_globals?9?$DOfirst_disconnecte@ (0000)
00259D04 0037:
	??_C@_0DH@MPACCKAA@decal?9?$DOlayer?$DO?$DN0?5?$CG?$CG?5decal?9?$DOlayer?$DM@ (0000)
00259D3C 001b:
	??_C@_0BL@ODAOPDKM@decal?9?$DOcluster_index?$DN?$DNNONE?$AA@ (0000)
00259D58 0024:
	??_C@_0CE@KECMKPKI@decal?9?$DOcluster_index?$DN?$DNcluster_in@ (0000)
00259D7C 0022:
	??_C@_0CC@MKGKINNH@decal_globals?9?$DOpermanent_count?$DO?$DN@ (0000)
00259DA0 002c:
	??_C@_0CM@MAEMJIML@?$CBTEST_FLAG?$CIdecal?9?$DOflags?0?5_decal_@ (0000)
00259DD0 004d:
	??_C@_0EN@LNGBHJKL@decal_get_first_decal_index?$CIdeca@ (0000)
00259E20 0042:
	??_C@_0EC@DGIGMKEO@?$CD?$CD?$CD?5ERROR?5decals?3?5deleting?5perma@ (0000)
00259E64 003f:
	??_C@_0DP@BICALKPG@?$CD?$CD?$CD?5ERROR?5decals?3?5deleting?5locke@ (0000)
00259EA4 0006:
	??_C@_05CFEEDGHM@decal?$AA@ (0000)
00259EAC 000b:
	??_C@_0L@PPHAJBEH@projection?$AA@ (0000)
00259EB8 0006:
	??_C@_05JFMNHLBI@basis?$AA@ (0000)
00259EC0 003f:
	??_C@_0DP@PCODPOLL@geometry?9?$DOdecal_surface_count?$DMMA@ (0000)
00259F00 006f:
	??_C@_0GP@JPNMMOPK@deviant_surface_count?5?$CG?$CG?5?$CKdevian@ (0000)
00259F70 0015:
	??_C@_0BF@NGACPBPD@deviant_surface_list?$AA@ (0000)
00259F88 007b:
	??_C@_0HL@CPOHEJM@surface_queue_write_index?5?$CG?$CG?5?$CKsu@ (0000)
0025A004 000e:
	??_C@_0O@MONIPKDM@surface_queue?$AA@ (0000)
0025A014 0009:
	??_C@_08GMGMDIBM@geometry?$AA@ (0000)
0025A020 0026:
	??_C@_0CG@IGINKMHI@type?$DO?$DN0?5?$CG?$CG?5type?$DMNUMBER_OF_DECAL_@ (0000)
0025A048 0046:
	??_C@_0EG@JHOMKFJL@?$CD?$CD?$CD?5WTF?5decals?3?5failed?5to?5alloca@ (0000)
0025A090 0041:
	??_C@_0EB@NPLPNMDO@?$CD?$CD?$CD?5WTF?5decals?3?5failed?5to?5insert@ (0000)
0025A0D4 0028:
	??_C@_0CI@FELCGKJB@?$CD?$CD?$CD?5WTF?5decals?3?5failed?5to?5lock?5v@ (0000)
0025A0FC 001d:
	??_C@_0BN@FJJJPKIB@quad_index?$DN?$DNdecal_quad_count?$AA@ (0000)
0025A11C 0038:
	??_C@_0DI@NKLICGOE@decal_surface_vertex_index?$CL1?$DMdec@ (0000)
0025A154 003c:
	??_C@_0DM@CJCALELL@decal_surface_vertex_count?$DO?$DNNUMB@ (0000)
0025A190 001f:
	??_C@_0BP@DMKBANMF@?$CIu?$CG0x8000?$CJ?$DN?$DN0?5?$CG?$CG?5?$CIv?$CG0x8000?$CJ?$DN?$DN0?$AA@ (0000)
0025A1B0 0004:
	__real@46fffe00 (0000)
0025A1B4 0004:
	__real@47000000 (0000)
0025A1B8 0061:
	??_C@_0GB@BFKPFOAD@decal_geometry?4decal_surface_ver@ (0000)
0025A220 0045:
	??_C@_0EF@GKPEALIB@?$CD?$CD?$CD?5ERROR?3?5decals?3?5failed?5to?5wra@ (0000)
0025A268 001c:
	??_C@_0BM@OHCKIEGH@closest_surface_index?$CB?$DNNONE?$AA@ (0000)
0025A284 003c:
	??_C@_0DM@IKBFNNO@deviant_surface_bunch_size?$DMMAXIM@ (0000)
0025A2C0 003c:
	??_C@_0DM@PHDNGGDN@surface_queue_write_index?$DM?$DNMAXIM@ (0000)
0025A2FC 003a:
	??_C@_0DK@BPOMGHAN@surface_queue_read_index?$DMMAXIMUM@ (0000)
0025A338 0059:
	??_C@_0FJ@FJNHAALP@?$CD?$CD?$CD?5DECALS?3?5Bernie?5doesn?8t?5under@ (0000)
0025A394 002b:
	??_C@_0CL@PJMHEHFM@?$CD?$CD?$CD?5ERROR?5unsupported?5projection@ (0000)
0025A3C0 0004:
	__real@b8d1b717 (0000)
0025A3C4 0011:
	??_C@_0BB@INIEPHFC@?$CBeditor_geometry?$AA@ (0000)
0025A3D8 000f:
	??_C@_0P@FPCAJBIO@decals_enabled?$AA@ (0000)
0025A3E8 0009:
	??_C@_08ICEJNDOI@velocity?$AA@ (0000)
0025A3F4 000a:
	??_C@_09BHPEDNK@collision?$AA@ (0000)
0025A400 0007:
	??_C@_06NHCMNMEH@origin?$AA@ (0000)
0025A408 001a:
	??_C@_0BK@DEMGPIOC@local_random_seed_address?$AA@ (0000)
002DD190 0001:
	_decals_enabled (0000)
00435D78 7804:
	_decal_geometry (0000)
*/

/* ---------- headers */

#include "effects/decals.h"
#include "advanced_decals.h" /* port: the independent render geometry pool */
#include "advanced_biped_decals.h"
#include "interface/ui_widget.h" /* port: commit decal mode when the menus close */
#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_bsp.h" /* port: collision_surface_edge_ring_continues */

#include "cseries/errors.h"
#include "game/game.h"
#include "math/geometry.h"
#include "memory/data.h"
#include "rasterizer/rasterizer.h"
#include "structures/structures.h"
#include "objects/objects.h"
#include "units/units.h" /* port: camouflage visibility of unit decals */
#include "scenario/scenario.h"
#include "physics/collisions.h"
#include "physics/collision_usage.h"
#include "physics/collision_model_definitions.h" /* port: object collision nodes */
#include "physics/collision_models.h" /* port: object collision instances */
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "effects/decal_definitions.h"
#include "rasterizer/rasterizer_console_vars.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved games/game_state.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

enum
{
	NUMBER_OF_DECAL_LAYERS = 5,
	MAXIMUM_DECALS_PER_MAP = 2048,
	MAXIMUM_DECAL_VERTICES = 1024,
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024
};

enum
{
	_decal_locked_bit,
	_decal_permanent_bit,
	_decal_object_bit /* port: the cache's vertices are in an object node's space */
};

enum
{
	_bitmap_group_type_sprites = 3
};

enum
{
	_collision_surface_two_sided_bit,
	_collision_surface_invisible_bit,
	_collision_surface_climbable_bit,
	_collision_surface_breakable_bit
};

/* ---------- macros */

#define DECAL_GET(index) ((struct decal_datum *)datum_get(global_decal_data, (index)))

/* ---------- structures */

struct decal_editor_geometry;

struct decal_shader_definition
{
	struct shader shader;
	word flags;
	short type;
	short framebuffer_blend_function;
	word pad02E;
	long unused030[5];
	struct tag_reference map;
	long unused054[5];
};

struct decal_definition
{
	word flags;                                 /* 0x000 */
	short type;                                 /* 0x002 */
	short layer;                                /* 0x004 */
	word pad006;
	struct tag_reference next_decal_in_chain;   /* 0x008 */
	real radius_lower_bound;                    /* 0x018 */
	real radius_upper_bound;                    /* 0x01C */
	long unused020[3];
	real intensity_lower_bound;                 /* 0x02C */
	real intensity_upper_bound;                 /* 0x030 */
	real_rgb_color color_lower_bound;           /* 0x034 */
	real_rgb_color color_upper_bound;           /* 0x040 */
	long unused04C[3];
	short animation_loop_frame_index;
	short animation_speed;
	long unused05C[7];
	real lifetime_lower_bound;                  /* 0x078 */
	real lifetime_upper_bound;                  /* 0x07C */
	real decay_time_lower_bound;                /* 0x080 */
	real decay_time_upper_bound;                /* 0x084 */
	long unused088[3];
	struct decal_shader_definition shader;      /* 0x094 */
	real runtime_maximum_sprite_extent;         /* 0x0FC */
	word runtime_incremental_counter;
	word pad102;
	long unused104[2];
};

typedef char decal_definition_size_check[
	sizeof(struct decal_definition) == 0x10C ? 1 : -1];

typedef char decal_definition_map_index_offset_check[
	offsetof(struct decal_definition, shader.map.index) == 0xE4 ? 1 : -1];

struct decal_vertex
{
	real_point3d position;
	real_point2d texcoord;
	boolean clipped;
	byte pad015[3];
};

struct decal_geometry
{
	struct decal_vertex decal_vertices[MAXIMUM_DECAL_VERTICES];
	short decal_vertex_count;
	short decal_surface_vertex_counts[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	short decal_surface_count;
	long decal_surface_indices[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
};

typedef char decal_geometry_size_check[
	sizeof(struct decal_geometry) == 0x7804 ? 1 : -1];

struct decal_projection
{
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_plane3d plane;
	short projection;
	boolean sign;
	byte pad057;
	real_point2d decal_points2d[4];
	real_vector2d texture_u_axis;
	real_vector2d texture_v_axis;
	real texture_scale;
};

typedef char decal_projection_size_check[
	sizeof(struct decal_projection) == 0x8C ? 1 : -1];

struct decal_render_vertex
{
	real_point3d position;
	short texcoord[2];
};

struct decal_quad
{
	struct decal_render_vertex vertices[4];
};

struct decal_wrap_parameters
{
	real minimum_wrap_angle;
	real minimum_skip_angle;
	real radius_exclusion_multiplier;
	boolean wrap;
	byte pad00D[3];
};

struct decal_datum
{
	short identifier;
	word flags;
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

typedef char decal_size_check[
	sizeof(struct decal_datum) == 0x38 ? 1 : -1];

/* port: keep the cache and saved datum layout unchanged. The full datum
indices distinguish an attachment from another decal or object in its slot. */
struct object_decal_attachment
{
	long decal_index;
	long object_index;
	long definition_index;
	short node_index;
	short bsp_index;
	short region_index;
	byte region_permutation;
	short object_type;
	boolean hidden_in_structure;
	boolean debug_draw_reported;
	real_point3d position;
	real_vector3d normal;
};

/* port: local-space impact retained for delayed effect events; no pointers
into the object pool, and no changes to the saved effect datum. */
struct object_decal_effect_impact
{
	long effect_index;
	struct object_decal_attachment attachment;
	struct collision_result collision;
};

struct decal_globals
{
	long first_decal_indices[NUMBER_OF_DECAL_LAYERS][MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long first_disconnected_decal_index;
	long locked_count;
	long permanent_count;
};

/* ---------- prototypes */

static void decal_check(
	long decal_index,
	boolean layer_check);
static void decal_update(
	long decal_index);
static void decal_set_first_decal_index(
	short cluster_index,
	short layer,
	long decal_index);
static void decal_reinsert(
	long decal_index,
	short cluster_index,
	short layer);
static void decal_sprite_get_bounds(
	struct decal_definition const *definition,
	short sequence_index,
	short sprite_index,
	real radius,
	real_rectangle2d *sprite_bounds,
	real_rectangle2d *extent);
/* These January-private callees belong to this translation unit. */
static void decal_projection_create(
	real_matrix4x3 const *basis,
	real_rectangle2d const *extent,
	struct decal_projection *projection);
static void decal_clip_to_surface(
	struct decal_geometry *geometry,
	struct decal_projection const *projection,
	struct collision_bsp *collision_bsp, /* port: either the structure or the hit node */
	boolean object_surface,
	real zoffset,
	long surface_index,
	boolean update_surface_queue,
	real radius,
	short type,
	long *surface_queue,
	short *surface_queue_write_index,
	long *deviant_surface_list,
	short *deviant_surface_count);
static long decal_insert(
	long cache_index,
	short cluster_index,
	short layer,
	long next_decal_index,
	boolean permanent);
/* port: whether a collision edge's vertices (from the map) are the bsp's */
static boolean decal_collision_edge_vertices_valid(
	struct collision_bsp const *collision_bsp,
	long edge_index);
/* port: object decal attachments and validation */
static boolean decal_object_surface_valid(struct collision_bsp const *bsp, long surface_index);
static struct collision_bsp *decal_object_bsp(
	struct object_decal_attachment const *attachment, real_matrix4x3 const **matrix);
static boolean decal_object_collision(
	struct collision_result const *collision, struct object_decal_attachment *attachment,
	struct collision_bsp **bsp, real_matrix4x3 const **matrix);
static boolean decal_object_find_cluster(real_point3d const *position, real_vector3d const *normal,
	struct location *location);
static boolean decal_object_update(long decal_index, struct decal_datum *decal);
static void decal_object_discard(long decal_index, struct decal_datum *decal);
static void decal_unlink(long decal_index, struct decal_datum *decal);

/* ---------- globals */

extern struct data_array *global_decal_data;

boolean decals_enabled= TRUE;
static real_point2d decal_points2d_temp[2][12];
static struct decal_globals *decal_globals;
static struct decal_geometry decal_geometry = {0};
/* port: the existing decal cache also owns the object decals' lifetime */
static struct object_decal_attachment object_decal_attachments[MAXIMUM_DECALS_PER_MAP];
static struct object_decal_effect_impact object_decal_effect_impacts[HALO_PORT_MAXIMUM_EFFECTS];
/* port: salted unit identifiers drawn into the depth buffer in this view.
Keep these out of the saved game and invalidate them at map transitions. */
static long unit_decal_depth_objects[HALO_PORT_MAXIMUM_OBJECTS_PER_MAP];
static long unit_decal_depth_scene_index = NONE;
static boolean decal_locked_count_reported = FALSE;
static boolean decal_insert_locked_count_reported = FALSE;
static boolean decals_unlock_locked_count_reported = FALSE;
static boolean decals_unlock_permanent_count_reported = FALSE;
static boolean decal_delete_locked_reported = FALSE;
static boolean decal_delete_permanent_reported = FALSE;
static boolean decal_collision_edge_vertices_reported = FALSE;

struct decal_wrap_parameters const decal_wrap_parameters[NUMBER_OF_DECAL_TYPES] =
{
	{ 40.0f, 110.0f, 1.5f, TRUE },
	{ 40.0f, 110.0f, 1.5f, TRUE },
	{ 40.0f, 110.0f, 1.5f, TRUE },
	{ 10.0f,  10.0f, 1.5f, FALSE }
};

/* SECONDS_PER_TICK: name from the 2003 PC demo PDB and the HCEX PDB (decals file static const float) */
static real const SECONDS_PER_TICK = 1.0f / TICKS_PER_SECOND;
boolean debug_decals;
boolean debug_decals_verbose; /* port: per-impact diagnostics */
static long advanced_decal_log_tick = NONE;
static unsigned long stock_decal_allocated, stock_decal_removed;
static unsigned long collision_decal_attempts, collision_decal_created, collision_decal_rejected, collision_decal_submitted, collision_decal_no_effect;

void decal_object_note_no_effect(void)
{
	collision_decal_no_effect++;
}

/* port: both extended modes trace object hits, using the committed mode. */
boolean decal_collision_projection_enabled(void)
{
	return advanced_decals_mode() != _decal_projection_classic;
}

/* port: Advanced never submits collision geometry or keeps its attachments. */
static boolean decal_collision_geometry_enabled(void)
{
	return advanced_decals_mode() == _decal_projection_basic;
}

/* port: attachments are not part of the saved game. The restored stock
cache may contain object decal slots, which must be revalidated before draw. */
void decals_forget_non_saved_attachments(void)
{
	advanced_decals_clear();
	advanced_biped_reset();
	advanced_decal_log_tick = NONE;
	stock_decal_allocated = stock_decal_removed = 0;
	collision_decal_attempts = collision_decal_created = collision_decal_rejected = collision_decal_submitted = collision_decal_no_effect = 0;
	csmemset(object_decal_attachments, 0, sizeof(object_decal_attachments));
	csmemset(object_decal_effect_impacts, 0, sizeof(object_decal_effect_impacts));
	unit_decal_depth_scene_index = NONE;
}


/* ---------- public code */

void decals_initialize(
	void)
{
	global_decal_data = game_state_data_new(
		"decals",
		MAXIMUM_DECALS_PER_MAP,
		sizeof(struct decal_datum));
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 593, global_decal_data);
	global_decal_data->identifier_zero_invalid = TRUE;

	decal_globals = game_state_malloc(
		"decal globals",
		NULL,
		sizeof(struct decal_globals));
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 596, decal_globals);

	rasterizer_decals_initialize();

	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;

	return;
}

void decals_initialize_for_new_map(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 610, global_decal_data);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 611, decal_globals);

	csmemset(
		decal_globals->first_decal_indices,
		NONE,
		sizeof(decal_globals->first_decal_indices));
	decal_globals->first_disconnected_decal_index = NONE;
	decal_globals->locked_count = 0;
	decal_globals->permanent_count = 0;

	decals_forget_non_saved_attachments(); /* port: a new map cannot own the previous map's decals */
	advanced_decals_begin_map(halo_decal_projection_mode());
	data_make_valid(global_decal_data);
	rasterizer_decals_initialize_for_new_map();

	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;

	return;
}

void decals_dispose_from_old_map(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 777, global_decal_data);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 778, decal_globals);
	rasterizer_decals_dispose_from_old_map();
	decals_forget_non_saved_attachments(); /* port: the cache was flushed */
	advanced_decals_end_map();
	data_make_invalid(global_decal_data);

	return;
}

void decals_dispose(
	void)
{
	advanced_decals_end_map(); /* port */
	advanced_biped_reset();
	global_decal_data = NULL;
	rasterizer_decals_dispose();

	return;
}

void decals_unlock(
	boolean permanent)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 801, global_decal_data);

	if (global_decal_data->valid)
	{
		struct data_iterator iterator;
		struct decal_datum *decal;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 808, decal_globals);

		data_iterator_new(&iterator, global_decal_data);
		while ((decal = data_iterator_next(&iterator)) != NULL)
		{
			if (TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				SET_FLAG(decal->flags, _decal_locked_bit, FALSE);
				decal_globals->locked_count -= 1;
			}

			if (permanent && TEST_FLAG(decal->flags, _decal_permanent_bit))
			{
				SET_FLAG(decal->flags, _decal_permanent_bit, FALSE);
				decal_globals->permanent_count -= 1;
			}
		}

		if (decal_globals->locked_count != 0)
		{
			if (!decals_unlock_locked_count_reported)
			{
				error(
					_error_silent,
					"### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!",
					decal_globals->locked_count);
				decals_unlock_locked_count_reported = TRUE;
			}
			decal_globals->locked_count = 0;
		}

		if (permanent && decal_globals->permanent_count != 0)
		{
			if (!decals_unlock_permanent_count_reported)
			{
				error(
					_error_silent,
					"### ERROR decals: permanent count is invalid (#%d) -- tell Bernie!!",
					decal_globals->permanent_count);
				decals_unlock_permanent_count_reported = TRUE;
			}
			decal_globals->permanent_count = 0;
		}
	}

	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;

	return;
}

long decal_get_first_decal_index(
	short cluster_index,
	short layer)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1006,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1007,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	return decal_globals->first_decal_indices[layer][cluster_index];
}

void decal_new_from_media_collision(
	long decal_definition_index,
	struct collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry)
{
	return;
}

void render_debug_decals(
	void)
{
	if (debug_decals_verbose)
	{
		short decal_surface_vertex_base = 0;
		short decal_surface_index;

		for (decal_surface_index = 0;
			decal_surface_index<decal_geometry.decal_surface_count;
			decal_surface_index++)
		{
			short decal_surface_vertex_count =
				decal_geometry.decal_surface_vertex_counts[decal_surface_index];
			struct decal_vertex *previous_decal_vertex =
				&decal_geometry.decal_vertices[
					decal_surface_vertex_base + decal_surface_vertex_count - 1];
			short decal_surface_vertex_index;

			for (decal_surface_vertex_index = 0;
				decal_surface_vertex_index<
					decal_geometry.decal_surface_vertex_counts[decal_surface_index];
				decal_surface_vertex_index++)
			{
				struct decal_vertex *decal_vertex =
					&decal_geometry.decal_vertices[
						decal_surface_vertex_base + decal_surface_vertex_index];

				render_debug_line(
					TRUE,
					&previous_decal_vertex->position,
					&decal_vertex->position,
					global_real_argb_yellow);
				render_debug_point(
					TRUE,
					&decal_vertex->position,
					0.0625f,
					decal_vertex->clipped
						? global_real_argb_red
						: global_real_argb_white);

				previous_decal_vertex = decal_vertex;
			}

			{
				short other_decal_surface_index;

				for (other_decal_surface_index = 0;
					other_decal_surface_index<decal_geometry.decal_surface_count;
					other_decal_surface_index++)
				{
					if (other_decal_surface_index!=decal_surface_index)
					{
						long other_surface_index =
							decal_geometry.decal_surface_indices[other_decal_surface_index];
						long surface_index =
							decal_geometry.decal_surface_indices[decal_surface_index];

						if (surface_index==other_surface_index)
						{
							error(
								_error_silent,
								"### ERROR decals: duplicate surface indices in queue -- tell Bernie!!");
						}
					}
				}
			}

			decal_surface_vertex_base += decal_surface_vertex_count;
		}

		{
			short rendered_cluster_index;

			for (rendered_cluster_index = 0;
				rendered_cluster_index<render.rendered_cluster_count;
				rendered_cluster_index++)
			{
				short cluster_index =
					rendered_cluster_get(rendered_cluster_index)->cluster_index;
				short layer;

				for (layer = 0; layer<NUMBER_OF_DECAL_LAYERS; layer++)
				{
					long decal_index = decal_get_first_decal_index(cluster_index, layer);

					while (decal_index!=NONE)
					{
						struct decal_datum *decal = DECAL_GET(decal_index);
						char string[64];

						sprintf(
							string,
							"%d",
							decal->quad_count * NUMBER_OF_VERTICES_PER_QUADRALATERAL);
						render_debug_string_at_point(
							FALSE,
							&decal->position,
							string,
							global_real_argb_red);

						decal_index = decal->next_decal_index;
					}
				}
			}
		}
	}

	return;
}

static void decal_sprite_get_bounds(
	struct decal_definition const *definition,
	short sequence_index,
	short sprite_index,
	real radius,
	real_rectangle2d *sprite_bounds,
	real_rectangle2d *extent)
{
	struct bitmap_group *bitmap_group_definition;
	struct bitmap_group_sequence *sequence;
	struct bitmap_group_sprite *sprite;
	struct bitmap_data *bitmap;
	real aspect_scale = 1.0f;
	real scale;
	real width_scale;
	real height_scale;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x107, definition);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x108, sprite_bounds);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x109, extent);

	bitmap_group_definition = bitmap_group_get(definition->shader.map.index);
	sequence = TAG_BLOCK_GET_ELEMENT(
		&bitmap_group_definition->sequences,
		sequence_index,
		struct bitmap_group_sequence);
	sprite = TAG_BLOCK_GET_ELEMENT(
		&sequence->sprites,
		sprite_index,
		struct bitmap_group_sprite);
	bitmap = TAG_BLOCK_GET_ELEMENT(
		&bitmap_group_definition->bitmaps,
		sprite->bitmap_index,
		struct bitmap_data);

	*sprite_bounds = sprite->bounds;

	if (TEST_FLAG(definition->flags,
		_decal_definition_preserve_aspect_bit))
	{
		aspect_scale = ((sprite->bounds.x1 - sprite->bounds.x0)
			/ (sprite->bounds.y1 - sprite->bounds.y0))
			* ((real)bitmap->height / (real)bitmap->width);
	}

	scale = radius / definition->runtime_maximum_sprite_extent;
	width_scale = (real)bitmap->width * scale;
	height_scale = (real)bitmap->height * scale * aspect_scale;

	extent->x0 = (0.0f - sprite->registration_point.x) * width_scale;
	extent->x1 = (sprite->bounds.x1 - sprite->registration_point.x
		- sprite->bounds.x0) * width_scale;
	extent->y0 = (0.0f - sprite->registration_point.y) * height_scale;
	extent->y1 = (sprite->bounds.y1 - sprite->registration_point.y
		- sprite->bounds.y0) * height_scale;

	return;
}

pixel32 real_a_rgb_color_to_pixel32(
	real alpha,
	real_rgb_color const *color)
{
	real scale = 255.0f;
	pixel32 result;

	match_assert(
		"..\\bitmaps\\bitmaps_inlines.h",
		243,
		alpha>=0.0f && alpha<=1.0f);
	match_vassert(
		"..\\bitmaps\\bitmaps_inlines.h",
		244,
		valid_real_rgb_color(color),
		csprintf(
			temporary,
			"%s: assert_valid_real_rgb_color(%f, %f, %f)",
			"color",
			color->red,
			color->green,
			color->blue));

	result = (pixel32)(
		((long)__builtin_rint((double)color->blue * scale) & 0xff) |
		(((long)__builtin_rint((double)color->green * scale) & 0xff) << 8) |
		(((long)__builtin_rint((double)color->red * scale) & 0xff) << 16) |
		((long)__builtin_rint((double)alpha * scale) << 24));

	return result;
}

void decals_update(
	void)
{
	int old_mode = advanced_decals_mode();

	/* port: menus stay open in multiplayer while the simulation advances. */
	advanced_decals_update_mode(halo_decal_projection_mode(), ui_widgets_active());
	if (old_mode != advanced_decals_mode())
	{
		advanced_biped_reset();
		csmemset(object_decal_effect_impacts, 0, sizeof(object_decal_effect_impacts));
		unit_decal_depth_scene_index = NONE;
		advanced_decal_log_tick = NONE;
	}
	if (advanced_decals_mode() == _decal_projection_advanced)
		advanced_biped_update();
	if (debug_decals && global_decal_data->valid &&
		(advanced_decal_log_tick == NONE || game_time_get() < advanced_decal_log_tick ||
		game_time_get() - advanced_decal_log_tick >= 5 * TICKS_PER_SECOND))
	{
		struct advanced_decal_statistics const *stats = advanced_decals_statistics();
		long bytes, capacity;

		advanced_decal_log_tick = game_time_get();
		rasterizer_decal_cache_usage(&bytes, &capacity);
		error(_error_silent, "decals: stock pool %d/%d, geometry pages %ld/%ld bytes, locked %ld, permanent %ld",
			global_decal_data->actual_count, MAXIMUM_DECALS_PER_MAP, bytes, capacity,
			decal_globals->locked_count, decal_globals->permanent_count);
		error(_error_silent, "decals: stock allocations %lu, removals %lu; collision projections %lu, created %lu, rejected %lu, first submissions %lu, missing effect %lu",
			stock_decal_allocated, stock_decal_removed, collision_decal_attempts, collision_decal_created,
			collision_decal_rejected, collision_decal_submitted, collision_decal_no_effect);
		if (advanced_decals_mode() == _decal_projection_advanced)
		{
			error(_error_silent, "advanced decals: pool %u/%u, bytes %u/%u, peaks %u/%u, created %lu, evicted %lu, rejected %lu, allocation failures %lu",
				stats->count, ADVANCED_DECAL_MAXIMUM_COUNT, stats->bytes, ADVANCED_DECAL_MAXIMUM_BYTES,
				stats->peak_count, stats->peak_bytes, stats->created, stats->evicted, stats->rejected, stats->allocation_failures);
			error(_error_silent, "advanced decals: projections %lu, unsupported mesh %lu, no hit %lu, too complex %lu, expired %lu, invalidated %lu, view submissions %lu, hidden views %lu",
				stats->projections, stats->no_mesh, stats->no_hit, stats->too_complex, stats->expired, stats->invalidated, stats->rendered, stats->hidden);
		}
	}
	else if (!debug_decals)
		advanced_decal_log_tick = NONE;
	if (global_decal_data->valid)
	{
		struct data_iterator iterator;

		data_iterator_new(&iterator, global_decal_data);

		while (data_iterator_next(&iterator))
		{
			struct decal_datum *decal = DECAL_GET(iterator.datum_index);

			/* port: discard incompatible collision attachments on the
			committed mode change, or when the object ceases to own them. */
			if (TEST_FLAG(decal->flags, _decal_object_bit) &&
				!decal_object_update(iterator.datum_index, decal))
			{
				decal_object_discard(iterator.datum_index, decal);
				continue;
			}
			decal_update(iterator.datum_index);
		}
	}

	return;
}

void decals_delete_permanent_from_cluster(
	short cluster_index)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 887,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 893, decal_globals);

		for (layer = 0; layer<NUMBER_OF_DECAL_LAYERS; layer++)
		{
			long decal_index;

			if (cluster_index==NONE)
			{
				decal_index = (layer==0)
					? decal_globals->first_disconnected_decal_index
					: NONE;
			}
			else
			{
				decal_index = decal_get_first_decal_index(cluster_index, layer);
			}

			while (decal_index!=NONE)
			{
				struct decal_datum *decal = DECAL_GET(decal_index);
				long next_decal_index = decal->next_decal_index;

				match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 920, decal->cluster_index==cluster_index);

				if (TEST_FLAG(decal->flags, _decal_permanent_bit))
				{
					SET_FLAG(decal->flags, _decal_permanent_bit, FALSE);
					decal_globals->permanent_count -= 1;

					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 927,
						!TEST_FLAG(decal->flags, _decal_locked_bit));

					rasterizer_decal_vertices_delete(decal_index);
				}

				decal_index = next_decal_index;
			}
		}

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 936, decal_globals->permanent_count>=0);
	}

	return;
}

void decal_delete(
	long decal_index)
{
	struct decal_datum *decal= DECAL_GET(decal_index);

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 947, decal);

	if (TEST_FLAG(decal->flags, _decal_locked_bit) && !decal_delete_locked_reported)
	{
		error(
			_error_silent,
			"### ERROR decals: deleting locked decal (#%d) -- tell Bernie!!",
			decal_index);
		decal_delete_locked_reported= TRUE;
	}

	if (TEST_FLAG(decal->flags, _decal_permanent_bit) && !decal_delete_permanent_reported)
	{
		error(
			_error_silent,
			"### ERROR decals: deleting permanent decal (#%d) -- tell Bernie!!",
			decal_index);
		decal_delete_permanent_reported= TRUE;
	}

	/* port: the cache purge also releases the attachment, if any */
	if (TEST_FLAG(decal->flags, _decal_object_bit))
	{
		csmemset(&object_decal_attachments[DATUM_INDEX_TO_ABSOLUTE_INDEX(decal_index)],
			0, sizeof(struct object_decal_attachment));
	}
	decal_unlink(decal_index, decal);

	datum_delete(global_decal_data, decal_index);
	stock_decal_removed++; /* port: includes expiry, purge and cache eviction */

	return;
}

/* port: unlinking without deleting the cache entry lets an object decal
follow its node into another cluster. The deletion path uses the same links. */
static void decal_unlink(long decal_index, struct decal_datum *decal)
{
	if (decal->next_decal_index!=NONE)
	{
		DECAL_GET(decal->next_decal_index)->previous_decal_index= decal->previous_decal_index;
	}

	if (decal->previous_decal_index!=NONE)
	{
		DECAL_GET(decal->previous_decal_index)->next_decal_index= decal->next_decal_index;
	}
	else if (decal->cluster_index==NONE)
	{
		match_assert(
			"c:\\halo\\SOURCE\\effects\\decals.c",
			987,
			decal_globals->first_disconnected_decal_index==decal_index);

		decal_globals->first_disconnected_decal_index= decal->next_decal_index;
	}
	else
	{
		match_assert(
			"c:\\halo\\SOURCE\\effects\\decals.c",
			992,
			decal_get_first_decal_index(decal->cluster_index, decal->layer)==decal_index);

		decal_set_first_decal_index(
			decal->cluster_index,
			decal->layer,
			decal->next_decal_index);
	}
}

static void decal_projection_create(
	real_matrix4x3 const *basis,
	real_rectangle2d const *extent,
	struct decal_projection *projection)
{
	real_point3d point;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x410, basis);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 0x411, projection);

	projection->basis = *basis;
	projection->extent = *extent;
	plane3d_from_point_and_normal(
		&projection->plane,
		&basis->position,
		&basis->up);
	projection->projection = projection_from_vector3d(&projection->plane.n);
	projection->sign = projection_sign_from_vector3d(
		&projection->plane.n,
		projection->projection);

	point.x = extent->x0 * basis->forward.i
		+ extent->y0 * basis->left.i
		+ basis->position.x;
	point.y = extent->y0 * basis->left.j
		+ extent->x0 * basis->forward.j
		+ basis->position.y;
	point.z = extent->y0 * basis->left.k
		+ extent->x0 * basis->forward.k
		+ basis->position.z;
	project_point3d(
		&point,
		projection->projection,
		projection->sign,
		&projection->decal_points2d[0]);

	point.x = extent->x1 * basis->forward.i
		+ extent->y0 * basis->left.i
		+ basis->position.x;
	point.y = extent->y0 * basis->left.j
		+ extent->x1 * basis->forward.j
		+ basis->position.y;
	point.z = extent->y0 * basis->left.k
		+ extent->x1 * basis->forward.k
		+ basis->position.z;
	project_point3d(
		&point,
		projection->projection,
		projection->sign,
		&projection->decal_points2d[1]);

	point.x = extent->x1 * basis->forward.i
		+ extent->y1 * basis->left.i
		+ basis->position.x;
	point.y = extent->y1 * basis->left.j
		+ extent->x1 * basis->forward.j
		+ basis->position.y;
	point.z = extent->x1 * basis->forward.k
		+ extent->y1 * basis->left.k
		+ basis->position.z;
	project_point3d(
		&point,
		projection->projection,
		projection->sign,
		&projection->decal_points2d[2]);

	point.x = extent->y1 * basis->left.i
		+ extent->x0 * basis->forward.i
		+ basis->position.x;
	point.y = extent->y1 * basis->left.j
		+ extent->x0 * basis->forward.j
		+ basis->position.y;
	point.z = extent->y1 * basis->left.k
		+ extent->x0 * basis->forward.k
		+ basis->position.z;
	project_point3d(
		&point,
		projection->projection,
		projection->sign,
		&projection->decal_points2d[3]);

	vector_from_points2d(
		&projection->decal_points2d[0],
		&projection->decal_points2d[1],
		&projection->texture_u_axis);
	vector_from_points2d(
		&projection->decal_points2d[0],
		&projection->decal_points2d[3],
		&projection->texture_v_axis);
	projection->texture_scale = 1.0f / cross_product2d(
		&projection->texture_u_axis,
		&projection->texture_v_axis);

	return;
}

static void decal_clip_to_surface(
	struct decal_geometry *geometry,
	struct decal_projection const *projection,
	struct collision_bsp *collision_bsp, /* port: either the structure or the hit node */
	boolean object_surface,
	real zoffset,
	long surface_index,
	boolean update_surface_queue,
	real radius,
	short type,
	long *surface_queue,
	short *surface_queue_write_index,
	long *deviant_surface_list,
	short *deviant_surface_count)
{
	match_assert(
		"c:\\halo\\SOURCE\\effects\\decals.c",
		1147,
		type>=0 && type<NUMBER_OF_DECAL_TYPES);

	/* port: and a surface that is the bsp's (a neighbor across an edge, a
	map's index) */
	if (surface_index!=NONE &&
		collision_bsp_valid_surface_index(collision_bsp, surface_index) &&
		(!object_surface || decal_object_surface_valid(collision_bsp, surface_index)))
	{
		short working_surface_queue_write_index;
		short working_deviant_surface_count;
		struct collision_surface *surface = TAG_BLOCK_GET_ELEMENT(
			&collision_bsp->surfaces,
			surface_index,
			struct collision_surface);
		real_plane3d surface_plane;
		real surface_angle;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1160, projection);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1161, geometry);

		if (update_surface_queue)
		{
			match_assert(
				"c:\\halo\\SOURCE\\effects\\decals.c",
				1165,
				surface_queue);
			match_assert(
				"c:\\halo\\SOURCE\\effects\\decals.c",
				1166,
				surface_queue_write_index &&
					*surface_queue_write_index>=0 &&
					*surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(
				"c:\\halo\\SOURCE\\effects\\decals.c",
				1167,
				deviant_surface_list);
			match_assert(
				"c:\\halo\\SOURCE\\effects\\decals.c",
				1168,
				deviant_surface_count &&
					*deviant_surface_count>=0 &&
					*deviant_surface_count<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			working_surface_queue_write_index = *surface_queue_write_index;
			working_deviant_surface_count = *deviant_surface_count;
		}

		bsp3d_get_plane_from_designator(
			&collision_bsp->bsp3d,
			surface->plane_designator,
			&surface_plane);
		surface_angle = angle_between_normals3d(
			&surface_plane.n,
			&projection->plane.n);

		if (!update_surface_queue ||
			surface_angle<=DEGREES_TO_RADIANS(
				decal_wrap_parameters[type].minimum_wrap_angle))
		{
			long edge_index = surface->first_edge_index;
			short edge_iteration = 0;
			real_point2d surface_point2d;
			real_point2d surface_point2d_previous;
			real_point2d const *input_points = projection->decal_points2d;
			short decal_point_count = 4;
			long clip_flags = 0;

			do
			{
				struct collision_edge *edge;
				boolean surface_on_right;
				struct collision_vertex *edge_start;
				real_plane2d surface_edge_plane;
				real_point2d *output_points = decal_points2d_temp[edge_iteration&1];

				/* port: a surface whose ring of edges ends early (as
				collision_surface_edge_ring_continues says, or at an edge
				whose vertices aren't the bsp's: a map's indices) gets no
				decal. Within MAXIMUM_EDGES_PER_COLLISION_SURFACE edges the
				decal's 4 points clip to no more than the 12 the temporary
				polygons hold */
				if (!collision_surface_edge_ring_continues(collision_bsp, edge_index, edge_iteration) ||
					!decal_collision_edge_vertices_valid(collision_bsp, edge_index))
				{
					decal_point_count = 0;
					break;
				}
				edge = TAG_BLOCK_GET_ELEMENT(
					&collision_bsp->edges,
					edge_index,
					struct collision_edge);
				surface_on_right = edge->surface_indices[1]==surface_index;
				edge_start = TAG_BLOCK_GET_ELEMENT(
					&collision_bsp->vertices,
					edge->vertex_indices[!surface_on_right],
					struct collision_vertex);

				if (edge_iteration==0)
				{
					struct collision_vertex *edge_end = TAG_BLOCK_GET_ELEMENT(
						&collision_bsp->vertices,
						edge->vertex_indices[surface_on_right],
						struct collision_vertex);

					project_point3d(
						&edge_end->point,
						projection->projection,
						projection->sign,
						&surface_point2d_previous);
				}

				project_point3d(
					&edge_start->point,
					projection->projection,
					projection->sign,
					&surface_point2d);

				if (plane2d_from_points(
					&surface_edge_plane,
					&surface_point2d,
					&surface_point2d_previous))
				{
					boolean clipped;

					decal_point_count = convex_polygon2d_clip_to_plane(
						decal_point_count,
						input_points,
						&surface_edge_plane,
						12,
						output_points,
						&clip_flags,
						&clipped,
						0.0f);

					if (update_surface_queue && clipped &&
						working_surface_queue_write_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
					{
						struct collision_vertex *edge_end = TAG_BLOCK_GET_ELEMENT(
							&collision_bsp->vertices,
							edge->vertex_indices[surface_on_right],
							struct collision_vertex);
						real_vector3d surface_edge_vector;

						vector_from_points3d(
							&edge_start->point,
							&edge_end->point,
							&surface_edge_vector);
						if (fast_vector_intersects_sphere(
							&edge_start->point,
							&surface_edge_vector,
							&projection->basis.position,
							radius * decal_wrap_parameters[type].radius_exclusion_multiplier))
						{
							long adjacent_surface_index =
								edge->surface_indices[!surface_on_right];
							short queue_index = 0;

							while (adjacent_surface_index!=NONE &&
								queue_index<working_surface_queue_write_index)
							{
								if (surface_queue[queue_index]==adjacent_surface_index)
									adjacent_surface_index = NONE;

								queue_index++;
							}

							if (adjacent_surface_index!=NONE)
							{
								surface_queue[working_surface_queue_write_index++] =
									adjacent_surface_index;
							}
						}
					}
				}
				else
				{
					decal_point_count = 0;
				}

				input_points = output_points;
				edge_index = edge->edge_indices[surface_on_right];
				edge_iteration++;
				surface_point2d_previous = surface_point2d;
			}
			while (edge_index!=surface->first_edge_index && decal_point_count>0);

			if (decal_point_count>=NUMBER_OF_VERTICES_PER_TRIANGLE &&
				decal_point_count<=MAXIMUM_DECAL_VERTICES-geometry->decal_vertex_count &&
				!(surface->flags & (FLAG(_collision_surface_two_sided_bit) |
					FLAG(_collision_surface_invisible_bit) |
					FLAG(_collision_surface_breakable_bit))))
			{
				short decal_point_index;

				match_assert(
					"c:\\halo\\SOURCE\\effects\\decals.c",
					1365,
					geometry->decal_surface_count<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
				geometry->decal_surface_indices[geometry->decal_surface_count] =
					surface_index;
				geometry->decal_surface_vertex_counts[geometry->decal_surface_count] =
					decal_point_count;
				geometry->decal_surface_count++;

				for (decal_point_index = 0;
					decal_point_index<decal_point_count;
					decal_point_index++)
				{
					real_vector2d vector;
					real texture_y;

					vector_from_points2d(
						&projection->decal_points2d[0],
						&input_points[decal_point_index],
						&vector);
					texture_y = -cross_product2d(
						&vector,
						&projection->texture_u_axis) * projection->texture_scale;
					geometry->decal_vertices[geometry->decal_vertex_count].texcoord.x =
						cross_product2d(
						&vector,
						&projection->texture_v_axis) * projection->texture_scale;
					geometry->decal_vertices[geometry->decal_vertex_count].texcoord.y =
						texture_y;
					geometry->decal_vertices[geometry->decal_vertex_count].clipped =
						TEST_FLAG(clip_flags, decal_point_index);

					project_point2d(
						&input_points[decal_point_index],
						&surface_plane,
						projection->projection,
						projection->sign,
						&geometry->decal_vertices[geometry->decal_vertex_count].position);

					if (!TEST_FLAG(clip_flags, decal_point_index))
					{
						point_from_line3d(
							&geometry->decal_vertices[geometry->decal_vertex_count].position,
							&surface_plane.n,
							zoffset,
							&geometry->decal_vertices[geometry->decal_vertex_count].position);
					}

					geometry->decal_vertex_count++;
				}
			}
		}
		else
		{
			long edge_index = surface->first_edge_index;
			short edge_count = 0;
			boolean ring_closed = TRUE;

			do
			{
				struct collision_edge *edge;
				boolean surface_on_right;
				struct collision_vertex *edge_start;

				/* port: (as above; and a surface whose ring ends early is
				no deviant surface to wrap around) */
				if (!collision_surface_edge_ring_continues(collision_bsp, edge_index, edge_count++) ||
					!decal_collision_edge_vertices_valid(collision_bsp, edge_index))
				{
					ring_closed = FALSE;
					break;
				}
				edge = TAG_BLOCK_GET_ELEMENT(
					&collision_bsp->edges,
					edge_index,
					struct collision_edge);
				surface_on_right = edge->surface_indices[1]==surface_index;
				edge_start = TAG_BLOCK_GET_ELEMENT(
					&collision_bsp->vertices,
					edge->vertex_indices[!surface_on_right],
					struct collision_vertex);

				if (working_surface_queue_write_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
				{
					struct collision_vertex *edge_end = TAG_BLOCK_GET_ELEMENT(
						&collision_bsp->vertices,
						edge->vertex_indices[surface_on_right],
						struct collision_vertex);
					real_vector3d surface_edge_vector;

					vector_from_points3d(
						&edge_start->point,
						&edge_end->point,
						&surface_edge_vector);
					if (fast_vector_intersects_sphere(
						&edge_start->point,
						&surface_edge_vector,
						&projection->basis.position,
						radius * decal_wrap_parameters[type].radius_exclusion_multiplier))
					{
						long adjacent_surface_index =
							edge->surface_indices[!surface_on_right];
						short queue_index = 0;

						while (adjacent_surface_index!=NONE &&
							queue_index<working_surface_queue_write_index)
						{
							if (surface_queue[queue_index]==adjacent_surface_index)
								adjacent_surface_index = NONE;

							queue_index++;
						}

						if (adjacent_surface_index!=NONE)
						{
							surface_queue[working_surface_queue_write_index++] =
								adjacent_surface_index;
						}
					}
				}

				edge_index = edge->edge_indices[surface_on_right];
			}
			while (edge_index!=surface->first_edge_index);

			if (ring_closed &&
				surface_angle<=DEGREES_TO_RADIANS(
					decal_wrap_parameters[type].minimum_skip_angle) &&
				working_deviant_surface_count<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
			{
				deviant_surface_list[working_deviant_surface_count++] = surface_index;
			}
		}

		if (update_surface_queue)
		{
			*surface_queue_write_index = working_surface_queue_write_index;
			*deviant_surface_count = working_deviant_surface_count;
		}
	}

	return;
}

void decals_disconnect_from_structure_bsp(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 713, global_decal_data);

	if (global_decal_data->valid)
	{
		short cluster_index;
		/* port: object-local attachments survive a structure switch. Only
		the cluster links below belong to the old BSP. */
		unit_decal_depth_scene_index = NONE;
		advanced_biped_invalidate_view();

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 719, decal_globals);

		for (cluster_index= 0; cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE; cluster_index++)
		{
			short layer;

			for (layer= 0; layer<NUMBER_OF_DECAL_LAYERS; layer++)
			{
				long first_decal_index= decal_get_first_decal_index(cluster_index, layer);
				long decal_index= first_decal_index;
				long iteration_count= 0;

				while (decal_index!=NONE)
				{
					struct decal_datum *decal= DECAL_GET(decal_index);
					long next_decal_index= decal->next_decal_index;

					if (iteration_count++>MAXIMUM_DECALS_PER_MAP)
					{
						error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
						break;
					}

					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 746, decal->cluster_index==cluster_index);

					decal->cluster_index= NONE;

					if (decal->next_decal_index==NONE)
					{
						decal->next_decal_index= decal_globals->first_disconnected_decal_index;

						if (decal_globals->first_disconnected_decal_index!=NONE)
						{
							DECAL_GET(decal_globals->first_disconnected_decal_index)->previous_decal_index= decal_index;
						}

						decal_globals->first_disconnected_decal_index= first_decal_index;

						decal_set_first_decal_index(cluster_index, layer, NONE);
					}

					decal_index= next_decal_index;
				}
			}
		}
	}

	return;
}

void decals_reconnect_to_structure_bsp(
	void)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 633, global_decal_data);

	if (global_decal_data->valid)
	{
		long decal_index;
		long iteration_count= 0;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 641, decal_globals);

		decal_index= decal_globals->first_disconnected_decal_index;

		while (decal_index!=NONE)
		{
			struct decal_datum *decal= DECAL_GET(decal_index);
			long next_decal_index= decal->next_decal_index;
			struct location location;

			if (iteration_count++>MAXIMUM_DECALS_PER_MAP)
			{
				error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
				break;
			}

			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 660, decal->cluster_index==NONE);
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 661,
				decal->layer>=0 && decal->layer<NUMBER_OF_DECAL_LAYERS);

			decal_check(decal_index, FALSE);

			/* port: let decals_update reattach object decals after the BSP
			and objects have finished reconnecting. Their old world positions
			are not valid cluster anchors. */
			if (TEST_FLAG(decal->flags, _decal_object_bit))
			{
				decal_index = next_decal_index;
				continue;
			}
			scenario_location_from_point(&location, &decal->position);

			if (location.cluster_index!=NONE)
			{
				if (decal->next_decal_index!=NONE)
				{
					DECAL_GET(decal->next_decal_index)->previous_decal_index= decal->previous_decal_index;
				}

				if (decal->previous_decal_index!=NONE)
				{
					DECAL_GET(decal->previous_decal_index)->next_decal_index= decal->next_decal_index;
				}
				else
				{
					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 682,
						decal_globals->first_disconnected_decal_index==decal_index);

					decal_globals->first_disconnected_decal_index= decal->next_decal_index;
				}

				decal_reinsert(decal_index, location.cluster_index, decal->layer);
			}

			decal_check(decal_index, FALSE);

			decal_index= next_decal_index;
		}
	}

	return;
}

void decal_new_from_collision(
	long decal_definition_index,
	struct collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry)
{
	struct collision_bsp *collision_bsp = global_collision_bsp_get();
	/* port: project in the hit node's coordinates, not the scenario BSP's */
	struct object_decal_attachment attachment;
	struct collision_result local_collision;
	real_vector3d local_velocity;
	real_matrix4x3 const *matrix = NULL;
	real_point3d world_position;
	real zoffset = rasterizer_debug_options.zoffset;
	boolean object_surface;
	boolean advanced_surface;
	short advanced_chain_count = 0;
	boolean reuse_previous_geometry = FALSE;
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_rectangle2d sprite_bounds;
	real radius;
	short sequence_index;
	short sprite_index;
	short bitmap_index;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2033, collision);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2034, velocity);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2035, decals_enabled);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2037, !editor_geometry);

	/* port: structure decals still use their unchanged world-space inputs */
	advanced_surface = !permanent && !editor_geometry && decal_definition_index != NONE &&
		advanced_biped_collision_receiver(collision) &&
		!TEST_FLAG(decal_definition_get(decal_definition_index)->flags, _decal_definition_water_effect_bit);
	if (advanced_surface)
	{
		if (!advanced_biped_prepare(collision, velocity, &local_collision)) return;
		collision = &local_collision;
	}
	object_surface = collision->type == _collision_result_object && !advanced_surface;
	world_position = collision->point;
	if (object_surface)
	{
		struct location location;
		struct collision_surface const *surface;

		collision_decal_attempts++;
		if (permanent || !decal_collision_geometry_enabled() ||
			!decal_object_collision(collision, &attachment, &collision_bsp, &matrix))
		{
			collision_decal_rejected++;
			if (debug_decals_verbose)
				error(_error_silent, "object decals: creation rejected object %ld surface %ld",
					collision->object_index, collision->surface_index);
			return;
		}

		if (!decal_object_find_cluster(&world_position, &collision->plane.n, &location))
		{
			collision_decal_rejected++;
			if (debug_decals_verbose)
				error(_error_silent, "object decals: hit has no render cluster");
			return;
		}

		local_collision = *collision;
		local_collision.location = location;
		matrix4x3_inverse_transform_point(matrix, &collision->point, &local_collision.point);
		matrix4x3_inverse_transform_vector(matrix, velocity, &local_velocity);
		attachment.position = local_collision.point;
		surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces,
			collision->surface_index, struct collision_surface);
		bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator,
			&local_collision.plane);
		attachment.normal = local_collision.plane.n;
		attachment.hidden_in_structure = FALSE;
		point_from_line3d(&local_collision.point, &local_collision.plane.n,
			-plane3d_distance_to_point(&local_collision.plane, &local_collision.point),
			&local_collision.point);
		radius_modifier = (radius_modifier == 0.0f ? 1.0f : radius_modifier) / matrix->scale;
		zoffset /= matrix->scale;
		collision = &local_collision;
		velocity = &local_velocity;
	}

	while (decal_definition_index!=NONE)
	{
		short surface_queue_read_index = 0;
		short deviant_surface_count = 0;
		struct decal_definition *definition = decal_definition_get(decal_definition_index);
		struct bitmap_group *bitmap_group = bitmap_group_get(definition->shader.map.index);

		/* port: only supported temporary, non-water layers enter the mesh pool.
		A corrupt tag chain must not loop forever or dereference an empty sprite. */
		if (advanced_surface && (++advanced_chain_count > 32 ||
			TEST_FLAG(definition->flags, _decal_definition_water_effect_bit) ||
			!VALID_INDEX(definition->layer, (NUMBER_OF_DECAL_LAYERS - 1)) || !bitmap_group || !bitmap_group->bitmaps.address ||
			bitmap_group->bitmaps.count <= 0 || (bitmap_group->type == _bitmap_group_type_sprites &&
			(bitmap_group->sequences.count <= 0 || !bitmap_group->sequences.address))))
			return;

		/* port: a type the wrap table has (the map's value). A bad one is
		made a scratch in the tag, so it is said once. */
		if (!VALID_INDEX(definition->type, NUMBER_OF_DECAL_TYPES))
		{
			error(
				_error_silent,
				"decal %s has type %d (made a scratch)",
				tag_get_name(decal_definition_index),
				definition->type);
			definition->type = _decal_type_scratch;
		}

		if (!reuse_previous_geometry)
		{
			real_vector3d axis_vector;
			real_vector3d tangent;
			real_vector3d bitangent;
			real cosine;
			real sine;

			if (TEST_FLAG(definition->flags, _decal_definition_no_random_rotation_bit) &&
				dot_product3d(&collision->plane.n, velocity) < -_real_epsilon)
			{
				cosine = -1.0f;
				sine = 0.0f;

				if (TEST_FLAG(definition->flags, _decal_definition_SAPIEN_ONLY_snap_to_axis_bit))
				{
					short projection = projection_from_vector3d(velocity);
					real sign = projection_sign_from_vector3d(velocity, projection)
						? 1.0f
						: -1.0f;

					switch (projection)
					{
					case _x:
						set_real_vector3d(&axis_vector, sign, 0.0f, 0.0f);
						break;
					case _y:
						set_real_vector3d(&axis_vector, 0.0f, sign, 0.0f);
						break;
					case _z:
						set_real_vector3d(&axis_vector, 0.0f, 0.0f, sign);
						break;
					default:
						match_vassert("c:\\halo\\SOURCE\\effects\\decals.c", 2120,
							FALSE, "### ERROR unsupported projection dimension");
						break;
					}

					if (dot_product3d(&collision->plane.n, velocity) > 0.0f)
					{
						add_vectors3d(&axis_vector, &collision->plane.n, &axis_vector);
					}
					else
					{
						subtract_vectors3d(&axis_vector, &collision->plane.n, &axis_vector);
					}

					normalize3d(&axis_vector);
					cross_product3d(&collision->plane.n, &axis_vector, &tangent);
					cross_product3d(&collision->plane.n, &tangent, &bitangent);

					if (magnitude_squared3d(&tangent) < _real_epsilon ||
						magnitude_squared3d(&bitangent) < _real_epsilon)
					{
						real reflection_scale = -dot_product3d(velocity, &collision->plane.n);

						axis_vector.i = reflection_scale * collision->plane.n.i + velocity->i;
						axis_vector.j = reflection_scale * collision->plane.n.j + velocity->j;
						axis_vector.k = reflection_scale * collision->plane.n.k + velocity->k;

						projection = projection_from_vector3d(&axis_vector);
						sign = projection_sign_from_vector3d(&axis_vector, projection)
							? 1.0f
							: -1.0f;

						switch (projection)
						{
						case _x:
							set_real_vector3d(&axis_vector, sign, 0.0f, 0.0f);
							break;
						case _y:
							set_real_vector3d(&axis_vector, 0.0f, sign, 0.0f);
							break;
						case _z:
							set_real_vector3d(&axis_vector, 0.0f, 0.0f, sign);
							break;
						default:
							match_vassert("c:\\halo\\SOURCE\\effects\\decals.c", 2152,
								FALSE, "### ERROR unsupported projection dimension");
							break;
						}

						if (dot_product3d(&axis_vector, &collision->plane.n) > 0.0f)
						{
							add_vectors3d(&axis_vector, &collision->plane.n, &axis_vector);
						}
						else
						{
							subtract_vectors3d(&axis_vector, &collision->plane.n, &axis_vector);
						}

						normalize3d(&axis_vector);
						cross_product3d(&collision->plane.n, &axis_vector, &tangent);
						cross_product3d(&collision->plane.n, &tangent, &bitangent);
					}
				}
				else
				{
					cross_product3d(&collision->plane.n, velocity, &tangent);
					cross_product3d(&collision->plane.n, &tangent, &bitangent);
				}
			}
			else
			{
				real angle = real_local_random_range(0.0f, 2.0f * _pi);

				cosine = (real)cos(angle);
				sine = (real)sin(angle);
				perpendicular3d(&collision->plane.n, &tangent);
				cross_product3d(&collision->plane.n, &tangent, &bitangent);
			}

			/* port: a perfectly head-on impact with fixed rotation can have
			no tangent. Do not send a zero-area object-surface projection to the clipper. */
			if ((object_surface || advanced_surface) && (magnitude_squared3d(&tangent) < _real_epsilon ||
				magnitude_squared3d(&bitangent) < _real_epsilon))
			{
				perpendicular3d(&collision->plane.n, &tangent);
				cross_product3d(&collision->plane.n, &tangent, &bitangent);
			}
			normalize3d(&tangent);
			normalize3d(&bitangent);

			basis.forward.i = cosine * bitangent.i - tangent.i * sine;
			basis.forward.j = cosine * bitangent.j - tangent.j * sine;
			basis.forward.k = cosine * bitangent.k - tangent.k * sine;
			basis.left.i = tangent.i * cosine + bitangent.i * sine;
			basis.left.j = tangent.j * cosine + bitangent.j * sine;
			basis.left.k = tangent.k * cosine + bitangent.k * sine;
			basis.up = collision->plane.n;
			basis.position = collision->point;
			if (object_surface || advanced_surface) /* port: the projection basis is unscaled */
				basis.scale = 1.0f;

			if (forced_sequence_index==NONE)
			{
				sequence_index = local_random_range(0, (short)bitmap_group->sequences.count);

				if (sequence_index>=bitmap_group->sequences.count)
				{
					error(_error_silent,
						"### DECALS: Bernie doesn't understand how local_random_range() works, don't tell Jason!!");
					sequence_index = (short)(bitmap_group->sequences.count - 1);
				}
			}
			else
			{
				sequence_index = forced_sequence_index;
			}

			sprite_index = 0;

			if (radius_modifier==0.0f)
			{
				radius_modifier = 1.0f;
			}

			radius = real_local_random_range(
				definition->radius_lower_bound,
				definition->radius_upper_bound) * radius_modifier;
		}

		if (bitmap_group->type==_bitmap_group_type_sprites)
		{
			struct bitmap_group_sequence *sequence;
			struct bitmap_group_sprite *sprite;
			if (advanced_surface && (!VALID_INDEX(sequence_index, bitmap_group->sequences.count) ||
				!(definition->runtime_maximum_sprite_extent > 0.f))) return;
			sequence = TAG_BLOCK_GET_ELEMENT(
				&bitmap_group->sequences,
				sequence_index,
				struct bitmap_group_sequence);
			if (advanced_surface && (!sequence->sprites.address || !VALID_INDEX(sprite_index, sequence->sprites.count))) return;
			sprite = TAG_BLOCK_GET_ELEMENT(
				&sequence->sprites,
				sprite_index,
				struct bitmap_group_sprite);

			bitmap_index = sprite->bitmap_index;
			if (advanced_surface && !VALID_INDEX(bitmap_index, bitmap_group->bitmaps.count)) return;
			decal_sprite_get_bounds(
				definition,
				sequence_index,
				0,
				radius,
				&sprite_bounds,
				&extent);
		}
		else
		{
			real aspect = 1.0f;

			bitmap_index = 0;
			if (TEST_FLAG(definition->flags, _decal_definition_preserve_aspect_bit))
			{
				struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(
					&bitmap_group->bitmaps,
					0,
					struct bitmap_data);

				aspect = (real)bitmap->height / (real)bitmap->width;
			}

			extent.x0 = -radius;
			extent.x1 = radius;
			extent.y0 = -(aspect * radius);
			extent.y1 = aspect * radius;
			sprite_bounds.x0 = sprite_bounds.y0 = 0.0f;
			sprite_bounds.x1 = sprite_bounds.y1 = 1.0f;
		}

		if (!permanent)
		{
			if (!_texture_cache_bitmap_get_hardware_format(
				TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, struct bitmap_data),
				FALSE,
				TRUE))
			{
				if (object_surface) collision_decal_rejected++;
				if (object_surface && debug_decals_verbose)
					error(_error_silent, "object decals: bitmap not ready for %s", tag_get_name(decal_definition_index));
				return;
			}
		}

		/* port: retain the tag-selected projection and shade, but own it in the
		independent mesh pool, never the original vertex cache. */
		if (advanced_surface)
		{
			struct advanced_biped_decal_style style;
			real_rgb_color decal_color;
			real intensity, interpolation;

			style.definition_index = decal_definition_index;
			style.bitmap_index = bitmap_index;
			style.layer = definition->layer;
			style.creation_time = game_time_get();
			style.lifetime = real_local_random_range(definition->lifetime_lower_bound, definition->lifetime_upper_bound);
			style.decay_time = real_local_random_range(definition->decay_time_lower_bound, definition->decay_time_upper_bound);
			intensity = real_local_random_range(definition->intensity_lower_bound, definition->intensity_upper_bound);
			interpolation = real_local_random_range(0.f, 1.f);
			rgb_colors_interpolate(&decal_color,
				(definition->flags >> _decal_definition_color_interpolate_in_hsv_bit) & 3,
				&definition->color_lower_bound, &definition->color_upper_bound, interpolation);
			style.color = real_a_rgb_color_to_pixel32(intensity, &decal_color);
			if (!advanced_biped_store(&style, &basis, &extent, &sprite_bounds, radius))
			{
				if (debug_decals_verbose)
					error(_error_silent, "advanced decals: mesh projection rejected %s on object %ld", tag_get_name(decal_definition_index), collision->object_index);
				return;
			}
			if (debug_decals_verbose)
				error(_error_silent, "advanced decals: created %s on object %ld, layer %d, bitmap %d, radius %.4f, color %08lx, position %.3f %.3f %.3f",
					tag_get_name(decal_definition_index), collision->object_index, style.layer, style.bitmap_index,
					radius, (unsigned long)style.color, basis.position.x, basis.position.y, basis.position.z);
			reuse_previous_geometry = TEST_FLAG(definition->flags, _decal_definition_geometry_inherited_by_next_decal_in_chain_bit);
			decal_definition_index = definition->next_decal_in_chain.index;
			continue;
		}

		{
			struct decal_projection projection;
			long surface_queue[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			long deviant_surface_list[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			long deviant_surface_bunch[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
			struct decal_render_vertex render_vertices[MAXIMUM_DECAL_VERTICES];
			short surface_queue_write_index;
			real_rectangle3d normal_bounds;

			decal_projection_create(&basis, &extent, &projection);
			normal_bounds.x0 = basis.up.i;
			normal_bounds.x1 = basis.up.i;
			normal_bounds.y0 = basis.up.j;
			normal_bounds.y1 = basis.up.j;
			normal_bounds.z0 = basis.up.k;
			normal_bounds.z1 = basis.up.k;
			decal_geometry.decal_surface_count = 0;
			decal_geometry.decal_vertex_count = 0;
			surface_queue[0] = collision->surface_index;
			surface_queue_write_index = 1;

			while (surface_queue_read_index<surface_queue_write_index)
			{
				match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2353,
					surface_queue_read_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
				match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2354,
					surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

				decal_clip_to_surface(
					&decal_geometry,
					&projection,
					collision_bsp, object_surface, zoffset, /* port: the hit BSP */
					surface_queue[surface_queue_read_index++],
					TRUE,
					radius,
					definition->type,
					surface_queue,
					&surface_queue_write_index,
					deviant_surface_list,
					&deviant_surface_count);
			}

			if (decal_wrap_parameters[definition->type].wrap && deviant_surface_count>0)
			{
				short remaining_deviant_surface_count = deviant_surface_count;

				while (remaining_deviant_surface_count>0)
				{
					short deviant_surface_bunch_size = 0;
					short deviant_surface_index;

					for (deviant_surface_index = 0;
						!deviant_surface_bunch_size && deviant_surface_index<deviant_surface_count;
						deviant_surface_index++)
					{
						long deviant_surface = deviant_surface_list[deviant_surface_index];

						if (deviant_surface!=NONE)
						{
							struct collision_surface *surface = TAG_BLOCK_GET_ELEMENT(
								&collision_bsp->surfaces,
								deviant_surface,
								struct collision_surface);
							real_plane3d surface_plane1;
							short next_deviant_surface_index;

							bsp3d_get_plane_from_designator(
								&collision_bsp->bsp3d,
								surface->plane_designator,
								&surface_plane1);

							match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2399,
								deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
							deviant_surface_bunch[deviant_surface_bunch_size++] = deviant_surface;
							deviant_surface_list[deviant_surface_index] = NONE;

							for (next_deviant_surface_index = (short)(deviant_surface_index + 1);
								next_deviant_surface_index<deviant_surface_count;
								next_deviant_surface_index++)
							{
								long next_deviant_surface = deviant_surface_list[next_deviant_surface_index];

								if (next_deviant_surface!=NONE)
								{
									struct collision_surface *next_surface = TAG_BLOCK_GET_ELEMENT(
										&collision_bsp->surfaces,
										next_deviant_surface,
										struct collision_surface);
									real_plane3d surface_plane2;
									real angle;

									bsp3d_get_plane_from_designator(
										&collision_bsp->bsp3d,
										next_surface->plane_designator,
										&surface_plane2);

									angle = angle_between_normals3d(&surface_plane1.n, &surface_plane2.n);
									if (angle<=DEGREES_TO_RADIANS(decal_wrap_parameters[definition->type].minimum_wrap_angle))
									{
										match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2422,
											deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
										deviant_surface_bunch[deviant_surface_bunch_size++] = next_deviant_surface;
										deviant_surface_list[next_deviant_surface_index] = NONE;
									}
								}
							}

							{
								long closest_surface_index = NONE;
								real closest_minimum_distance;
								real closest_maximum_distance;
								real_plane3d closest_plane;
								real_point3d closest_vertex1;
								real_point3d closest_vertex2;
								short bunch_index;

								for (bunch_index = 0;
									bunch_index<deviant_surface_bunch_size;
									bunch_index++)
								{
									long bunch_surface_index = deviant_surface_bunch[bunch_index];
									struct collision_surface *bunch_surface = TAG_BLOCK_GET_ELEMENT(
										&collision_bsp->surfaces,
										bunch_surface_index,
										struct collision_surface);
									long edge_index = bunch_surface->first_edge_index;
									short edge_count = 0;

									do
									{
										struct collision_edge *edge;
										boolean surface_on_right;
										struct collision_vertex *edge_start;
										struct collision_vertex *edge_end;
										real minimum_distance;
										real maximum_distance;

										/* port: (as in decal_clip_to_surface: the deviant
										surfaces' rings all closed there) */
										if (!collision_surface_edge_ring_continues(collision_bsp, edge_index, edge_count++) ||
											!decal_collision_edge_vertices_valid(collision_bsp, edge_index))
										{
											break;
										}
										edge = TAG_BLOCK_GET_ELEMENT(
											&collision_bsp->edges,
											edge_index,
											struct collision_edge);
										surface_on_right = edge->surface_indices[1]==bunch_surface_index;
										edge_start = TAG_BLOCK_GET_ELEMENT(
											&collision_bsp->vertices,
											edge->vertex_indices[!surface_on_right],
											struct collision_vertex);
										edge_end = TAG_BLOCK_GET_ELEMENT(
											&collision_bsp->vertices,
											edge->vertex_indices[surface_on_right],
											struct collision_vertex);
										minimum_distance = (real)fabs(plane3d_distance_to_point(&projection.plane, &edge_start->point));
										maximum_distance = (real)fabs(plane3d_distance_to_point(&projection.plane, &edge_end->point));

										if (minimum_distance>maximum_distance)
										{
											real swap_distance = minimum_distance;

											minimum_distance = maximum_distance;
											maximum_distance = swap_distance;
										}

										if (closest_surface_index==NONE ||
											(minimum_distance<=closest_minimum_distance &&
											 maximum_distance<=closest_maximum_distance))
										{
											bsp3d_get_plane_from_designator(
												&collision_bsp->bsp3d,
												bunch_surface->plane_designator,
												&closest_plane);
											closest_minimum_distance = minimum_distance;
											closest_maximum_distance = maximum_distance;
											closest_vertex1 = edge_start->point;
											closest_vertex2 = edge_end->point;
											closest_surface_index = bunch_surface_index;
										}

										edge_index = edge->edge_indices[surface_on_right];
									}
									while (edge_index!=bunch_surface->first_edge_index);
								}

								match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2493,
									closest_surface_index!=NONE);

								{
									struct decal_projection wrapped_projection;
									real_vector3d edge_axis;

									vector_from_points3d(&closest_vertex1, &closest_vertex2, &edge_axis);

									if (normalize3d(&edge_axis) > 0.0f)
									{
										real sign = triple_product3d(
											&closest_plane.n,
											&projection.plane.n,
											&edge_axis) < 0.0f ? 1.0f : -1.0f;
										real angle;
										real_matrix4x3 wrap_rotation;
										real_matrix4x3 wrap_basis;

										angle = angle_between_normals3d(
											&closest_plane.n,
											&projection.plane.n) * sign;
										matrix4x3_rotation_from_axis_and_angle(
											&wrap_rotation,
											&edge_axis,
											(real)sin(angle),
											(real)cos(angle));

										wrap_basis.position.x = basis.position.x - closest_vertex1.x;
										wrap_basis.position.y = basis.position.y - closest_vertex1.y;
										wrap_basis.position.z = basis.position.z - closest_vertex1.z;
										matrix4x3_transform_point(&wrap_rotation, &wrap_basis.position, &wrap_basis.position);
										matrix4x3_transform_normal(&wrap_rotation, &basis.forward, &wrap_basis.forward);
										matrix4x3_transform_normal(&wrap_rotation, &basis.left, &wrap_basis.left);
										matrix4x3_transform_normal(&wrap_rotation, &basis.up, &wrap_basis.up);
										wrap_basis.scale = 1.0f;
										wrap_basis.position.x += closest_vertex1.x;
										wrap_basis.position.y += closest_vertex1.y;
										wrap_basis.position.z += closest_vertex1.z;

										decal_projection_create(&wrap_basis, &extent, &wrapped_projection);
										normal_bounds.x0 = MIN(wrap_basis.up.i, normal_bounds.x0);
										normal_bounds.x1 = MAX(wrap_basis.up.i, normal_bounds.x1);
										normal_bounds.y0 = MIN(wrap_basis.up.j, normal_bounds.y0);
										normal_bounds.y1 = MAX(wrap_basis.up.j, normal_bounds.y1);
										normal_bounds.z0 = MIN(wrap_basis.up.k, normal_bounds.z0);
										normal_bounds.z1 = MAX(wrap_basis.up.k, normal_bounds.z1);
									}
									else
									{
										error(_error_silent,
											"### ERROR: decals: failed to wrap decal around edge -- tell Bernie!!");
										wrapped_projection = projection;
									}

									for (bunch_index = 0;
										bunch_index<deviant_surface_bunch_size;
										bunch_index++)
									{
										decal_clip_to_surface(
											&decal_geometry,
											&wrapped_projection,
											collision_bsp, object_surface, zoffset, /* port: the hit BSP */
											deviant_surface_bunch[bunch_index],
											FALSE,
											radius,
											definition->type,
											NULL,
											NULL,
											NULL,
											NULL);
									}
								}
							}

							remaining_deviant_surface_count -= deviant_surface_bunch_size;
						}
					}
				}
			}

			if (decal_geometry.decal_surface_count<=0 || decal_geometry.decal_vertex_count<=0)
			{
				if (object_surface) collision_decal_rejected++;
				if (object_surface && debug_decals_verbose)
					error(_error_silent, "object decals: clipped away %s on surface %ld (radius %f)",
						tag_get_name(decal_definition_index), collision->surface_index, radius);
				return;
			}

			{
				real_vector3d offset = { 0.0f, 0.0f, 0.0f };
				short decal_quad_count = 0;
				short decal_surface_index;
				long cache_size;
				long cache_index;

				if (normal_bounds.x1 - normal_bounds.x0<=0.5f &&
					normal_bounds.y1 - normal_bounds.y0<=0.5f &&
					normal_bounds.z1 - normal_bounds.z0<=0.5f)
				{
					offset.i = normal_bounds.x0 + normal_bounds.x1;
					offset.j = normal_bounds.y0 + normal_bounds.y1;
					offset.k = normal_bounds.z0 + normal_bounds.z1;
					normalize3d(&offset);
					scale_vector3d(&offset, zoffset, &offset); /* port: node-space offset for object surfaces */
				}

				for (decal_surface_index = 0;
					decal_surface_index<decal_geometry.decal_surface_count;
					decal_surface_index++)
				{
					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2650,
						decal_geometry.decal_surface_vertex_counts[decal_surface_index]>=NUMBER_OF_VERTICES_PER_TRIANGLE);
					decal_quad_count += (short)((decal_geometry.decal_surface_vertex_counts[decal_surface_index] - 1) / 2);
				}

				cache_size = decal_quad_count * sizeof(struct decal_quad);
				cache_index = rasterizer_decal_vertices_new(cache_size);

				if (cache_index!=NONE)
				{
					long decal_index = decal_insert(
						cache_index,
						collision->location.cluster_index,
						definition->layer,
						NONE,
						permanent);

					if (decal_index!=NONE)
					{
						struct decal_datum *decal = DECAL_GET(decal_index);
						struct decal_quad *quads = rasterizer_decal_vertices_lock(
							(short)cache_index,
							cache_size);

						if (quads)
						{
							short decal_vertex_index;

							for (decal_vertex_index = 0;
								decal_vertex_index<decal_geometry.decal_vertex_count;
								decal_vertex_index++)
							{
								struct decal_vertex *decal_vertex =
									&decal_geometry.decal_vertices[decal_vertex_index];
								real_point2d texcoord;
								long u;
								long v;

								texcoord.x = PIN((sprite_bounds.x1 - sprite_bounds.x0) * decal_vertex->texcoord.x + sprite_bounds.x0, 0.0f, 1.0f);
								texcoord.y = PIN((sprite_bounds.y1 - sprite_bounds.y0) * decal_vertex->texcoord.y + sprite_bounds.y0, 0.0f, 1.0f);
								u = fast_ftol((real)floor(PIN(texcoord.x * 32768.0f, 0.0f, 32767.0f) + 0.5f));
								v = fast_ftol((real)floor(PIN(texcoord.y * 32768.0f, 0.0f, 32767.0f) + 0.5f));

								match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2696,
									(u&0x8000)==0 && (v&0x8000)==0);

								render_vertices[decal_vertex_index].texcoord[0] = (short)u;
								render_vertices[decal_vertex_index].texcoord[1] = (short)v;
								render_vertices[decal_vertex_index].position.x = offset.i + decal_vertex->position.x;
								render_vertices[decal_vertex_index].position.y = offset.j + decal_vertex->position.y;
								render_vertices[decal_vertex_index].position.z = offset.k + decal_vertex->position.z;
							}

							decal->position = world_position; /* port: the cluster uses world space */
							/* port: cached object vertices stay in node space, including their bias */
							if (object_surface)
							{
								attachment.decal_index = decal_index;
								attachment.debug_draw_reported = FALSE;
								collision_decal_created++;
								if (debug_decals_verbose)
									error(_error_silent, "object decals: created %s, object %ld surface %ld cluster %d quads %d",
										tag_get_name(decal_definition_index), attachment.object_index,
										collision->surface_index, collision->location.cluster_index, decal_quad_count);
								object_decal_attachments[DATUM_INDEX_TO_ABSOLUTE_INDEX(decal_index)] = attachment;
								SET_FLAG(decal->flags, _decal_object_bit, TRUE);
							}
							decal->creation_time = game_time_get();
							decal->sequence_index = (byte)sequence_index;
							decal->sprite_index = 0;
							decal->bitmap_index = (byte)bitmap_index;
							decal->lifetime = real_local_random_range(
								definition->lifetime_lower_bound,
								definition->lifetime_upper_bound);
							decal->decay_time = real_local_random_range(
								definition->decay_time_lower_bound,
								definition->decay_time_upper_bound);
							decal->definition_index = decal_definition_index;
							decal->quad_count = decal_quad_count;

							{
								real intensity = real_local_random_range(
									definition->intensity_lower_bound,
									definition->intensity_upper_bound);
								real_rgb_color decal_color;
								real interpolation = real_local_random_range(0.0f, 1.0f);

								rgb_colors_interpolate(
									&decal_color,
									(definition->flags >> _decal_definition_color_interpolate_in_hsv_bit) & 3,
									&definition->color_lower_bound,
									&definition->color_upper_bound,
									interpolation);
								decal->color = real_a_rgb_color_to_pixel32(intensity, &decal_color);
								decal->intensity = 255;
							}

							{
								struct decal_quad *quad = quads;
								short quad_index = 0;
								short decal_surface_vertex_base = 0;

								for (decal_surface_index = 0;
									decal_surface_index<decal_geometry.decal_surface_count;
									decal_surface_index++)
								{
									short decal_surface_vertex_count =
										decal_geometry.decal_surface_vertex_counts[decal_surface_index];
									short decal_surface_vertex_index;

									match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2744,
										decal_surface_vertex_count>=NUMBER_OF_VERTICES_PER_TRIANGLE);

									for (decal_surface_vertex_index = 1;
										decal_surface_vertex_index + 1<decal_surface_vertex_count;
										decal_surface_vertex_index += 2)
									{
										match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2748,
											decal_surface_vertex_index+1<decal_surface_vertex_count);

										quad->vertices[0] = render_vertices[decal_surface_vertex_base];
										quad->vertices[1] = render_vertices[decal_surface_vertex_base + decal_surface_vertex_index];
										quad->vertices[2] = render_vertices[decal_surface_vertex_base + decal_surface_vertex_index + 1];
										quad->vertices[3] = render_vertices[(decal_surface_vertex_index + 2>=decal_surface_vertex_count)
											? decal_surface_vertex_base
											: decal_surface_vertex_base + decal_surface_vertex_index + 2];
										quad++;
										quad_index++;
									}

									decal_surface_vertex_base += decal_surface_vertex_count;
								}

								match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 2764,
									quad_index==decal_quad_count);
							}

							rasterizer_decal_vertices_unlock();
							reuse_previous_geometry = TEST_FLAG(
								definition->flags,
								_decal_definition_geometry_inherited_by_next_decal_in_chain_bit);
							decal_definition_index = definition->next_decal_in_chain.index;
						}
						else
						{
							rasterizer_decal_vertices_delete(cache_index);
							if (debug_decals_verbose)
							{
								error(_error_silent, "### WTF decals: failed to lock vertices");
							}
							return;
						}
					}
					else
					{
						rasterizer_decal_vertices_delete(cache_index);
						if (debug_decals_verbose)
						{
							error(_error_silent,
								"### WTF decals: failed to insert decal (locked=%d, permanent=%d)",
								decal_globals->locked_count,
								decal_globals->permanent_count);
						}
						return;
					}
				}
				else
				{
					if (debug_decals_verbose)
					{
						error(_error_silent,
							"### WTF decals: failed to allocate vertices (locked=%d, permanent=%d)",
							decal_globals->locked_count,
							decal_globals->permanent_count);
					}
					return;
				}
			}
		}
	}

	return;
}

/* port: only the console metal-impact test uses this direct entry. Keep
the confirmed collision, the normal eligibility checks and the authored
decal's properties; media and unsupported receivers are not substituted. */
void decal_debug_impact_from_collision(long decal_definition_index, struct collision_result const *collision,
	real_vector3d const *direction, real radius_modifier)
{
	struct decal_definition const *definition;
	if (!decals_enabled || debug_advanced_decals != _advanced_decal_debug_metal_impacts ||
		advanced_decals_mode() != _decal_projection_advanced || decal_definition_index == NONE ||
		(collision->type != _collision_result_structure && collision->type != _collision_result_object)) return;
	definition = decal_definition_get(decal_definition_index);
	if (!definition || TEST_FLAG(definition->flags, _decal_definition_water_effect_bit)) return;
	if (collision->type == _collision_result_structure)
	{
		struct collision_bsp *bsp = global_collision_bsp_get();
		if (!bsp || !collision_bsp_valid_surface_index(bsp, collision->surface_index)) return;
	}
	else if (!advanced_biped_collision_receiver(collision))
		return;
	decal_new_from_collision(decal_definition_index, collision, direction, radius_modifier, FALSE, NONE, NULL);
}

/* port: impact effects can start exactly on (or just inside, after
transforming a marker) a collision plane. Start a little behind the
projection origin for object surfaces only; never move the stock BSP/media ray. */
static boolean decal_object_test_vector(
	real_point3d const *origin, real_vector3d const *velocity, struct collision_result *collision)
{
	real_point3d start;
	real_vector3d direction = *velocity;
	real_vector3d vector;
	struct object_decal_attachment attachment;
	struct collision_bsp *bsp;
	real_matrix4x3 const *matrix;

	if (!(normalize3d(&direction) > 0.0f))
		return FALSE;
	point_from_line3d(origin, &direction, -0.002f, &start);
	scale_vector3d(&direction, 0.002f, &vector);
	add_vectors3d(velocity, &vector, &vector);
	return collision_test_vector(
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit) |
		FLAG(_collision_test_objects_bit) | FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit) | FLAG(_collision_test_objects_controls_bit) |
		FLAG(_collision_test_objects_light_fixtures_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		(advanced_decals_mode() == _decal_projection_advanced ? FLAG(_collision_test_objects_bipeds_bit) : 0) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),
		&start, &vector, NONE, collision) &&
		(advanced_biped_collision_receiver(collision) || decal_object_collision(collision, &attachment, &bsp, &matrix));
}

void decal_new(
	long decal_definition_index,
	real_point3d const *origin,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry)
{
	if (decals_enabled)
	{
		unsigned long *local_random_seed_address= get_global_local_random_seed_address();
		unsigned long local_random_seed= 0;
		struct collision_result collision;

		if (permanent)
		{
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1533, local_random_seed_address);
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1534, origin);

			local_random_seed= *local_random_seed_address;
			*local_random_seed_address= ((unsigned long const *)origin)[2]
				^ ((unsigned long const *)origin)[1]
				^ ((unsigned long const *)origin)[0]
				^ 0xdeadc0de;
		}

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1550,
			global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
		global_current_collision_users[global_current_collision_user_depth++] =
			_collision_user_decals;

		/* port: only temporary non-water decals can choose object surfaces instead of structure */
		if (!permanent && !editor_geometry && decal_definition_index != NONE &&
			decal_collision_projection_enabled() &&
			!TEST_FLAG(decal_definition_get(decal_definition_index)->flags, _decal_definition_water_effect_bit) &&
			decal_object_test_vector(origin, velocity, &collision))
		{
			decal_new_from_collision(decal_definition_index, &collision, velocity,
				radius_modifier, permanent, forced_sequence_index, editor_geometry);
		}
		else if (collision_test_vector(
			FLAG(_collision_test_front_facing_surfaces_bit) |
				FLAG(_collision_test_structure_bit) |
				FLAG(_collision_test_media_bit) |
				FLAG(_collision_test_try_to_keep_location_valid_bit),
			origin,
			velocity,
			NONE,
			&collision))
		{
			if (collision.type==_collision_result_media)
			{
				decal_new_from_media_collision(decal_definition_index, &collision, velocity,
					radius_modifier, permanent, forced_sequence_index, editor_geometry);
			}
			else if (collision.type==_collision_result_structure)
			{
				struct decal_definition *definition= decal_definition_get(decal_definition_index);

				if (!TEST_FLAG(definition->flags, _decal_definition_water_effect_bit))
				{
					decal_new_from_collision(decal_definition_index, &collision, velocity,
						radius_modifier, permanent, forced_sequence_index, editor_geometry);
				}
			}
		}

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1586,
			global_current_collision_user_depth > 1);
		--global_current_collision_user_depth;

		if (permanent)
		{
			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 1590, local_random_seed_address);

			*local_random_seed_address= local_random_seed;
		}
	}

	return;
}

/* ---------- private code */

static void decal_update(
	long decal_index)
{
	struct decal_datum *decal = DECAL_GET(decal_index);
	real elapsed = (game_time_get() - decal->creation_time) * SECONDS_PER_TICK;

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 307, decal->definition_index!=NONE);

	decal_definition_get(decal->definition_index);

	decal->intensity = 255;

	if (!TEST_FLAG(decal->flags, _decal_permanent_bit))
	{
		if (decal->lifetime == 0.0f || elapsed < decal->lifetime)
		{
			if (decal->lifetime > 0.0f && decal->decay_time > 0.0f)
			{
				real f = decal->lifetime - elapsed;

				if (f < decal->decay_time)
				{
					f /= decal->decay_time;

					match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 322, f>=0.0f && f<=1.0f);

					decal->intensity = (byte)fast_ftol(f * 255.0f);
				}
			}
		}
		else
		{
			if (TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				SET_FLAG(decal->flags, _decal_locked_bit, FALSE);

				if (--decal_globals->locked_count < 0 && !decal_locked_count_reported)
				{
					error(_error_silent,
						"### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!",
						decal_globals->locked_count);
					decal_locked_count_reported = TRUE;
				}
			}

			rasterizer_decal_vertices_delete(decal_index);
		}
	}

	return;
}
static void decal_check(
	long decal_index,
	boolean layer_check)
{
	struct decal_datum *decal = DECAL_GET(decal_index);

	if (decal->previous_decal_index!=NONE)
	{
		short cluster_index= DECAL_GET(decal->previous_decal_index)->cluster_index;
		short layer= DECAL_GET(decal->previous_decal_index)->layer;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 194, cluster_index==decal->cluster_index);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 195, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index!=NONE)
	{
		short cluster_index= DECAL_GET(decal->next_decal_index)->cluster_index;
		short layer= DECAL_GET(decal->next_decal_index)->layer;

		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 203, cluster_index==decal->cluster_index);
		match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 204, !layer_check || layer==decal->layer);
	}

	return;
}

static void decal_reinsert(
	long decal_index,
	short cluster_index,
	short layer)
{
	long first_decal_index= decal_get_first_decal_index(cluster_index, layer);
	struct decal_datum *decal = DECAL_GET(decal_index);

	decal->previous_decal_index= NONE;
	decal->next_decal_index= first_decal_index;
	decal->cluster_index= cluster_index;
	decal->layer= layer;

	if (first_decal_index!=NONE)
	{
		DECAL_GET(first_decal_index)->previous_decal_index= decal_index;
	}

	decal_set_first_decal_index(cluster_index, layer, decal_index);

	return;
}

static long decal_insert(
	long cache_index,
	short cluster_index,
	short layer,
	long next_decal_index,
	boolean permanent)
{
	struct data_iterator iterator;
	long decal_index = datum_new_at_index(global_decal_data, cache_index);

	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 479,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 480,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	if (decal_index != NONE)
	{
		struct decal_datum *new_decal = DECAL_GET(decal_index);

		stock_decal_allocated++; /* port */
		if (permanent)
		{
			new_decal->flags = FLAG(_decal_permanent_bit);
			decal_globals->permanent_count++;
		}
		else if (100 * seed_random(get_global_local_random_seed_address()) < 655350)
		{
			new_decal->flags = FLAG(_decal_locked_bit);
			decal_globals->locked_count++;

			if (decal_globals->locked_count > 512)
			{
				short restart_count = 0;

				data_iterator_new(&iterator, global_decal_data);
				while (decal_globals->locked_count > 256)
				{
					struct decal_datum *decal = data_iterator_next(&iterator);

					if (decal)
					{
						if (TEST_FLAG(decal->flags, _decal_locked_bit) &&
							(100 * seed_random(get_global_local_random_seed_address()) < 2686935 ||
							decal->cluster_index == NONE))
						{
							SET_FLAG(decal->flags, _decal_locked_bit, FALSE);
							decal_globals->locked_count--;
						}
					}
					else
					{
						data_iterator_new(&iterator, global_decal_data);
						if (++restart_count >= 100)
						{
							error(
								_error_silent,
								"### ERROR decals: failed to unlock decals during insert -- tell Bernie!!");
							return NONE;
						}
					}
				}

				if (decal_globals->locked_count < 0 && !decal_insert_locked_count_reported)
				{
					error(
						_error_silent,
						"### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!",
						decal_globals->locked_count);
					decal_insert_locked_count_reported = TRUE;
				}
			}
		}
		else
		{
			new_decal->flags = 0;
		}
		if (next_decal_index != NONE)
		{
			struct decal_datum *next = DECAL_GET(next_decal_index);

			match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 556,
				next->cluster_index==cluster_index);

			if (next->previous_decal_index != NONE)
			{
				DECAL_GET(next->previous_decal_index)->next_decal_index = decal_index;
			}
			else
			{
				decal_set_first_decal_index(cluster_index, layer, decal_index);
			}

			next->previous_decal_index = decal_index;
			new_decal->previous_decal_index = decal_index;
			new_decal->next_decal_index = next_decal_index;
			new_decal->cluster_index = cluster_index;
			new_decal->layer = layer;
		}
		else
		{
			decal_reinsert(decal_index, cluster_index, layer);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to insert decal");
	}

	return decal_index;
}

static void decal_set_first_decal_index(
	short cluster_index,
	short layer,
	long decal_index)
{
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 216,
		cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert("c:\\halo\\SOURCE\\effects\\decals.c", 217,
		layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	decal_globals->first_decal_indices[layer][cluster_index]= decal_index;

	return;
}

/* port: an edge (one of the bsp's) whose vertices are not both the bsp's
ends its surface's ring (reported once; the retail ones all are) */
static boolean decal_collision_edge_vertices_valid(
	struct collision_bsp const *collision_bsp,
	long edge_index)
{
	struct collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(
		&collision_bsp->edges,
		edge_index,
		struct collision_edge);

	if (VALID_INDEX(edge->vertex_indices[0], collision_bsp->vertices.count) &&
		VALID_INDEX(edge->vertex_indices[1], collision_bsp->vertices.count))
	{
		return TRUE;
	}

	if (!decal_collision_edge_vertices_reported)
	{
		error(_error_silent, "collision edge #%ld's vertices are not the bsp's", edge_index);
		decal_collision_edge_vertices_reported = TRUE;
	}

	return FALSE;
}

/* port: an object can only receive a decal on a closed, visible, solid
collision polygon, including its adjacent polygons during wrapping. */
static boolean decal_object_surface_valid(struct collision_bsp const *bsp, long surface_index)
{
	struct collision_surface const *surface;
	long plane_index;
	long edge_index, previous_vertex = NONE, first_vertex = NONE;
	short edge_count = 0;

	if (!collision_bsp_valid_surface_index(bsp, surface_index))
		return FALSE;
	surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, struct collision_surface);
	/* port: strip the orientation bit before VALID_INDEX, whose arguments
	are not parenthesized. Passing the bitwise expression rejected every plane. */
	plane_index = surface->plane_designator & LONG_MAX;
	if (!VALID_INDEX(plane_index, bsp->bsp3d.planes.count) ||
		(surface->flags & (FLAG(_collision_surface_two_sided_bit) |
			FLAG(_collision_surface_invisible_bit) | FLAG(_collision_surface_breakable_bit))))
		return FALSE;

	edge_index = surface->first_edge_index;
	do
	{
		struct collision_edge const *edge;
		boolean right;
		long start, end;

		if (!collision_surface_edge_ring_continues(bsp, edge_index, edge_count++) ||
			!decal_collision_edge_vertices_valid(bsp, edge_index))
			return FALSE;
		edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
		right = edge->surface_indices[1] == surface_index;
		if (edge->surface_indices[!right] == surface_index ||
			edge->surface_indices[right] != surface_index)
			return FALSE;
		start = edge->vertex_indices[right];
		end = edge->vertex_indices[!right];
		if (start == end || (previous_vertex != NONE && previous_vertex != start))
			return FALSE;
		if (first_vertex == NONE)
			first_vertex = start;
		previous_vertex = end;
		edge_index = edge->edge_indices[right];
	}
	while (edge_index != surface->first_edge_index);

	return edge_count >= 3 && previous_vertex == first_vertex;
}

/* port: resolve indices afresh, including the current region permutation.
A destroyed, replaced, hidden or re-permuted object cannot keep its marks. */
static struct collision_bsp *decal_object_bsp(
	struct object_decal_attachment const *attachment, real_matrix4x3 const **matrix)
{
	struct object_datum const *object = object_try_and_get_and_verify_type(
		attachment->object_index, DECAL_COLLISION_OBJECT_TYPE_MASK);
	struct collision_model_instance instance;
	struct collision_node const *node;
	short permutation;

	if (!object || object->definition_index != attachment->definition_index ||
		object->object.type != attachment->object_type ||
		TEST_FLAG(object->object.flags, _object_invisible_bit) ||
		TEST_FLAG(object->object.flags, _object_forge_phased_bit) ||
		TEST_FLAG(object->object.flags, _object_no_collisions_bit) ||
		!collision_model_instance_new(&instance, attachment->object_index) ||
		!instance.matrices || !VALID_INDEX(attachment->node_index, instance.node_count))
		return NULL;
	node = TAG_BLOCK_GET_ELEMENT(&instance.model->nodes, attachment->node_index, struct collision_node);
	if (!VALID_INDEX(node->region_index, MAXIMUM_REGIONS_PER_OBJECT) ||
		node->region_index != attachment->region_index || node->bsps.count <= 0)
		return NULL;
	permutation = instance.region_permutation_indices[node->region_index];
	/* port: the raw region selection must still match even if both choices
	clamp to the same collision BSP (e.g. a destroyed render permutation). */
	if (permutation != attachment->region_permutation)
		return NULL;
	/* (the same permutation clamp as collision_model_test_vector) */
	permutation = (short)PIN(permutation, 0, node->bsps.count - 1);
	if (permutation != attachment->bsp_index)
		return NULL;

	*matrix = &instance.matrices[attachment->node_index];
	if (!((*matrix)->scale > _real_epsilon && (*matrix)->scale < REAL_MAX))
		return NULL;
	return TAG_BLOCK_GET_ELEMENT(&node->bsps, permutation, struct collision_bsp);
}

/* port: a hit on a render-only mesh or other object type has no attachment */
static boolean decal_object_collision(
	struct collision_result const *collision, struct object_decal_attachment *attachment,
	struct collision_bsp **bsp, real_matrix4x3 const **matrix)
{
	struct object_datum const *object;

	if (!decal_collision_geometry_enabled() || collision->type != _collision_result_object)
		return FALSE;
	object = object_try_and_get_and_verify_type(collision->object_index, DECAL_COLLISION_OBJECT_TYPE_MASK);
	if (!object || !VALID_INDEX(collision->region_index, MAXIMUM_REGIONS_PER_OBJECT))
		return FALSE;

	attachment->object_index = collision->object_index;
	attachment->definition_index = object->definition_index;
	attachment->object_type = object->object.type;
	attachment->node_index = collision->node_index;
	attachment->bsp_index = collision->bsp_index;
	attachment->region_index = collision->region_index;
	attachment->region_permutation = object->object.region_permutations[collision->region_index];
	*bsp = decal_object_bsp(attachment, matrix);
	if (!*bsp)
	{
		if (debug_decals_verbose)
			error(_error_silent, "object decals: could not resolve collision model %s (object flags 0x%lx, node %d, bsp %d)",
				tag_get_name(object->definition_index), object->object.flags,
				attachment->node_index, attachment->bsp_index);
		return FALSE;
	}
	if (!decal_object_surface_valid(*bsp, collision->surface_index))
	{
		if (debug_decals_verbose && VALID_INDEX(collision->surface_index, (*bsp)->surfaces.count))
		{
			struct collision_surface const *surface =
				TAG_BLOCK_GET_ELEMENT(&(*bsp)->surfaces, collision->surface_index, struct collision_surface);
			error(_error_silent, "object decals: rejected polygon %ld (plane 0x%lx of %ld, first edge %ld of %ld, flags 0x%x)",
				collision->surface_index, (unsigned long)surface->plane_designator, (*bsp)->bsp3d.planes.count,
				surface->first_edge_index, (*bsp)->edges.count, surface->flags);
		}
		return FALSE;
	}
	return TRUE;
}

/* port: the real projectile collision, recorded before the attached effect
runs. Its point is in the collision node's space so delayed events follow it. */
boolean decal_object_record_effect_impact(long effect_index, struct collision_result const *collision)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	struct object_decal_effect_impact *impact;
	struct collision_bsp *bsp;
	real_matrix4x3 const *matrix;

	if (!decal_collision_geometry_enabled() || effect_index == NONE ||
		!VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS) ||
		collision->type != _collision_result_object ||
		!object_try_and_get_and_verify_type(collision->object_index, DECAL_COLLISION_OBJECT_TYPE_MASK))
		return FALSE;

	impact = &object_decal_effect_impacts[index];
	impact->effect_index = NONE;
	if (!decal_object_collision(collision, &impact->attachment, &bsp, &matrix))
	{
		if (debug_decals_verbose)
			error(_error_silent, "object decals: invalid projectile collision node %d bsp %d surface %ld flags %d",
				collision->node_index, collision->bsp_index, collision->surface_index, collision->flags);
		return FALSE;
	}
	impact->collision = *collision;
	matrix4x3_inverse_transform_point(matrix, &collision->point, &impact->attachment.position);
	impact->effect_index = effect_index;
	if (debug_decals_verbose)
		error(_error_silent, "object decals: retained projectile hit object %ld (%s) node %d bsp %d surface %ld",
			collision->object_index, object_type_get_name(impact->attachment.object_type),
			collision->node_index, collision->bsp_index, collision->surface_index);
	return TRUE;
}

void decal_object_forget_effect_impact(long effect_index)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);

	if (effect_index != NONE && VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS))
		object_decal_effect_impacts[index].effect_index = NONE;
}

/* port: use the retained hit for a part which actually projects into
its surface. The effect's authored decal tag, projection velocity, rotation
input and size are unchanged. A part pointing elsewhere (or scaled down to
zero) keeps the ordinary directional test, as do unattached and water decals. */
boolean decal_object_new_from_effect_impact(long effect_index, long object_index, short node_index,
	long decal_definition_index, real_vector3d const *velocity, real radius_modifier)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	struct object_decal_effect_impact const *impact;
	struct collision_result collision;
	struct collision_bsp *bsp;
	struct collision_surface const *surface;
	real_matrix4x3 const *matrix;
	real_plane3d local_plane;
	real normal_projection;

	if (!decals_enabled || !decal_collision_projection_enabled() || effect_index == NONE ||
		!VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS) || decal_definition_index == NONE)
		return FALSE;
	if (TEST_FLAG(decal_definition_get(decal_definition_index)->flags, _decal_definition_water_effect_bit))
		return FALSE;
	if (advanced_decals_mode() == _decal_projection_advanced)
		return advanced_biped_effect_impact(effect_index, object_index, node_index, decal_definition_index, velocity, radius_modifier);
	if (!decal_collision_geometry_enabled()) return FALSE;
	impact = &object_decal_effect_impacts[index];
	if (impact->effect_index != effect_index || impact->attachment.object_index != object_index ||
		impact->attachment.node_index != node_index)
		return FALSE;
	bsp = decal_object_bsp(&impact->attachment, &matrix);
	if (!bsp || !decal_object_surface_valid(bsp, impact->collision.surface_index))
		return FALSE;

	collision = impact->collision;
	matrix4x3_transform_point(matrix, &impact->attachment.position, &collision.point);
	surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, collision.surface_index, struct collision_surface);
	bsp3d_get_plane_from_designator(&bsp->bsp3d, surface->plane_designator, &local_plane);
	matrix4x3_transform_plane(matrix, &local_plane, &collision.plane);

	/* port: the original decal ray tests front-facing surfaces. A zero
	velocity (including a part whose effect scale is zero), tangent or
	outgoing velocity must not acquire a hit merely because its parent
	projectile hit here. Let the ordinary projection find its own surface. */
	normal_projection = dot_product3d(&collision.plane.n, velocity);
	if (!(normal_projection < 0.0f))
	{
		if (debug_decals_verbose)
			error(_error_silent, "object decals: directional fallback for %s (velocity %f, %f, %f; normal component %f)",
				tag_get_name(decal_definition_index), velocity->i, velocity->j, velocity->k, normal_projection);
		return FALSE;
	}
	if (debug_decals_verbose)
		error(_error_silent, "object decals: projecting effect decal %s on retained surface %ld (normal component %f)",
			tag_get_name(decal_definition_index), collision.surface_index, normal_projection);
	decal_new_from_collision(decal_definition_index, &collision, velocity, radius_modifier, FALSE, NONE, NULL);
	return TRUE;
}

/* port: report the first submission, not every frame, when debug_decals_verbose is on */
void decal_object_debug_drawn(long decal_index)
{
	struct object_decal_attachment *attachment =
		&object_decal_attachments[DATUM_INDEX_TO_ABSOLUTE_INDEX(decal_index)];

	if (attachment->decal_index == decal_index && !attachment->debug_draw_reported)
	{
		attachment->debug_draw_reported = TRUE;
		collision_decal_submitted++;
		if (debug_decals_verbose) error(_error_silent, "object decals: submitted decal %ld on object %ld",
			decal_index, attachment->object_index);
	}
}

/* port: only submit unit collision decals alongside the normally posed,
opaque body. A hidden first-person body, camouflage, or an object culled in
this particular view must not be revealed by floating marks. */
void decal_unit_record_model_depth(long object_index)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);
	struct unit_datum const *unit;

	/* port: not every model's unique identifier is an object datum index.
	Reject unsalted identifiers before datum_try_and_get (which asserts). */
	if (!decal_collision_geometry_enabled() || object_index == NONE ||
		!((unsigned long)object_index & 0xffff0000UL) ||
		!VALID_INDEX(index, HALO_PORT_MAXIMUM_OBJECTS_PER_MAP) ||
		!object_header_data || !object_header_data->valid)
		return;
	unit = unit_try_and_get(object_index);
	if (!unit || !TEST_FLAG(DECAL_COLLISION_OBJECT_TYPE_MASK, unit->object.type) ||
		unit->unit.active_camouflage > 0.0f)
		return;

	if (unit_decal_depth_scene_index != render.scene_index)
	{
		csmemset(unit_decal_depth_objects, NONE, sizeof(unit_decal_depth_objects));
		unit_decal_depth_scene_index = render.scene_index;
	}
	unit_decal_depth_objects[index] = object_index;
}

static boolean decal_unit_model_depth_drawn(long object_index)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

	return object_index != NONE && VALID_INDEX(index, HALO_PORT_MAXIMUM_OBJECTS_PER_MAP) &&
		unit_decal_depth_scene_index == render.scene_index &&
		unit_decal_depth_objects[index] == object_index;
}

/* port: a stock decal has no matrix; an object decal resolves its current
node matrix for this frame. Missing attachments (including after restoring
a saved state) are not drawn as world-space vertices. */
boolean decal_object_render_matrix(long decal_index, real_matrix4x3 const **matrix)
{
	struct decal_datum const *decal = DECAL_GET(decal_index);
	struct object_decal_attachment const *attachment;

	*matrix = NULL;
	if (!TEST_FLAG(decal->flags, _decal_object_bit))
		return TRUE;
	attachment = &object_decal_attachments[DATUM_INDEX_TO_ABSOLUTE_INDEX(decal_index)];
	return decal_collision_geometry_enabled() &&
		attachment->decal_index == decal_index &&
		!attachment->hidden_in_structure &&
		(!TEST_FLAG(_object_mask_unit, attachment->object_type) ||
			decal_unit_model_depth_drawn(attachment->object_index)) &&
		decal_object_bsp(attachment, matrix) != NULL;
}

/* port: the hit may lie on a structure leaf boundary. Probe just outside
the object collision surface before treating the location as solid. */
static boolean decal_object_find_cluster(real_point3d const *position, real_vector3d const *normal,
	struct location *location)
{
	scenario_location_from_point(location, position);
	if (!VALID_INDEX(location->cluster_index, MAXIMUM_CLUSTERS_PER_STRUCTURE))
	{
		real_point3d outside;
		point_from_line3d(position, normal, 0.002f, &outside);
		scenario_location_from_point(location, &outside);
	}
	return VALID_INDEX(location->cluster_index, MAXIMUM_CLUSTERS_PER_STRUCTURE);
}

static boolean decal_object_update(long decal_index, struct decal_datum *decal)
{
	struct object_decal_attachment *attachment =
		&object_decal_attachments[DATUM_INDEX_TO_ABSOLUTE_INDEX(decal_index)];
	real_matrix4x3 const *matrix;
	real_point3d position;
	real_vector3d normal;
	struct location location;

	/* port: an occluded moving object still has a valid attachment. Do not use
	the render visibility check to decide whether to delete it. */
	if (!decal_collision_geometry_enabled() || attachment->decal_index != decal_index ||
		!decal_object_bsp(attachment, &matrix))
		return FALSE;
	matrix4x3_transform_point(matrix, &attachment->position, &position);
	if (decal->cluster_index != NONE && !attachment->hidden_in_structure && position.x == decal->position.x &&
		position.y == decal->position.y && position.z == decal->position.z)
		return TRUE;
	matrix4x3_transform_normal(matrix, &attachment->normal, &normal);
	if (!decal_object_find_cluster(&position, &normal, &location))
	{
		/* port: a device or unit moving into a wall can emerge again. Keep
		its lifetime ticking, but do not submit it in solid BSP. */
		if (decal->cluster_index != NONE &&
			!TEST_FLAG((_object_mask_device | _object_mask_unit), attachment->object_type))
			return FALSE;
		if (debug_decals_verbose && !attachment->hidden_in_structure)
			error(_error_silent, "object decals: concealed moving object decal %ld on object %ld", decal_index, attachment->object_index);
		attachment->hidden_in_structure = TRUE;
		decal->position = position;
		return TRUE;
	}
	if (debug_decals_verbose && attachment->hidden_in_structure)
		error(_error_silent, "object decals: revealed moving object decal %ld on object %ld", decal_index, attachment->object_index);
	attachment->hidden_in_structure = FALSE;
	if (location.cluster_index != decal->cluster_index)
	{
		decal_unlink(decal_index, decal);
		decal_reinsert(decal_index, location.cluster_index, decal->layer);
	}
	decal->position = position;
	return TRUE;
}

static void decal_object_discard(long decal_index, struct decal_datum *decal)
{
	if (TEST_FLAG(decal->flags, _decal_locked_bit))
	{
		SET_FLAG(decal->flags, _decal_locked_bit, FALSE);
		decal_globals->locked_count--;
	}
	rasterizer_decal_vertices_delete(decal_index);
}

/* ---------- end of file */
