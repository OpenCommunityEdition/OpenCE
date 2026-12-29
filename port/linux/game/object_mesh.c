/*
OBJECT_MESH.C

An object's drawn surface (object_mesh.h), which first_person_legs.c finds
the waist's rim in: the triangles of its model's most detailed geometry, in
the permutation of each region the object shows, read from the vertex and
index buffers the game draws them from (as powerup_render_bounds.c reads
them), with each vertex's nodes and weight. Opaque parts only (no glass, no
effects), and none the game doesn't draw (stripped parts). The last mesh
read is kept, in memory taken the first time one is (none, unless an effect
asks: about 400 KB).
*/

#include "cseries.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "objects/object_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_model_types.h"
#include "rasterizer/xbox/rasterizer_xbox_models.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_files.h"

#include "model_geometry_types.h"
#include "object_mesh.h"

#include <xtl.h>
#include <stdlib.h>
#include <string.h>

/* ---------- globals */

/* the mesh kept (its vertices and triangles NULL until one is asked for) */
static struct object_mesh object_mesh_kept = { NONE };
static struct object_mesh decal_mesh_kept = { NONE };
static byte decal_mesh_permutations[MAXIMUM_REGIONS_PER_OBJECT];
static struct object_mesh decal_lod_meshes[OBJECT_MESH_DETAIL_LEVELS - 1];
static byte decal_lod_permutations[OBJECT_MESH_DETAIL_LEVELS - 1][MAXIMUM_REGIONS_PER_OBJECT];

/* the same palettes the model renderer uses for converted CE/MCC geometry */
extern short custom_edition_part_palette(struct vertex_buffer const *, byte const **);
extern short mcc_cache_part_palette(void const *, byte const **);

/* ---------- private code */

/* (a key for the model and the permutations it shows) */
static long object_mesh_key(
	long model_index,
	byte const *permutations)
{
	unsigned long key = (unsigned long)model_index * 2654435761ul;
	short index;

	for (index = 0; index < MAXIMUM_REGIONS_PER_OBJECT; index++)
		key = (key ^ permutations[index]) * 16777619ul;
	key &= 0x7fffffff;
	return key == (unsigned long)NONE ? 0 : (long)key;
}

/* The waist reader keeps its original eligibility rules. Only the strict
   decal reader needs to exclude non-depth-writing and cutout materials. */
static boolean object_mesh_shader_eligible(struct shader const *shader, boolean strict)
{
	return shader && shader_type_is_valid_for_model(shader->base.type) &&
		!shader_type_is_transparent(shader->base.type) &&
		(!strict || rasterizer_model_advanced_decal_receiver(shader));
}

/* a part's triangles and vertices onto the mesh; FALSE when it can't be read
(the mesh is then not used) */
static boolean object_mesh_add_part(
	struct object_mesh *mesh,
	struct model const *model,
	struct model_geometry_part const *part,
	struct object_mesh_triangle_source const *source)
{
	struct vertex_buffer const *vertex_buffer = &part->vertex_buffer;
	struct triangle_buffer const *triangle_buffer = &part->triangle_buffer;
	byte *vertices = NULL;
	BYTE *indices = NULL;
	long stride;
	long first_vertex = mesh->vertex_count;
	long index_count;
	long index;
	boolean strict = mesh->sources != NULL;
	byte const *palette = NULL, *mcc_palette = NULL;
	short palette_count = 0, mcc_count;
	boolean success = TRUE;

	/* (only what the game draws, opaque) */
	if (TEST_FLAG(part->flags, _model_geometry_part_stripped_bit))
		return TRUE;
	if (VALID_INDEX(part->shader_index, model->shaders.count))
	{
		struct model_shader_reference const *reference = TAG_BLOCK_GET_ELEMENT(
			&model->shaders, part->shader_index, struct model_shader_reference);
		struct shader *shader = reference->shader.index != NONE && reference->shader.index != 0 ?
			shader_definition_get(reference->shader.index) : NULL;

		if (!object_mesh_shader_eligible(shader, strict))
			return TRUE;
	}
	else
		return TRUE;
	if (vertex_buffer->count <= 0 || triangle_buffer->count <= 0)
		return TRUE;
	if (!vertex_buffer->hardware_format || !triangle_buffer->hardware_format)
		return !strict;
	if (strict)
	{
		palette_count = custom_edition_part_palette(vertex_buffer, &palette);
		mcc_count = mcc_cache_part_palette(vertex_buffer, &mcc_palette);
		if (mcc_count) { palette_count = mcc_count; palette = mcc_palette; }
		if (palette_count < 0 || palette_count > OBJECT_MESH_MAXIMUM_NODES ||
			(palette_count && !palette) ||
			(TEST_FLAG(part->flags, _model_geometry_part_local_nodes_bit) && !palette_count))
			return FALSE;
		if (vertex_buffer->count > 65535 || triangle_buffer->count > 65535)
			return FALSE;
	}
	if (vertex_buffer->type == _rasterizer_vertex_type_model_compressed)
		stride = sizeof(struct model_vertex_compressed);
	else if (vertex_buffer->type == _rasterizer_vertex_type_model_uncompressed)
		stride = sizeof(struct model_vertex_uncompressed);
	else
		return !strict;
	if (triangle_buffer->type == 1)
		index_count = triangle_buffer->count + 2; /* a strip */
	else if (triangle_buffer->type == 0)
		index_count = triangle_buffer->count * 3; /* a list */
	else
		return !strict;
	if (mesh->vertex_count + vertex_buffer->count > OBJECT_MESH_MAXIMUM_VERTICES)
		return FALSE;

	IDirect3DVertexBuffer8_Lock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format, 0, 0, &vertices, D3DLOCK_READONLY);
	IDirect3DIndexBuffer8_Lock((IDirect3DIndexBuffer8 *)triangle_buffer->hardware_format, 0, 0, &indices, D3DLOCK_READONLY);
	if (!vertices || !indices)
	{
		if (vertices)
			IDirect3DVertexBuffer8_Unlock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format);
		if (indices)
			IDirect3DIndexBuffer8_Unlock((IDirect3DIndexBuffer8 *)triangle_buffer->hardware_format);
		return !strict;
	}

	/* its vertices, with their nodes */
	for (index = 0; index < vertex_buffer->count; index++)
	{
		struct object_mesh_vertex *out = &mesh->vertices[mesh->vertex_count + index];
		long node0;
		long node1;
		real weight;

		if (vertex_buffer->type == _rasterizer_vertex_type_model_compressed)
		{
			struct model_vertex_compressed const *in = (struct model_vertex_compressed const *)(vertices + index * stride);

			out->position = in->position;
			node0 = in->nodes[0] / 3;
			node1 = in->nodes[1] / 3;
			weight = (real)in->node_weight * (1.f / 32767.f);
			if (strict && ((weight > 0.f && in->nodes[0] % 3) ||
				(weight < 1.f && in->nodes[1] % 3)))
			{
				success = FALSE;
				goto done;
			}
		}
		else
		{
			struct model_vertex_uncompressed const *in = (struct model_vertex_uncompressed const *)(vertices + index * stride);

			out->position = in->position;
			node0 = in->nodes[0];
			node1 = in->nodes[1];
			weight = in->node_weights[0];
			if (strict && (!valid_real(in->node_weights[1]) ||
				in->node_weights[1] < 0.f || in->node_weights[1] > 1.f ||
				(weight + in->node_weights[1] < .998f || weight + in->node_weights[1] > 1.002f)))
			{
				success = FALSE;
				goto done;
			}
		}
		/* (a part with its own node map, which this build's part doesn't
		carry: held to the node its middle is on; a tree's trunk, a rock) */
		if (strict)
		{
			if (!valid_real(weight) || weight < 0.f || weight > 1.f ||
				!valid_real(out->position.x) || !valid_real(out->position.y) || !valid_real(out->position.z))
			{
				success = FALSE;
				goto done;
			}
			if (weight == 0.f) node0 = 0;
			else if (palette_count)
			{
				if (!VALID_INDEX(node0, palette_count)) { success = FALSE; goto done; }
				node0 = palette[node0];
			}
			if (weight == 1.f) node1 = 0;
			else if (palette_count)
			{
				if (!VALID_INDEX(node1, palette_count)) { success = FALSE; goto done; }
				node1 = palette[node1];
			}
			if (!VALID_INDEX(node0, mesh->node_count) || !VALID_INDEX(node1, mesh->node_count))
			{
				success = FALSE;
				goto done;
			}
			mesh->decal_weights[mesh->vertex_count + index] = weight;
			out->nodes[0] = (byte)node0;
			out->nodes[1] = (byte)node1;
			out->weight = (short)(weight * 32767.f);
			continue;
		}
		if (TEST_FLAG(part->flags, _model_geometry_part_local_nodes_bit))
		{
			node0 = node1 = VALID_INDEX(part->centroid_primary_node_index, mesh->node_count) ?
				part->centroid_primary_node_index : 0;
			weight = 1.f;
		}
		if (!VALID_INDEX(node0, mesh->node_count))
			node0 = 0;
		if (!VALID_INDEX(node1, mesh->node_count))
		{
			node1 = node0;
			weight = 1.f;
		}
		if (!valid_real(out->position.x) || !valid_real(out->position.y) || !valid_real(out->position.z))
			out->position.x = out->position.y = out->position.z = 0.f;
		out->nodes[0] = (byte)node0;
		out->nodes[1] = (byte)node1;
		out->weight = (short)(PIN(valid_real(weight) ? weight : 1.f, 0.f, 1.f) * 32767.f);
	}
	mesh->vertex_count += vertex_buffer->count;

	/* its triangles: a strip's every one (turning, its degenerate ones left
	out), or a list's */
	{
		unsigned short const *list = (unsigned short const *)indices;

		for (index = 0; index + 2 < index_count;
			index += (triangle_buffer->type == 1) ? 1 : 3)
		{
			unsigned short a = list[index];
			unsigned short b = list[index + 1];
			unsigned short c = list[index + 2];
			unsigned short *out;

			if (mesh->triangle_count >= OBJECT_MESH_MAXIMUM_TRIANGLES)
			{
				success = !strict;
				goto done;
			}
			if (a >= vertex_buffer->count || b >= vertex_buffer->count || c >= vertex_buffer->count)
			{
				if (strict) { success = FALSE; goto done; }
				continue;
			}
			if (a == b || b == c || a == c)
				continue;
			out = mesh->triangles[mesh->triangle_count];
			/* (a strip's odd triangles turn the other way) */
			if (triangle_buffer->type == 1 && (index & 1))
			{
				unsigned short swap = b;

				b = c;
				c = swap;
			}
			out[0] = (unsigned short)(first_vertex + a);
			out[1] = (unsigned short)(first_vertex + b);
			out[2] = (unsigned short)(first_vertex + c);
			if (strict) mesh->sources[mesh->triangle_count] = *source;
			mesh->triangle_count++;
		}
	}

done:
	IDirect3DVertexBuffer8_Unlock((IDirect3DVertexBuffer8 *)vertex_buffer->hardware_format);
	IDirect3DIndexBuffer8_Unlock((IDirect3DIndexBuffer8 *)triangle_buffer->hardware_format);
	return success;
}

/* As with the renderer's native detail rules, a missing level may
reuse a lower one. Stock rendering still gates whether that part draws. */
static short object_mesh_geometry_index(struct model const *model,
	struct model_region_permutation const *permutation, short level)
{
	for (; level >= 0; level--)
	{
		short geometry_index = permutation->geometry_indices[level];
		if (VALID_INDEX(geometry_index, model->geometries.count))
			return geometry_index;
	}
	return NONE;
}

/* A repeated LOD needs no new projection or geometry cache. */
static boolean object_mesh_lod_differs(struct model const *model, byte const *permutations, short level)
{
	short region_index;
	if (!model || !model->regions.address || !VALID_INDEX(level, OBJECT_MESH_DETAIL_LEVELS - 1))
		return FALSE;
	for (region_index = 0; region_index < MIN(model->regions.count, MAXIMUM_REGIONS_PER_OBJECT); region_index++)
	{
		struct model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, struct model_region);
		short permutation_index = permutations[region_index];
		struct model_region_permutation const *permutation;
		if (!VALID_INDEX(permutation_index, region->permutations.count) || !region->permutations.address)
			continue;
		permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation);
		if (object_mesh_geometry_index(model, permutation, level) !=
			object_mesh_geometry_index(model, permutation, level + 1)) return TRUE;
	}
	return FALSE;
}

static boolean object_mesh_build(
	struct object_mesh *mesh,
	long model_index,
	byte const *permutations, short level)
{
	struct model *model = model_definition_get(model_index);
	short region_index;
	short node_index;

	mesh->model_index = model_index;
	mesh->vertex_count = 0;
	mesh->triangle_count = 0;
	if (!model || !model->nodes.address || model->nodes.count <= 0 || !model->regions.address ||
		model->geometries.count <= 0 || !model->geometries.address)
	{
		return FALSE;
	}
	if (mesh->sources && model->nodes.count > OBJECT_MESH_MAXIMUM_NODES)
		return FALSE;
	mesh->node_count = (short)MIN(model->nodes.count, OBJECT_MESH_MAXIMUM_NODES);
	for (node_index = 0; node_index < mesh->node_count; node_index++)
	{
		struct model_node const *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

		mesh->inverse[node_index] = node->runtime_default_inverse_matrix;
	}
	for (region_index = 0; region_index < MIN(model->regions.count, MAXIMUM_REGIONS_PER_OBJECT); region_index++)
	{
		struct model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, struct model_region);
		short permutation_index = permutations[region_index];
		struct model_region_permutation const *permutation;
		short geometry_index;

		if (!VALID_INDEX(permutation_index, region->permutations.count) || !region->permutations.address)
			continue;
		permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation);
		geometry_index = object_mesh_geometry_index(model, permutation, level);
		if (!VALID_INDEX(geometry_index, model->geometries.count))
			continue;
		{
			struct model_geometry const *geometry = TAG_BLOCK_GET_ELEMENT(
				&model->geometries, geometry_index, struct model_geometry);
			long part_index;

			if (geometry->parts.count <= 0 || geometry->parts.count > MAXIMUM_PARTS_PER_MODEL_GEOMETRY || !geometry->parts.address)
				continue;
			for (part_index = 0; part_index < geometry->parts.count; part_index++)
			{
				struct model_geometry_part const *part = TAG_BLOCK_GET_ELEMENT(
					&geometry->parts, part_index, struct model_geometry_part);

				struct object_mesh_triangle_source source;

				source.region_index = region_index;
				source.permutation_index = permutation_index;
				source.geometry_index = geometry_index;
				source.part_index = (short)part_index;
				/* a partial mesh can hide the waist but must not receive a decal
				through a missing opaque surface */
				if (!object_mesh_add_part(mesh, model, part, &source))
					return !mesh->sources && mesh->triangle_count > 0;
			}
		}
	}
	return mesh->triangle_count > 0;
}

/* ---------- public code */

void object_mesh_reset(
	void)
{
	short level;
	object_mesh_kept.key = NONE;
	decal_mesh_kept.key = NONE;
	for (level = 0; level < OBJECT_MESH_DETAIL_LEVELS - 1; level++)
		decal_lod_meshes[level].key = NONE;
}

struct object_mesh const *object_mesh_get(
	long object_index)
{
	struct object_datum *object = object_try_and_get(object_index);
	struct object_definition *definition;
	struct object_mesh *mesh = &object_mesh_kept;
	long model_index;
	long key;

	if (!object)
		return NULL;
	definition = object_definition_get(object->definition_index);
	model_index = definition ? definition->object.model.index : NONE;
	if (model_index == NONE)
		return NULL;
	key = object_mesh_key(model_index, object->object.region_permutations);
	if (mesh->key == key && mesh->model_index == model_index)
		return mesh->triangle_count > 0 ? mesh : NULL;
	if (!mesh->vertices)
	{
		mesh->vertices = malloc(sizeof(*mesh->vertices) * OBJECT_MESH_MAXIMUM_VERTICES);
		mesh->triangles = malloc(sizeof(*mesh->triangles) * OBJECT_MESH_MAXIMUM_TRIANGLES);
		if (!mesh->vertices || !mesh->triangles)
		{
			if (mesh->vertices) free(mesh->vertices);
			if (mesh->triangles) free(mesh->triangles);
			mesh->vertices = NULL;
			mesh->triangles = NULL;
			return NULL;
		}
	}
	mesh->key = key;
	/* (remembered when it has none, too) */
	if (!object_mesh_build(mesh, model_index, object->object.region_permutations, OBJECT_MESH_DETAIL_LEVELS - 1))
		mesh->triangle_count = 0;
	return mesh->triangle_count > 0 ? mesh : NULL;
}

static void object_mesh_release_strict(struct object_mesh *mesh)
{
	/* (debug_free rejects NULL, including caches never allocated) */
	if (mesh->vertices) free(mesh->vertices);
	if (mesh->triangles) free(mesh->triangles);
	if (mesh->sources) free(mesh->sources);
	if (mesh->decal_weights) free(mesh->decal_weights);
	memset(mesh, 0, sizeof(*mesh));
	mesh->key = NONE;
}

void object_mesh_release_decal_mesh(void)
{
	short level;
	object_mesh_release_strict(&decal_mesh_kept);
	for (level = 0; level < OBJECT_MESH_DETAIL_LEVELS - 1; level++)
		object_mesh_release_strict(&decal_lod_meshes[level]);
}

static struct object_mesh const *object_mesh_get_strict(long object_index, short level,
	struct object_mesh *mesh, byte *permutations)
{
	struct object_datum *object = object_try_and_get(object_index);
	struct object_definition *definition;
	long model_index, key;

	if (!object) return NULL;
	definition = object_definition_get(object->definition_index);
	model_index = definition ? definition->object.model.index : NONE;
	if (model_index == NONE) return NULL;
	key = object_mesh_key(model_index, object->object.region_permutations);
	if (mesh->vertices && mesh->key == key && mesh->model_index == model_index &&
		!memcmp(permutations, object->object.region_permutations, MAXIMUM_REGIONS_PER_OBJECT))
		return mesh->triangle_count ? mesh : NULL;
	if (level < OBJECT_MESH_DETAIL_LEVELS - 1 &&
		!object_mesh_lod_differs(model_definition_get(model_index), object->object.region_permutations, level))
		return NULL;
	if (!mesh->vertices)
	{
		mesh->vertices = malloc(sizeof(*mesh->vertices) * OBJECT_MESH_MAXIMUM_VERTICES);
		mesh->triangles = malloc(sizeof(*mesh->triangles) * OBJECT_MESH_MAXIMUM_TRIANGLES);
		mesh->sources = malloc(sizeof(*mesh->sources) * OBJECT_MESH_MAXIMUM_TRIANGLES);
		mesh->decal_weights = malloc(sizeof(*mesh->decal_weights) * OBJECT_MESH_MAXIMUM_VERTICES);
		if (!mesh->vertices || !mesh->triangles || !mesh->sources || !mesh->decal_weights)
		{
			object_mesh_release_strict(mesh);
			return NULL;
		}
	}
	mesh->key = key;
	memcpy(permutations, object->object.region_permutations, MAXIMUM_REGIONS_PER_OBJECT);
	if (!object_mesh_build(mesh, model_index, permutations, level))
	{
		mesh->key = NONE; /* buffers can become ready after an initial request */
		mesh->triangle_count = 0;
	}
	return mesh->triangle_count ? mesh : NULL;
}

struct object_mesh const *object_mesh_get_for_decals(long object_index)
{
	return object_mesh_get_strict(object_index, OBJECT_MESH_DETAIL_LEVELS - 1,
		&decal_mesh_kept, decal_mesh_permutations);
}

struct object_mesh const *object_mesh_get_for_decals_lod(long object_index, short level)
{
	if (!VALID_INDEX(level, OBJECT_MESH_DETAIL_LEVELS - 1)) return NULL;
	return object_mesh_get_strict(object_index, level, &decal_lod_meshes[level], decal_lod_permutations[level]);
}
