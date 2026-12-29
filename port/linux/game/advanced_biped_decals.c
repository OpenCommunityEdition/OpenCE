/* Advanced object decals. The stock collision selects the recipient, but
no collision polygon, raw model-buffer pointer, or posed vertex is saved in
the pool. Each clipped polygon follows its source vertices' two-node skin.
The advanced_biped entry points also serve rigid and animated objects. */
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
	short node_index, region_index;
	byte region_permutation;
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
static real_matrix4x3 prepared_relative[OBJECT_MESH_MAXIMUM_NODES];
static real_point3d *posed_vertices, *lod_posed_vertices;
static struct biped_decal_triangle projected_triangles[BIPED_DECAL_MAX_TRIANGLES];
static struct biped_decal_candidate *candidates;
static struct advanced_biped_draw_vertex draw_vertices[BIPED_DECAL_MAX_DRAW_VERTICES];

static struct object_datum *biped_decal_object(long object_index)
{
	if (object_index == NONE || !((unsigned long)object_index & 0xffff0000UL) ||
		!object_header_data || !object_header_data->valid ||
		!VALID_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index), object_header_data->maximum_count))
		return NULL;
	return object_try_and_get_and_verify_type(object_index,
		_object_mask_unit | _object_mask_scenery | _object_mask_device);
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

static boolean biped_decal_receiver_visible(struct object_datum const *object)
{
	return object && !TEST_FLAG(object->object.flags, _object_invisible_bit) &&
		!TEST_FLAG(object->object.flags, _object_forge_phased_bit) &&
		!TEST_FLAG(object->object.flags, _object_no_collisions_bit);
}

boolean advanced_biped_collision_receiver(struct collision_result const *collision)
{
	return advanced_decals_mode() == _decal_projection_advanced &&
		collision->type == _collision_result_object &&
		biped_decal_receiver_visible(biped_decal_object(collision->object_index));
}

void advanced_biped_forget_impact(long effect_index)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	if (effect_index != NONE && VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS))
		impacts[index].effect_index = NONE;
}

boolean advanced_biped_record_impact(long effect_index, struct collision_result const *collision)
{
	long index = DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index);
	struct biped_decal_impact *impact;
	struct object_datum *object;
	real_matrix4x3 const *matrix;

	if (effect_index == NONE || !VALID_INDEX(index, HALO_PORT_MAXIMUM_EFFECTS) ||
		!advanced_biped_collision_receiver(collision)) return FALSE;
	object = biped_decal_object(collision->object_index);
	if (!object || !VALID_INDEX(collision->node_index, biped_node_count(object))) return FALSE;
	matrix = object_get_node_matrices(collision->object_index);
	if (!matrix) return FALSE;
	matrix += collision->node_index;
	if (!(matrix->scale > _real_epsilon && valid_real(matrix->scale))) return FALSE;
	impact = &impacts[index];
	impact->effect_index = effect_index;
	impact->object_index = collision->object_index;
	impact->definition_index = object->definition_index;
	impact->node_index = collision->node_index;
	impact->region_index = collision->region_index;
	impact->region_permutation = VALID_INDEX(impact->region_index, MAXIMUM_REGIONS_PER_OBJECT) ?
		object->object.region_permutations[impact->region_index] : 0;
	matrix4x3_inverse_transform_point(matrix, &collision->point, &impact->point);
	matrix4x3_inverse_transform_normal(matrix, &collision->plane.n, &impact->normal);
	return TRUE;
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
	if (!biped_decal_receiver_visible(object) || object->definition_index != impact->definition_index ||
		!VALID_INDEX(node_index, biped_node_count(object)) ||
		(VALID_INDEX(impact->region_index, MAXIMUM_REGIONS_PER_OBJECT) &&
			object->object.region_permutations[impact->region_index] != impact->region_permutation))
		return FALSE;
	matrix = object_get_node_matrices(object_index);
	if (!matrix) return FALSE;
	matrix += node_index;
	if (!(matrix->scale > _real_epsilon && valid_real(matrix->scale))) return FALSE;
	memset(&collision, 0, sizeof(collision));
	collision.type = _collision_result_object;
	collision.object_index = object_index;
	collision.node_index = node_index;
	collision.region_index = impact->region_index;
	matrix4x3_transform_point(matrix, &impact->point, &collision.point);
	matrix4x3_transform_normal(matrix, &impact->normal, &collision.plane.n);
	collision.plane.d = collision.point.x * collision.plane.n.i + collision.point.y * collision.plane.n.j + collision.point.z * collision.plane.n.k;
	if (!(dot_product3d(&collision.plane.n, velocity) < 0.f)) return FALSE;
	/* The effect's own directional projection may still put a decal on the
	world, but an inward object mark must never fall back to its collision hull. */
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
	if (!nodes) return FALSE;
	for (i = 0; i < model->nodes.count; i++)
	{
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, i, struct model_node);
		matrix4x3_multiply(&nodes[i], &node->runtime_default_inverse_matrix, &relative[i]);
	}
	return TRUE;
}

static void posed_triangle(struct object_mesh const *mesh, real_point3d const *vertices, long index, real_point3d points[3])
{
	short i;
	for (i = 0; i < 3; i++) points[i] = vertices[mesh->triangles[index][i]];
}

static boolean biped_pose_mesh(struct object_mesh const *mesh, real_matrix4x3 const *relative, real_point3d *vertices)
{
	long i;
	for (i = 0; i < mesh->vertex_count; i++)
	{
		struct object_mesh_vertex const *vertex = &mesh->vertices[i];
		if (!advanced_decal_skin_point(&vertex->position, vertex->nodes, mesh->decal_weights[i],
			relative, mesh->node_count, &vertices[i])) return FALSE;
	}
	return TRUE;
}

boolean advanced_biped_prepare(struct collision_result const *collision, real_vector3d const *velocity,
	struct collision_result *mesh_collision)
{
	struct object_datum const *object;
	struct model const *model;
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
	if (!biped_relative_matrices(collision->object_index, object, model, prepared_relative)) goto no_mesh;
	if (!posed_vertices) posed_vertices = malloc(sizeof(*posed_vertices) * OBJECT_MESH_MAXIMUM_VERTICES);
	if (!candidates) candidates = malloc(sizeof(*candidates) * BIPED_DECAL_CANDIDATES);
	if (!posed_vertices || !candidates) goto no_mesh;
	if (!biped_pose_mesh(prepared_mesh, prepared_relative, posed_vertices)) goto no_mesh;
	/* The collision point is a hint. Larger scenery and vehicles can have
	a wider gap between the collision hull and the drawn surface, but
	never search an unbounded ray or another object. */
	reach = PIN(object->object.bounding_sphere_radius * .45f, .06f,
		object->object.type == _object_type_biped ? .4f : 2.f);
	nearest = reach;
	for (i = 0; i < prepared_mesh->triangle_count; i++)
	{
		real_point3d points[3];
		real_vector3d normal;
		real distance;
		posed_triangle(prepared_mesh, posed_vertices, i, points);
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

/* A seam may split an edge into two or more shorter edges, or duplicate
vertices with tiny rounding differences. Accept only oppositely directed
edges that overlap by a positive length and lie on the same narrow line. */
static boolean biped_edges_overlap(real_point3d const *a, real_point3d const *b,
	real_point3d const *c, real_point3d const *d)
{
	real_vector3d ab, cd, ac, ad, cross;
	real squared, t0, t1, low, high, overlap;
	real const tolerance_squared = .00000025f; /* .0005 world units */
	vector_from_points3d(a, b, &ab);
	vector_from_points3d(c, d, &cd);
	squared = magnitude_squared3d(&ab);
	if (!(squared > .00000001f && magnitude_squared3d(&cd) > .00000001f &&
		dot_product3d(&ab, &cd) < 0.f)) return FALSE;
	vector_from_points3d(a, c, &ac);
	vector_from_points3d(a, d, &ad);
	cross_product3d(&ab, &ac, &cross);
	if (magnitude_squared3d(&cross) > tolerance_squared * squared) return FALSE;
	cross_product3d(&ab, &ad, &cross);
	if (magnitude_squared3d(&cross) > tolerance_squared * squared) return FALSE;
	t0 = dot_product3d(&ab, &ac) / squared;
	t1 = dot_product3d(&ab, &ad) / squared;
	low = MAX(MIN(t0, t1), 0.f);
	high = MIN(MAX(t0, t1), 1.f);
	overlap = high - low;
	return overlap > 0.f && overlap * overlap * squared > .00000001f;
}

/* Preserve exact topology, then recognize split seams in both the bind and
posed meshes. A hand merely touching the torso cannot join its decal. */
static boolean biped_triangles_share_edge(struct object_mesh const *mesh, real_point3d const *vertices,
	long first, long second)
{
	short a, b, matches = 0;
	for (a = 0; a < 3; a++)
	{
		unsigned short x = mesh->triangles[first][a];
		for (b = 0; b < 3; b++)
		{
			unsigned short y = mesh->triangles[second][b];
			if (x == y || (distance_squared3d(&vertices[x], &vertices[y]) < .00000001f &&
				distance_squared3d(&mesh->vertices[x].position, &mesh->vertices[y].position) < .00000001f))
			{
				matches++;
				break;
			}
		}
	}
	if (matches >= 2) return TRUE;
	for (a = 0; a < 3; a++)
	{
		unsigned short x0 = mesh->triangles[first][a], x1 = mesh->triangles[first][(a + 1) % 3];
		for (b = 0; b < 3; b++)
		{
			unsigned short y0 = mesh->triangles[second][b], y1 = mesh->triangles[second][(b + 1) % 3];
			if (biped_edges_overlap(&mesh->vertices[x0].position, &mesh->vertices[x1].position,
				&mesh->vertices[y0].position, &mesh->vertices[y1].position) &&
				biped_edges_overlap(&vertices[x0], &vertices[x1], &vertices[y0], &vertices[y1])) return TRUE;
		}
	}
	return FALSE;
}

/* Levels can share one geometry while changing another. Keep a single
projection for each region/geometry, not a duplicate for every level. */
static boolean biped_decal_geometry_projected(struct object_mesh_triangle_source const *source, short existing)
{
	short i;
	for (i = 0; i < existing; i++)
	{
		struct object_mesh_triangle_source const *previous = &projected_triangles[i].source;
		if (previous->region_index == source->region_index && previous->permutation_index == source->permutation_index &&
			previous->geometry_index == source->geometry_index) return TRUE;
	}
	return FALSE;
}

enum { BIPED_DECAL_CLIP_TOO_COMPLEX = -1 };

/* Clip one connected surface. An alternate that would exceed the record's
remaining capacity is omitted as a whole rather than leaving a partial mark. */
static short biped_decal_collect(struct object_mesh const *mesh, real_point3d const *vertices,
	long hit_triangle, real_matrix4x3 const *basis, real_rectangle2d const *extent,
	real_rectangle2d const *sprite_bounds, real radius, short existing)
{
	long i;
	short count = 0, connected = 0, seed = NONE, append = 0, read = 0;
	short queue[BIPED_DECAL_CANDIDATES];
	real depth = PIN(radius * .75f, .006f, .15f);

	for (i = 0; i < mesh->triangle_count; i++)
	{
		real_point3d points[3];
		real_vector3d normal;
		struct advanced_decal_clip_vertex polygon[ADVANCED_DECAL_POLYGON_VERTICES];
		short clipped;
		posed_triangle(mesh, vertices, i, points);
		if (!advanced_decal_face_normal(points, &normal) || dot_product3d(&normal, &basis->up) < .25f) continue;
		clipped = advanced_decal_clip_triangle(points, basis, extent, depth, polygon);
		if (clipped < 3) continue;
		if (count >= BIPED_DECAL_CANDIDATES) return BIPED_DECAL_CLIP_TOO_COMPLEX;
		candidates[count].triangle_index = i;
		candidates[count].connected = FALSE;
		candidates[count].count = clipped;
		memcpy(candidates[count].polygon, polygon, clipped * sizeof(*polygon));
		if (i == hit_triangle) seed = count;
		count++;
	}
	if (seed == NONE) return 0;
	candidates[seed].connected = TRUE;
	queue[connected++] = seed;
	/* Visit each connected candidate only once, even on a long chain of
	split edges. The original triangle order is retained when storing. */
	while (read < connected)
	{
		short a = queue[read++], b;
		for (b = 0; b < count; b++) if (!candidates[b].connected &&
			biped_triangles_share_edge(mesh, vertices, candidates[a].triangle_index, candidates[b].triangle_index))
		{
			if (connected >= BIPED_DECAL_MAX_TRIANGLES) return BIPED_DECAL_CLIP_TOO_COMPLEX;
			candidates[b].connected = TRUE;
			queue[connected++] = b;
		}
	}
	for (i = 0; i < count; i++)
		if (candidates[i].connected && !biped_decal_geometry_projected(&mesh->sources[candidates[i].triangle_index], existing))
			append++;
	if (append > BIPED_DECAL_MAX_TRIANGLES - existing) return BIPED_DECAL_CLIP_TOO_COMPLEX;
	append = 0;
	for (i = 0; i < count; i++) if (candidates[i].connected)
	{
		long triangle = candidates[i].triangle_index;
		struct biped_decal_triangle *out;
		short j;
		if (biped_decal_geometry_projected(&mesh->sources[triangle], existing)) continue;
		out = &projected_triangles[existing + append++];
		memset(out, 0, sizeof(*out));
		out->source = mesh->sources[triangle];
		out->count = candidates[i].count;
		for (j = 0; j < 3; j++)
		{
			unsigned short vertex = mesh->triangles[triangle][j];
			struct object_mesh_vertex const *in = &mesh->vertices[vertex];
			out->vertices[j].position = in->position;
			out->vertices[j].nodes[0] = in->nodes[0];
			out->vertices[j].nodes[1] = in->nodes[1];
			out->vertices[j].weight = mesh->decal_weights[vertex];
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
	return append;
}

/* Find the corresponding surface in a lower LOD, in the same region and
close to the original rendered hit. Offset the clip volume only along its
normal so its orientation and texture coordinates remain consistent. */
static long biped_decal_lod_seed(struct object_mesh const *mesh, real_point3d const *vertices,
	short region, real_matrix4x3 const *basis, real radius, real_matrix4x3 *lod_basis)
{
	real_vector3d direction;
	real reach = PIN(radius * 2.f, .025f, .1f), nearest = reach, best_distance = 0.f;
	long i, best = NONE;
	scale_vector3d(&basis->up, -1.f, &direction);
	for (i = 0; i < mesh->triangle_count; i++)
	{
		real_point3d points[3];
		real_vector3d normal;
		real distance, absolute;
		if (mesh->sources[i].region_index != region) continue;
		posed_triangle(mesh, vertices, i, points);
		if (!advanced_decal_ray_triangle(points, &basis->position, &direction, reach, &distance, &normal) ||
			dot_product3d(&normal, &basis->up) < .25f) continue;
		absolute = distance < 0.f ? -distance : distance;
		if (best == NONE || absolute < nearest)
		{
			best = i;
			nearest = absolute;
			best_distance = distance;
		}
	}
	if (best != NONE)
	{
		*lod_basis = *basis;
		point_from_line3d(&basis->position, &direction, best_distance, &lod_basis->position);
	}
	return best;
}

boolean advanced_biped_store(struct advanced_biped_decal_style const *style, real_matrix4x3 const *basis,
	real_rectangle2d const *extent, real_rectangle2d const *sprite_bounds, real radius)
{
	short count, level, region;
	struct biped_decal *mark;
	int index;
	if (!prepared_mesh || !(radius > 0.f && valid_real(radius)) ||
		!valid_real(sprite_bounds->x0) || !valid_real(sprite_bounds->x1) ||
		!valid_real(sprite_bounds->y0) || !valid_real(sprite_bounds->y1) ||
		!valid_real(extent->x0) || !valid_real(extent->x1) || !valid_real(extent->y0) || !valid_real(extent->y1)) goto no_hit;

	count = biped_decal_collect(prepared_mesh, posed_vertices, prepared_triangle, basis, extent, sprite_bounds, radius, 0);
	if (count == BIPED_DECAL_CLIP_TOO_COMPLEX) goto too_complex;
	if (!count) goto no_hit;
	region = prepared_mesh->sources[prepared_triangle].region_index;
	for (level = OBJECT_MESH_DETAIL_LEVELS - 2; level >= 0 && count < BIPED_DECAL_MAX_TRIANGLES; level--)
	{
		struct object_mesh const *mesh = object_mesh_get_for_decals_lod(prepared_object, level);
		real_matrix4x3 lod_basis;
		long seed;
		short added;
		if (!mesh || mesh->model_index != prepared_mesh->model_index || mesh->node_count != prepared_mesh->node_count) continue;
		if (!lod_posed_vertices) lod_posed_vertices = malloc(sizeof(*lod_posed_vertices) * OBJECT_MESH_MAXIMUM_VERTICES);
		if (!lod_posed_vertices || !biped_pose_mesh(mesh, prepared_relative, lod_posed_vertices)) continue;
		seed = biped_decal_lod_seed(mesh, lod_posed_vertices, region, basis, radius, &lod_basis);
		if (seed == NONE) continue;
		added = biped_decal_collect(mesh, lod_posed_vertices, seed, &lod_basis, extent, sprite_bounds, radius, count);
		if (added > 0) count += added;
	}
	/* One logical mark, one lifetime, one budget charge for all of its
	different geometries. The depth pass selects its visible triangles. */
	index = advanced_decals_allocate(prepared_object, sizeof(*mark) + (count - 1) * sizeof(mark->triangles[0]));
	if (index == ADVANCED_DECAL_NONE) return FALSE;
	mark = advanced_decals_get(index)->data;
	mark->style = *style;
	mark->definition_index = prepared_definition;
	mark->model_index = prepared_mesh->model_index;
	mark->triangle_count = count;
	memcpy(mark->triangles, projected_triangles, count * sizeof(mark->triangles[0]));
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
	struct object_datum const *object;
	long slot;
	if (!advanced_decals_statistics()->count || !vertices || !triangles || !vertices->hardware_format ||
		!triangles->hardware_format || !matrices || node_count <= 0 || node_count > OBJECT_MESH_MAXIMUM_NODES) return;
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
	object = biped_decal_object(object_index);
	if (!biped_decal_receiver_visible(object)) return;
	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		struct unit_datum const *unit = unit_try_and_get(object_index);
		if (!unit || unit->unit.active_camouflage > 0.f) return;
	}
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

void advanced_biped_invalidate_view(void)
{
	depth_scene = NONE;
	depth_pose_count = 0;
}

void advanced_biped_reset(void)
{
	memset(impacts, 0, sizeof(impacts));
	advanced_biped_invalidate_view();
	depth_pose_capacity = 0;
	if (depth_poses) free(depth_poses);
	depth_poses = NULL;
	prepared_mesh = NULL;
	if (posed_vertices) free(posed_vertices);
	posed_vertices = NULL;
	if (lod_posed_vertices) free(lod_posed_vertices);
	lod_posed_vertices = NULL;
	if (candidates) free(candidates);
	candidates = NULL;
	object_mesh_release_decal_mesh();
}
