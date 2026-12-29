/*
DECALS.H

header included in hcex build.
*/

#ifndef __DECALS_H
#define __DECALS_H
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"

/* ---------- constants */

/* ---------- macros */

/* port: solid scenery, devices and vehicles. Biped collision meshes and items
are excluded; Advanced biped decals will use render geometry instead. */
#define DECAL_COLLISION_OBJECT_TYPE_MASK (_object_mask_scenery | _object_mask_device | _object_mask_vehicle)

/* ---------- structures */

struct collision_result;
struct decal_editor_geometry;

/* ---------- prototypes/DECALS.C */

void decals_initialize(
	void);
void decals_initialize_for_new_map(
	void);
void decals_unlock(
	boolean permanent);
void decal_delete(
	long decal_index);
long decal_get_first_decal_index(
	short cluster_index,
	short layer);
void decal_new_from_media_collision(
	long decal_definition_index,
	struct collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry);
/* port: keep the projectile's collision surface until its effect generates a decal */
boolean decal_object_record_effect_impact(long effect_index, struct collision_result const *collision);
void decal_object_forget_effect_impact(long effect_index);
boolean decal_object_new_from_effect_impact(long effect_index, long object_index, short node_index,
	long decal_definition_index, real_vector3d const *velocity, real radius_modifier);
void decal_object_debug_drawn(long decal_index);
void decal_object_note_no_effect(void);
/* port: project an existing non-water decal for the Advanced metal-impact test */
void decal_debug_impact_from_collision(long decal_definition_index, struct collision_result const *collision,
	real_vector3d const *direction, real radius_modifier);
/* port: record a unit body submitted to the depth buffer for this view */
void decal_unit_record_model_depth(long object_index);
/* port: whether the decal can be drawn, and its object node matrix (if any) */
boolean decal_object_render_matrix(long decal_index, real_matrix4x3 const **matrix);
void render_debug_decals(
	void);
void decal_new_from_collision(
	long decal_definition_index,
	struct collision_result const *collision,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry);
void decal_new(
	long decal_definition_index,
	real_point3d const *origin,
	real_vector3d const *velocity,
	real radius_modifier,
	boolean permanent,
	short forced_sequence_index,
	struct decal_editor_geometry *editor_geometry);
pixel32 real_a_rgb_color_to_pixel32(
	real alpha,
	real_rgb_color const *color);

/* ---------- globals */

extern boolean decals_enabled;
extern boolean debug_decals;
extern boolean debug_decals_verbose;
void rasterizer_decal_cache_usage(long *bytes, long *capacity);

/* ---------- public code */

void decals_dispose(
	void);
void decals_dispose_from_old_map(
	void);
/* port: clear attachments outside the restored game state */
void decals_forget_non_saved_attachments(void);
boolean decal_collision_projection_enabled(void);
void decals_update(
	void);
void decals_delete_permanent_from_cluster(
	short cluster_index);
void decals_disconnect_from_structure_bsp(
	void);
void decals_reconnect_to_structure_bsp(
	void);

#endif // __DECALS_H
