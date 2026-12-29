/* Render-only biped decals. The stock collision selects the recipient, but
no collision polygon, raw model-buffer pointer, or posed vertex is saved in
the pool. Each clipped polygon follows its source vertices' two-node skin. */
#include "cseries.h"
#include "advanced_biped_decals.h"
#include "advanced_decal_geometry.h"
#include "advanced_decals.h"
#include "object_mesh.h"
#include "model_geometry_types.h"
#include "objects/objects.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "units/units.h"
#include "models/model_definitions.h"
#include "physics/collisions.h"
#include "effects/decals.h"
#include "effects/decal_definitions.h"
#include "effects/effect_definitions.h"
#include "items/projectile_definitions.h"
#include "game/game_globals.h"
#include "render/render.h"
#include "game/game.h"
#include <stdlib.h>
#include <string.h>

/* Limit the projection work even if a custom map supplies a huge decal. */
enum { BIPED_DECAL_CANDIDATES = 256, BIPED_DECAL_DEPTH_BUCKETS = 4096 };

struct biped_decal_source_vertex
{
	real_point3d position;
	real weight;
	byte nodes[2];
};

struct biped_decal_polygon_vertex
{
	real barycentric[3];
	unsigned long texcoord;
};

struct biped_decal_triangle
{
	struct object_mesh_triangle_source source;
	struct biped_decal_source_vertex vertices[3];
	short count;
	struct biped_decal_polygon_vertex polygon[ADVANCED_DECAL_POLYGON_VERTICES];
};

struct biped_decal
{
	struct advanced_biped_decal_style style;
	long definition_index, model_index;
	short triangle_count;
	struct biped_decal_triangle triangles[1];
};

enum
{
	BIPED_DECAL_MAX_TRIANGLES = (ADVANCED_DECAL_MAXIMUM_RECORD_BYTES - sizeof(struct biped_decal)) / sizeof(struct biped_decal_triangle) + 1,
	BIPED_DECAL_MAX_DRAW_VERTICES = BIPED_DECAL_MAX_TRIANGLES * (ADVANCED_DECAL_POLYGON_VERTICES - 2) * 3
};

struct biped_decal_impact
{
	long effect_index, object_index, definition_index;
	short node_index;
	real_point3d point;
	real_vector3d normal;
};

struct biped_decal_candidate
{
	long triangle_index;
	boolean connected;
	short count;
	struct advanced_decal_clip_vertex polygon[ADVANCED_DECAL_POLYGON_VERTICES];
};

struct biped_decal_depth_part
{
	long object_index;
	void const *vertices, *triangles;
	long vertex_offset, vertex_count, triangle_count;
	short pose_index;
};

struct biped_decal_depth_pose
{
	long object_index;
	short node_count;
	real_matrix4x3 matrices[OBJECT_MESH_MAXIMUM_NODES];
};

static struct biped_decal_impact impacts[HALO_PORT_MAXIMUM_EFFECTS];
static struct biped_decal_depth_part depth_parts[BIPED_DECAL_DEPTH_BUCKETS];
static long depth_scene = NONE;
static long depth_mark_objects[HALO_PORT_MAXIMUM_OBJECTS_PER_MAP];
static struct biped_decal_depth_pose *depth_poses;
static short depth_pose_count, depth_pose_capacity;
static struct object_mesh const *prepared_mesh;
static long prepared_object, prepared_definition, prepared_triangle;
static real_point3d *posed_vertices;
static struct biped_decal_candidate *candidates;
static struct advanced_biped_draw_vertex draw_vertices[BIPED_DECAL_MAX_DRAW_VERTICES];

static struct object_datum *biped_decal_object(long object_index)
{
	if (object_index == NONE || !((unsigned long)object_index & 0xffff0000UL) ||
		!object_header_data || !object_header_data->valid ||
		!VALID_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index), object_header_data->maximum_count))
		return NULL;
	return object_try_and_get_and_verify_type(object_index, _object_mask_biped);
}

/* Mode 4 is a visual test, not a material response override. Read the
projectile's thick-metal default effect and project only its decal parts
at the original hit. Do not create an effect instance or alter its tags. */
void advanced_decal_debug_metal_impact(struct projectile_definition const *projectile, long ordinary_effect,
	struct collision_result const *collision, real_vector3d const *direction)
{
	struct projectile_material_response_definition const *metal;
	struct effect_definition const *effect;
	unsigned long *seed, saved_seed;
	long event_index, part_index;

	if (debug_advanced_decals != _advanced_decal_debug_metal_impacts ||
		advanced_decals_mode() != _decal_projection_advanced || !decals_enabled ||
		(collision->type != _collision_result_object && collision->type != _collision_result_structure) ||
		!(dot_product3d(&collision->plane.n, direction) < 0.f) ||
		!projectile->projectile.material_responses.address ||
		!VALID_INDEX(_material_thick_metal, projectile->projectile.material_responses.count)) return;

	metal = TAG_BLOCK_GET_ELEMENT(&projectile->projectile.material_responses, _material_thick_metal,
		struct projectile_material_response_definition);
	/* The ordinary effect will already make these marks on its own. */
	if (metal->default_effect.index == NONE || metal->default_effect.index == ordinary_effect) return;
	effect = tag_get(EFFECT_DEFINITION_TAG, metal->default_effect.index);
	if (!effect || !effect->events.address || effect->events.count <= 0 ||
		effect->events.count > MAXIMUM_EFFECT_EVENTS) return;

	/* Testing must not perturb even the ordinary local visual RNG stream. */
	seed = get_global_local_random_seed_address();
	saved_seed = *seed;
	for (event_index = 0; event_index < effect->events.count; event_index++)
	{
		struct effect_event_definition const *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index,
			struct effect_event_definition);
		if (!event->parts.address || event->parts.count <= 0 || event->parts.count > MAXIMUM_EFFECT_PARTS_PER_EVENT)
			continue;
		for (part_index = 0; part_index < event->parts.count; part_index++)
		{
			struct effect_part_definition const *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index,
				struct effect_part_definition);
			if (part->runtime_base_class_tag == DECAL_GROUP_TAG && part->reference.index != NONE &&
				valid_real(part->radius_modifier_lower_bound) && valid_real(part->radius_modifier_upper_bound))
			{
				real radius_modifier = real_seed_random_range(seed,
					part->radius_modifier_lower_bound, part->radius_modifier_upper_bound);
				decal_debug_impact_from_collision(part->reference.index, collision, direction, radius_modifier);
			}
		}
	}
	*seed = saved_seed;
}

static short biped_node_count(struct object_datum const *object)
{
	return (short)(object->object.node_matrices.size / sizeof(real_matrix4x3));
}

boolean advanced_biped_collision_receiver(struct collision_result const *collision)
{
	struct object_datum const *object;
	if (advanced_decals_mode() != _decal_projection_advanced || collision->type != _collision_result_object)
		return FALSE;
	object = biped_decal_object(collision->object_index);
	return object && !TEST_FLAG(object->object.flags, _object_invisible_bit) &&
		!TEST_FLAG(object->object.flags, _object_forge_phased_bit) &&
		!TEST_FLAG(object->object.flags, _object_no_collisions_bit);
}

void advanced_biped_forget_impact(long effect_index)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	if (effect_index != NONE && VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS))
		impacts[index].effect_index = NONE;
}

void advanced_biped_record_impact(long effect_index, struct collision_result const *collision)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	struct biped_decal_impact *impact;
	struct object_datum *object;
	real_matrix4x3 const *matrix;

	if (effect_index == NONE || !VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS) ||
		!advanced_biped_collision_receiver(collision)) return;
	object = biped_decal_object(collision->object_index);
	if (!object || !VALID_INDEX(collision->node_index, biped_node_count(object))) return;
	matrix = object_get_node_matrices(collision->object_index) + collision->node_index;
	if (!(matrix->scale > _real_epsilon && valid_real(matrix->scale))) return;
	impact = &impacts[index];
	impact->effect_index = effect_index;
	impact->object_index = collision->object_index;
	impact->definition_index = object->definition_index;
	impact->node_index = collision->node_index;
	matrix4x3_inverse_transform_point(matrix, &collision->point, &impact->point);
	matrix4x3_inverse_transform_normal(matrix, &collision->plane.n, &impact->normal);
}

boolean advanced_biped_effect_impact(long effect_index, long object_index, short node_index,
	long decal_definition_index, real_vector3d const *velocity, real radius_modifier)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	struct biped_decal_impact const *impact;
	struct object_datum *object;
	real_matrix4x3 const *matrix;
	struct collision_result collision;

	if (!decals_enabled || advanced_decals_mode() != _decal_projection_advanced ||
		effect_index == NONE || decal_definition_index == NONE || !VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS)) return FALSE;
	impact = &impacts[index];
	if (impact->effect_index != effect_index || impact->object_index != object_index || impact->node_index != node_index)
		return FALSE;
	object = biped_decal_object(object_index);
	if (!object || object->definition_index != impact->definition_index || !VALID_INDEX(node_index, biped_node_count(object)))
		return FALSE;
	matrix = object_get_node_matrices(object_index) + node_index;
	if (!(matrix->scale > _real_epsilon && valid_real(matrix->scale))) return FALSE;
	memset(&collision, 0, sizeof(collision));
	collision.type = _collision_result_object;
	collision.object_index = object_index;
	collision.node_index = node_index;
	matrix4x3_transform_point(matrix, &impact->point, &collision.point);
	matrix4x3_transform_normal(matrix, &impact->normal, &collision.plane.n);
	collision.plane.d = collision.point.x * collision.plane.n.i + collision.point.y * collision.plane.n.j + collision.point.z * collision.plane.n.k;
	if (!(dot_product3d(&collision.plane.n, velocity) < 0.f)) return FALSE;
	/* The effect's own directional projection may still put a decal on the
	world, but an inward biped mark must never fall back to its collision hull. */
	decal_new_from_collision(decal_definition_index, &collision, velocity, radius_modifier, FALSE, NONE, NULL);
	return TRUE;
}

static boolean biped_relative_matrices(long object_index, struct object_datum const *object,
	struct model const *model, real_matrix4x3 *relative)
{
	short i;
	real_matrix4x3 const *nodes;
	if (!model || model->nodes.count <= 0 || model->nodes.count > OBJECT_MESH_MAXIMUM_NODES ||
		model->nodes.count > biped_node_count(object) || !model->nodes.address) return FALSE;
	nodes = object_get_node_matrices(object_index);
	for (i = 0; i < model->nodes.count; i++)
	{
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, i, struct model_node);
		matrix4x3_multiply(&nodes[i], &node->runtime_default_inverse_matrix, &relative[i]);
	}
	return TRUE;
}

static void posed_triangle(long index, real_point3d points[3])
{
	short i;
	for (i = 0; i < 3; i++) points[i] = posed_vertices[prepared_mesh->triangles[index][i]];
}

boolean advanced_biped_prepare(struct collision_result const *collision, real_vector3d const *velocity,
	struct collision_result *mesh_collision)
{
	struct object_datum const *object;
	struct model const *model;
	real_matrix4x3 relative[OBJECT_MESH_MAXIMUM_NODES];
	real_vector3d direction = *velocity, best_normal;
	real reach, nearest;
	long i, best = NONE;

	prepared_mesh = NULL;
	if (!advanced_biped_collision_receiver(collision)) return FALSE;
	advanced_decals_note(_advanced_decal_projection);
	object = biped_decal_object(collision->object_index);
	if (!(normalize3d(&direction) > 0.f) || !(dot_product3d(&direction, &collision->plane.n) < 0.f))
		goto no_hit;
	prepared_mesh = object_mesh_get_for_decals(collision->object_index);
	if (!prepared_mesh) goto no_mesh;
	model = model_definition_get(prepared_mesh->model_index);
	if (!biped_relative_matrices(collision->object_index, object, model, relative)) goto no_mesh;
	if (!posed_vertices) posed_vertices = malloc(sizeof(*posed_vertices) * OBJECT_MESH_MAXIMUM_VERTICES);
	if (!candidates) candidates = malloc(sizeof(*candidates) * BIPED_DECAL_CANDIDATES);
	if (!posed_vertices || !candidates) goto no_mesh;
	for (i = 0; i < prepared_mesh->vertex_count; i++)
	{
		struct object_mesh_vertex const *vertex = &prepared_mesh->vertices[i];
		if (!advanced_decal_skin_point(&vertex->position, vertex->nodes, prepared_mesh->decal_weights[i],
			relative, prepared_mesh->node_count, &posed_vertices[i])) goto no_mesh;
	}
	/* The collision point is only a hint. Search a short segment on either
	side, scaled with the biped, not an unbounded ray through the whole map. */
	reach = PIN(object->object.bounding_sphere_radius * .45f, .06f, .4f);
	nearest = reach;
	for (i = 0; i < prepared_mesh->triangle_count; i++)
	{
		real_point3d points[3];
		real_vector3d normal;
		real distance;
		posed_triangle(i, points);
		if (advanced_decal_ray_triangle(points, &collision->point, &direction, reach, &distance, &normal) &&
			(dot_product3d(&normal, &collision->plane.n) > .05f) && (best == NONE || distance < nearest))
		{
			best = i; nearest = distance; best_normal = normal;
		}
	}
	if (best == NONE) goto no_hit;
	prepared_object = collision->object_index;
	prepared_definition = object->definition_index;
	prepared_triangle = best;
	*mesh_collision = *collision;
	point_from_line3d(&collision->point, &direction, nearest, &mesh_collision->point);
	mesh_collision->plane.n = best_normal;
	mesh_collision->plane.d = mesh_collision->point.x * best_normal.i + mesh_collision->point.y * best_normal.j + mesh_collision->point.z * best_normal.k;
	return TRUE;
no_mesh:
	advanced_decals_note(_advanced_decal_no_mesh);
	prepared_mesh = NULL;
	return FALSE;
no_hit:
	advanced_decals_note(_advanced_decal_no_hit);
	prepared_mesh = NULL;
	return FALSE;
}

/* Parts and UV seams can duplicate an edge's vertices. Both bind and posed
positions must coincide, so a hand beside the torso cannot acquire a mark. */
static boolean biped_triangles_share_edge(long first, long second)
{
	short a, b, matches = 0;
	for (a = 0; a < 3; a++)
	{
		unsigned short x = prepared_mesh->triangles[first][a];
		for (b = 0; b < 3; b++)
		{
			unsigned short y = prepared_mesh->triangles[second][b];
			if (x == y || (distance_squared3d(&posed_vertices[x], &posed_vertices[y]) < .00000001f &&
				distance_squared3d(&prepared_mesh->vertices[x].position, &prepared_mesh->vertices[y].position) < .00000001f))
			{
				matches++;
				break;
			}
		}
	}
	return matches >= 2;
}

boolean advanced_biped_store(struct advanced_biped_decal_style const *style, real_matrix4x3 const *basis,
	real_rectangle2d const *extent, real_rectangle2d const *sprite_bounds, real radius)
{
	long i;
	short count = 0, connected = 0, seed = NONE;
	boolean changed;
	real depth = PIN(radius * .75f, .006f, .15f);
	struct biped_decal *mark;
	int index;

	if (!prepared_mesh || !(radius > 0.f && valid_real(radius)) ||
		!valid_real(sprite_bounds->x0) || !valid_real(sprite_bounds->x1) ||
		!valid_real(sprite_bounds->y0) || !valid_real(sprite_bounds->y1) ||
		!valid_real(extent->x0) || !valid_real(extent->x1) || !valid_real(extent->y0) || !valid_real(extent->y1)) goto no_hit;
	for (i = 0; i < prepared_mesh->triangle_count; i++)
	{
		real_point3d points[3];
		real_vector3d normal;
		struct advanced_decal_clip_vertex polygon[ADVANCED_DECAL_POLYGON_VERTICES];
		short vertices;
		posed_triangle(i, points);
		if (!advanced_decal_face_normal(points, &normal) || dot_product3d(&normal, &basis->up) < .25f) continue;
		vertices = advanced_decal_clip_triangle(points, basis, extent, depth, polygon);
		if (vertices < 3) continue;
		if (count >= BIPED_DECAL_CANDIDATES) goto too_complex;
		candidates[count].triangle_index = i;
		candidates[count].connected = FALSE;
		candidates[count].count = vertices;
		memcpy(candidates[count].polygon, polygon, vertices * sizeof(*polygon));
		if (i == prepared_triangle) seed = count;
		count++;
	}
	if (seed == NONE) goto no_hit;
	candidates[seed].connected = TRUE;
	connected = 1;
	/* Only the component touching the ray-hit triangle receives the mark. */
	do
	{
		short a, b;
		changed = FALSE;
		for (a = 0; a < count; a++) if (candidates[a].connected)
			for (b = 0; b < count; b++) if (!candidates[b].connected &&
				biped_triangles_share_edge(candidates[a].triangle_index, candidates[b].triangle_index))
			{
				candidates[b].connected = TRUE; connected++; changed = TRUE;
				if (connected > BIPED_DECAL_MAX_TRIANGLES) goto too_complex;
			}
	} while (changed);
	index = advanced_decals_allocate(prepared_object, sizeof(*mark) + (connected - 1) * sizeof(mark->triangles[0]));
	if (index == ADVANCED_DECAL_NONE) return FALSE;
	mark = advanced_decals_get(index)->data;
	mark->style = *style;
	mark->definition_index = prepared_definition;
	mark->model_index = prepared_mesh->model_index;
	for (i = 0; i < count; i++) if (candidates[i].connected)
	{
		struct biped_decal_triangle *out = &mark->triangles[mark->triangle_count++];
		long triangle = candidates[i].triangle_index;
		short j;
		out->source = prepared_mesh->sources[triangle];
		out->count = candidates[i].count;
		for (j = 0; j < 3; j++)
		{
			unsigned short vertex = prepared_mesh->triangles[triangle][j];
			struct object_mesh_vertex const *in = &prepared_mesh->vertices[vertex];
			out->vertices[j].position = in->position;
			out->vertices[j].nodes[0] = in->nodes[0];
			out->vertices[j].nodes[1] = in->nodes[1];
			out->vertices[j].weight = prepared_mesh->decal_weights[vertex];
		}
		for (j = 0; j < out->count; j++)
		{
			struct advanced_decal_clip_vertex const *in = &candidates[i].polygon[j];
			real u = (in->coordinate[0] - extent->x0) / (extent->x1 - extent->x0);
			real v = (in->coordinate[1] - extent->y0) / (extent->y1 - extent->y0);
			unsigned long packed_u, packed_v;
			u = PIN(sprite_bounds->x0 + (sprite_bounds->x1 - sprite_bounds->x0) * u, 0.f, 1.f);
			v = PIN(sprite_bounds->y0 + (sprite_bounds->y1 - sprite_bounds->y0) * v, 0.f, 1.f);
			packed_u = (unsigned long)(u * 32767.f + .5f);
			packed_v = (unsigned long)(v * 32767.f + .5f);
			memcpy(out->polygon[j].barycentric, in->barycentric, sizeof(in->barycentric));
			out->polygon[j].texcoord = packed_u | (packed_v << 16);
		}
	}
	return TRUE;
no_hit:
	advanced_decals_note(_advanced_decal_no_hit);
	return FALSE;
too_complex:
	advanced_decals_note(_advanced_decal_too_complex);
	return FALSE;
}

static struct model const *biped_decal_model(struct advanced_decal_record const *record, struct biped_decal const *mark,
	struct object_datum **object_out)
{
	struct object_datum *object = biped_decal_object(record->object_index);
	struct object_definition const *definition;
	if (!object || object->definition_index != mark->definition_index) return NULL;
	definition = object_definition_get(object->definition_index);
	if (!definition || definition->object.model.index != mark->model_index) return NULL;
	*object_out = object;
	return model_definition_get(mark->model_index);
}

static struct model_geometry_part const *biped_decal_part(struct object_datum const *object, struct model const *model,
	struct object_mesh_triangle_source const *source)
{
	struct model_geometry const *geometry;
	if (!VALID_INDEX(source->region_index, MAXIMUM_REGIONS_PER_OBJECT) ||
		object->object.region_permutations[source->region_index] != source->permutation_index ||
		!VALID_INDEX(source->geometry_index, model->geometries.count) || !model->geometries.address) return NULL;
	geometry = TAG_BLOCK_GET_ELEMENT(&model->geometries, source->geometry_index, struct model_geometry);
	if (!VALID_INDEX(source->part_index, geometry->parts.count) || !geometry->parts.address) return NULL;
	return TAG_BLOCK_GET_ELEMENT(&geometry->parts, source->part_index, struct model_geometry_part);
}

void advanced_biped_update(void)
{
	int index = advanced_decals_first();
	while (index != ADVANCED_DECAL_NONE)
	{
		struct advanced_decal_record *record = advanced_decals_get(index);
		struct biped_decal *mark = record->data;
		struct object_datum *object;
		struct model const *model = biped_decal_model(record, mark, &object);
		int next = record->next;
		real elapsed = (game_time_get() - mark->style.creation_time) * (1.f / TICKS_PER_SECOND);
		if (!model || elapsed < 0.f)
		{
			advanced_decals_note(_advanced_decal_invalidated);
			advanced_decals_remove(index);
		}
		else if (mark->style.lifetime > 0.f && elapsed >= mark->style.lifetime)
		{
			advanced_decals_note(_advanced_decal_expired);
			advanced_decals_remove(index);
		}
		else
		{
			short read, write = 0;
			for (read = 0; read < mark->triangle_count; read++)
				if (biped_decal_part(object, model, &mark->triangles[read].source))
				{
					if (write != read) mark->triangles[write] = mark->triangles[read];
					write++;
				}
			mark->triangle_count = write;
			if (!write)
			{
				advanced_decals_note(_advanced_decal_invalidated);
				advanced_decals_remove(index);
			}
		}
		index = next;
	}
}

/* Use the actual depth-writing buffers, not just the object's model index:
LOD, first-person legs and invisible parts may not draw this very triangle. */
static unsigned long depth_part_hash(long object_index, void const *vertices, void const *triangles, long offset)
{
	return ((unsigned long)object_index * 2654435761UL ^ (unsigned long)vertices ^ ((unsigned long)triangles >> 4) ^ (unsigned long)offset) & (BIPED_DECAL_DEPTH_BUCKETS - 1);
}

static boolean depth_part_matches(struct biped_decal_depth_part const *part, long object_index,
	struct vertex_buffer const *vertices, struct triangle_buffer const *triangles)
{
	return part->object_index == object_index && part->vertices == vertices->hardware_format &&
		part->triangles == triangles->hardware_format && part->vertex_offset == vertices->offset &&
		part->vertex_count == vertices->count && part->triangle_count == triangles->count;
}

/* Capture the relative matrices actually supplied to the renderer. Their
storage can be reused before the decal pass, so take a copy per distinct pose
of a marked object. The view cache is bounded by the decal pool's mark count. */
static short biped_depth_pose(long object_index, real_matrix4x3 const *matrices, short node_count)
{
	short i;
	for (i = 0; i < depth_pose_count; i++)
		if (depth_poses[i].object_index == object_index && depth_poses[i].node_count == node_count &&
			!memcmp(depth_poses[i].matrices, matrices, node_count * sizeof(*matrices))) return i;
	if (depth_pose_count == depth_pose_capacity)
	{
		short capacity = depth_pose_capacity ? depth_pose_capacity * 2 : 8;
		struct biped_decal_depth_pose *poses;
		if (depth_pose_capacity == ADVANCED_DECAL_MAXIMUM_COUNT) return NONE;
		if (capacity > ADVANCED_DECAL_MAXIMUM_COUNT) capacity = ADVANCED_DECAL_MAXIMUM_COUNT;
		poses = realloc(depth_poses, capacity * sizeof(*poses));
		if (!poses) return NONE;
		depth_poses = poses;
		depth_pose_capacity = capacity;
	}
	i = depth_pose_count++;
	depth_poses[i].object_index = object_index;
	depth_poses[i].node_count = node_count;
	memcpy(depth_poses[i].matrices, matrices, node_count * sizeof(*matrices));
	return i;
}

void advanced_biped_record_depth(long object_index, struct vertex_buffer const *vertices,
	struct triangle_buffer const *triangles, real_matrix4x3 const *matrices, short node_count)
{
	unsigned long at, i;
	struct unit_datum const *unit;
	long slot;
	if (!advanced_decals_statistics()->count || !vertices || !triangles || !vertices->hardware_format ||
		!triangles->hardware_format || !matrices || node_count <= 0 || node_count > OBJECT_MESH_MAXIMUM_NODES ||
		!biped_decal_object(object_index)) return;
	unit = unit_try_and_get(object_index);
	if (!unit || unit->unit.active_camouflage > 0.f) return;
	if (depth_scene != render.scene_index)
	{
		int index;
		memset(depth_parts, 0, sizeof(depth_parts));
		memset(depth_mark_objects, 0, sizeof(depth_mark_objects));
		depth_pose_count = 0;
		depth_scene = render.scene_index;
		for (index = advanced_decals_first(); index != ADVANCED_DECAL_NONE; index = advanced_decals_get(index)->next)
		{
			long owner = advanced_decals_get(index)->object_index;
			long owner_slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(owner);
			if (VALID_INDEX(owner_slot, HALO_PORT_MAXIMUM_OBJECTS_PER_MAP))
				depth_mark_objects[owner_slot] = owner;
		}
	}
	slot = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);
	if (!VALID_INDEX(slot, HALO_PORT_MAXIMUM_OBJECTS_PER_MAP) || depth_mark_objects[slot] != object_index) return;
	at = depth_part_hash(object_index, vertices->hardware_format, triangles->hardware_format, vertices->offset);
	for (i = 0; i < BIPED_DECAL_DEPTH_BUCKETS; i++, at = (at + 1) & (BIPED_DECAL_DEPTH_BUCKETS - 1))
	{
		struct biped_decal_depth_part *part = &depth_parts[at];
		if (!part->vertices)
		{
			short pose_index = biped_depth_pose(object_index, matrices, node_count);
			if (pose_index == NONE) return;
			part->object_index = object_index; part->vertices = vertices->hardware_format; part->triangles = triangles->hardware_format;
			part->vertex_offset = vertices->offset; part->vertex_count = vertices->count; part->triangle_count = triangles->count;
			part->pose_index = pose_index;
			return;
		}
		if (depth_part_matches(part, object_index, vertices, triangles)) return;
	}
}

static struct biped_decal_depth_pose const *biped_part_pose(long object_index, struct model_geometry_part const *geometry)
{
	unsigned long at, i;
	struct vertex_buffer const *vertices = &geometry->vertex_buffer;
	struct triangle_buffer const *triangles = &geometry->triangle_buffer;
	if (depth_scene != render.scene_index || !vertices->hardware_format || !triangles->hardware_format) return NULL;
	at = depth_part_hash(object_index, vertices->hardware_format, triangles->hardware_format, vertices->offset);
	for (i = 0; i < BIPED_DECAL_DEPTH_BUCKETS; i++, at = (at + 1) & (BIPED_DECAL_DEPTH_BUCKETS - 1))
	{
		struct biped_decal_depth_part const *part = &depth_parts[at];
		if (!part->vertices) return NULL;
		if (depth_part_matches(part, object_index, vertices, triangles))
			return &depth_poses[part->pose_index];
	}
	return NULL;
}

/* Move every vertex of a mark towards the camera by the same fraction of
its view ray. This preserves the projected edges and orientation of the
mesh, including seams between triangles with different face normals. */
static real biped_decal_view_bias(real_point3d const *camera, real_point3d const *reference, real zoffset)
{
	real_vector3d direction;
	real distance;
	vector_from_points3d(camera, reference, &direction);
	distance = normalize3d(&direction);
	return distance > 0.f ? PIN(PIN(zoffset * 2.f, 0.f, .02f) / distance, 0.f, .1f) : 0.f;
}

void advanced_biped_draw(short layer, real zoffset, real_point3d const *camera, advanced_biped_draw_proc draw)
{
	int index;
	if (!advanced_decals_statistics()->count) return;
	for (index = advanced_decals_first(); index != ADVANCED_DECAL_NONE; index = advanced_decals_get(index)->next)
	{
		struct advanced_decal_record const *record = advanced_decals_get(index);
		struct biped_decal const *mark = record->data;
		struct object_datum *object;
		struct model const *model;
		short i, count = 0;
		real elapsed, alpha = 1.f, view_bias = 0.f;
		if (mark->style.layer != layer) continue;
		if (depth_scene != render.scene_index) { advanced_decals_note(_advanced_decal_hidden); continue; }
		model = biped_decal_model(record, mark, &object);
		if (!model) continue;
		for (i = 0; i < mark->triangle_count; i++)
		{
			struct biped_decal_triangle const *triangle = &mark->triangles[i];
			struct model_geometry_part const *part = biped_decal_part(object, model, &triangle->source);
			struct biped_decal_depth_pose const *pose;
			real_point3d points[3];
			real_vector3d normal;
			struct advanced_biped_draw_vertex polygon[ADVANCED_DECAL_POLYGON_VERTICES];
			short j;
			if (!part) continue;
			pose = biped_part_pose(record->object_index, part);
			if (!pose || pose->node_count != model->nodes.count) continue;
			for (j = 0; j < 3; j++)
				if (!advanced_decal_skin_point(&triangle->vertices[j].position, triangle->vertices[j].nodes,
					triangle->vertices[j].weight, pose->matrices, pose->node_count, &points[j])) break;
			if (j != 3 || !advanced_decal_face_normal(points, &normal)) continue;
			if (!count && camera) view_bias = biped_decal_view_bias(camera, &points[0], zoffset);
			for (j = 0; j < triangle->count; j++)
			{
				advanced_decal_barycentric_point(points, triangle->polygon[j].barycentric, &polygon[j].position);
				if (view_bias > 0.f)
				{
					real_vector3d direction;
					vector_from_points3d(&polygon[j].position, camera, &direction);
					point_from_line3d(&polygon[j].position, &direction, view_bias, &polygon[j].position);
				}
				polygon[j].texcoord = triangle->polygon[j].texcoord;
			}
			for (j = 1; j + 1 < triangle->count && count + 3 <= BIPED_DECAL_MAX_DRAW_VERTICES; j++)
			{
				draw_vertices[count++] = polygon[0]; draw_vertices[count++] = polygon[j]; draw_vertices[count++] = polygon[j + 1];
			}
		}
		if (!count) { advanced_decals_note(_advanced_decal_hidden); continue; }
		elapsed = (game_time_get() - mark->style.creation_time) * (1.f / TICKS_PER_SECOND);
		if (mark->style.lifetime > 0.f && mark->style.decay_time > 0.f)
			alpha = PIN((mark->style.lifetime - elapsed) / mark->style.decay_time, 0.f, 1.f);
		draw(&mark->style, (byte)(alpha * 255.f + .5f), draw_vertices, count);
		advanced_decals_note(_advanced_decal_rendered);
	}
}

void advanced_biped_reset(void)
{
	memset(impacts, 0, sizeof(impacts));
	depth_scene = NONE;
	depth_pose_count = depth_pose_capacity = 0;
	if (depth_poses) free(depth_poses);
	depth_poses = NULL;
	prepared_mesh = NULL;
	if (posed_vertices) free(posed_vertices);
	posed_vertices = NULL;
	if (candidates) free(candidates);
	candidates = NULL;
	object_mesh_release_decal_mesh();
}
