#ifndef ADVANCED_BIPED_DECALS_H
#define ADVANCED_BIPED_DECALS_H

#include "math/real_math.h"

struct collision_result;
struct vertex_buffer;
struct triangle_buffer;
struct projectile_definition;

/* Console-only; mode 4 keeps the ordinary render state. */
extern short debug_advanced_decals;
enum { _advanced_decal_debug_metal_impacts = 4 };
void advanced_decal_debug_metal_impact(struct projectile_definition const *projectile, long ordinary_effect,
	struct collision_result const *collision, real_vector3d const *direction);

struct advanced_biped_decal_style
{
	long definition_index;
	short bitmap_index, layer;
	long creation_time;
	real lifetime, decay_time;
	pixel32 color;
};

struct advanced_biped_draw_vertex
{
	real_point3d position;
	unsigned long texcoord;
};

typedef void (*advanced_biped_draw_proc)(struct advanced_biped_decal_style const *, byte intensity,
	struct advanced_biped_draw_vertex const *, short vertex_count);

/* The effect retains the actual collision in node space until its decal part
runs. Non-inward parts keep the engine's ordinary directional projection. */
boolean advanced_biped_collision_receiver(struct collision_result const *collision);
boolean advanced_biped_record_impact(long effect_index, struct collision_result const *collision);
void advanced_biped_forget_impact(long effect_index);
boolean advanced_biped_effect_impact(long effect_index, long object_index, short node_index,
	long decal_definition_index, real_vector3d const *velocity, real radius_modifier);

/* Used by the stock decal creator for the tag-authored size, sprite, rotation and tint. */
boolean advanced_biped_prepare(struct collision_result const *collision, real_vector3d const *velocity,
	struct collision_result *mesh_collision);
boolean advanced_biped_store(struct advanced_biped_decal_style const *style, real_matrix4x3 const *basis,
	real_rectangle2d const *extent, real_rectangle2d const *sprite_bounds, real radius);

/* A BSP switch invalidates view-local depth evidence, not marks. */
void advanced_biped_invalidate_view(void);
void advanced_biped_reset(void);
void advanced_biped_update(void);
void advanced_biped_record_depth(long object_index, struct vertex_buffer const *vertices,
	struct triangle_buffer const *triangles, real_matrix4x3 const *matrices, short node_count);
void advanced_biped_draw(short layer, real zoffset, real_point3d const *camera, advanced_biped_draw_proc draw);

#endif
