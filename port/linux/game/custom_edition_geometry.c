/*
CUSTOM_EDITION_GEOMETRY.C

The model and structure BSP geometry of Halo Custom Edition maps, made into
the geometry this build draws (custom_edition_cache.h).

Custom Edition keeps geometry as Halo PC draws it. A model's parts hold no
vertices: their strips and uncompressed vertices lie in the map's model data,
which no tag holds, and when a model's parts have local nodes, each vertex
names its nodes through a table of its part's. A structure BSP's materials
hold uncompressed environment and lightmap vertices. This build draws
compressed vertices only, from Direct3D buffers that Xbox caches carry ready
made, so every part and material has its vertices compressed by the game's
own rasterizer_geometry_compress_vertices and its buffers made by the game's
own rasterizer_vertex_buffer_new and rasterizer_triangle_buffer_new. The
strips need no change. Against the Xbox maps of build 2276, whose models have
this build's layout, the models the two versions of Blood Gulch share have
the same strips and positions, and their compressed texture coordinates,
node indices and node weights are what the compressor makes of the Custom
Edition vertices (docs/custom_edition_caches.md).
*/

/* ---------- headers */

#include "cseries.h"
#include "cseries/cseries_windows.h"
#include "errors.h"
#include "tag_files/tag_groups.h"
#include "models/model_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_model_types.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "cache_file_formats.h"
#include "custom_edition_cache.h"
#include "custom_edition_errors.h"
#include "model_strip.h"
#include "model_geometry_types.h"
#include "mods.h"
#include "map_loading.h"

#include <math.h>
#include <stdlib.h>
#include <xtl.h>

/* ---------- constants */

enum
{
	GBXMODEL_GROUP_TAG = 'mod2',
};

enum
{
	/* a gbxmodel's parts have node tables of their own (OpenSauce
	model_definitions.hpp, gbxmodel_definition::parts_have_local_nodes) */
	_gbxmodel_parts_have_local_nodes_bit = 1,
};

/* rasterizer_geometry_compress_vertices clamps normals and the like to
[-1, 1] and asserts the packed vector is within 0.01 of the original: a
component this far past 1 stays within that after the packing's rounding
(every vector of the maps examined is within 1.0001) */
#define MAXIMUM_COMPRESSIBLE_COMPONENT 1.005f

/* the most room a map's models, or a structure BSP, are given for their
compressed vertices and strip indices: several times what the largest maps
take (some 470000 model vertices, 15 MB), and far less than the 4 GB past
which the sizes would wrap. Parts and materials may name the same vertices,
each checked alone (cache_file_formats.c), so the file's size does not bound
what they add up to */
#define MAXIMUM_GEOMETRY_BYTES 0x8000000

/* ---------- structures */

/* The environment vertex of rasterizer_geometry.c is also the beginning
of an uncompressed model vertex, up to its skinning data. */
struct environment_vertex_uncompressed
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d binormal;
	real_vector3d tangent;
	real_point2d texcoord;
};

typedef char verify_environment_vertex_size[
	sizeof(struct environment_vertex_uncompressed) == offsetof(struct model_vertex_uncompressed, nodes) ? 1 : -1];

/* A model part as Custom Edition caches hold it (OpenSauce
model_definitions.hpp, gbxmodel_geometry_part). Where this build keeps its
buffers it keeps the kind, length and place of its strip and vertices in the
model data (cache_file_formats.c checked they lie within it), and after them
the table its vertices' node indices go through when the model's parts have
local nodes. */
struct custom_edition_model_part
{
	unsigned long flags;
	short shader_index;
	char previous_part_index;
	char next_part_index;
	short centroid_primary_node_index;
	short centroid_secondary_node_index;
	real centroid_primary_node_weight;
	real centroid_secondary_node_weight;
	real_point3d centroid;
	struct tag_block uncompressed_vertices;
	struct tag_block compressed_vertices;
	struct tag_block triangles;
	short strip_type;
	word pad1;
	long strip_triangle_count;
	unsigned long strip_offset;
	unsigned long unused1;
	short vertex_type;
	word pad2;
	long vertex_count;
	unsigned long unused2[2];
	unsigned long vertex_offset;
	byte pad3[3];
	byte local_node_count;
	byte local_node_indices[MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART];
	word pad4;
};

typedef char verify_custom_edition_model_part_size[
	sizeof(struct custom_edition_model_part) == 0x84 ? 1 : -1];
typedef char verify_custom_edition_model_part_vertex_offset[
	offsetof(struct custom_edition_model_part, vertex_offset) == 0x64 ? 1 : -1];
typedef char verify_structure_material_size[
	sizeof(struct structure_material) == 0x100 ? 1 : -1];

/* A part of a model with more nodes than the renderer skins at once
(RASTERIZER_MAXIMUM_NODES_PER_MODEL - 1): its vertices name the part's own
nodes, and before it is drawn the renderer is given those nodes' matrices
alone (rasterizer_model_part_skinning, by its vertex buffer). Custom Edition
models of so many nodes have local nodes, at most
MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART to a part. */
struct part_palette
{
	struct vertex_buffer const *vertex_buffer;
	byte node_count;
	byte nodes[MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART];
};

/* what the models of a map need, counted before any is converted */
struct model_geometry_totals
{
	long part_count;
	long vertex_count;
	long strip_index_count;
	long largest_part_vertex_count;
	/* the parts of models of more nodes than the renderer skins at once */
	long many_node_part_count;
	/* the room the parts' compressed vertices and strips take */
	unsigned long geometry_bytes;
};

struct custom_edition_geometry_globals
{
	/* the model parts that have buffers, and the compressed vertices and
	strips their buffers were made from */
	struct model_geometry_part **model_parts;
	long model_part_count;
	byte *model_geometry;
	boolean model_geometry_contiguous;
	/* the parts of the models of many nodes, in the order they were converted */
	struct part_palette *palettes;
	long palette_count;

	/* the structure BSP whose materials have buffers, and the compressed
	vertices those were made from */
	struct structure_bsp *structure_bsp;
	byte *structure_bsp_vertices;
	boolean structure_bsp_vertices_contiguous;
};

/* ---------- globals */

static struct custom_edition_geometry_globals custom_edition_geometry_globals;

/* ---------- private code */

static boolean vector_compressible(
	real_vector3d const *vector)
{
	/* a NaN fails every comparison */
	return fabs(vector->i) <= MAXIMUM_COMPRESSIBLE_COMPONENT &&
		fabs(vector->j) <= MAXIMUM_COMPRESSIBLE_COMPONENT &&
		fabs(vector->k) <= MAXIMUM_COMPRESSIBLE_COMPONENT;
}

static boolean tangent_frame_valid(
	struct environment_vertex_uncompressed const *vertex)
{
	return vector_compressible(&vertex->binormal) && vector_compressible(&vertex->tangent);
}

/* NONE for geometry that cannot supply its own tangent frames. */
static long invalid_tangent_count(
	byte const *vertices,
	long count,
	long stride)
{
	long index;
	long invalid = 0;

	for (index = 0; index < count; index++)
	{
		struct environment_vertex_uncompressed const *vertex = (void const *)(vertices + index * stride);

		if (!__builtin_isfinite(vertex->position.x) || !__builtin_isfinite(vertex->position.y) ||
			!__builtin_isfinite(vertex->position.z) || !vector_compressible(&vertex->normal) ||
			!__builtin_isfinite(vertex->texcoord.x) || !__builtin_isfinite(vertex->texcoord.y))
		{
			error(_error_silent, "custom edition: vertex %ld has invalid position, normal or texture coordinates",
				index);
			return NONE;
		}
		if (!tangent_frame_valid(vertex))
		{
			if (dot_product3d(&vertex->normal, &vertex->normal) <= 0.000001f)
			{
				error(_error_silent, "custom edition: vertex %ld's normal is too short to reconstruct its tangents",
					index);
				return NONE;
			}
			invalid++;
		}
	}
	return invalid;
}

/* Orthogonalize the triangle's texture derivatives against the smooth
vertex normal. Mirrored texture coordinates reverse the binormal. */
static boolean tangent_frame_make(
	struct environment_vertex_uncompressed *vertex,
	real_vector3d const *du,
	real_vector3d const *dv)
{
	real_vector3d normal = vertex->normal;
	real_vector3d tangent;
	real length;

	scale_vector3d(&normal, 1.f / sqrtf(dot_product3d(&normal, &normal)), &normal);
	if (du)
	{
		scale_vector3d(&normal, dot_product3d(&normal, du), &tangent);
		subtract_vectors3d(du, &tangent, &tangent);
	}
	else
		perpendicular3d(&normal, &tangent);
	length = dot_product3d(&tangent, &tangent);
	if (!__builtin_isfinite(length) || length <= 0.000001f)
		return FALSE;
	scale_vector3d(&tangent, 1.f / sqrtf(length), &vertex->tangent);
	cross_product3d(&normal, &vertex->tangent, &vertex->binormal);
	if (dv && dot_product3d(&vertex->binormal, dv) < 0.f)
		scale_vector3d(&vertex->binormal, -1.f, &vertex->binormal);
	return tangent_frame_valid(vertex);
}

/* One pass over the strip or material, taking the first usable triangle
for each bad frame. Collapsed UVs and unused vertices have no texture
direction, so use a perpendicular to the normal. Only scratch is changed. */
static boolean reconstruct_tangents(
	byte *vertices,
	long count,
	long stride,
	word const *strip,
	struct structure_surface const *surfaces,
	long triangles)
{
	long index;

	for (index = 0; index < triangles; index++)
	{
		word const *indices = strip ? strip + index : surfaces[index].vertex_indices;
		struct environment_vertex_uncompressed *v[NUMBER_OF_VERTICES_PER_TRIANGLE];
		real_vector3d a, b, du, dv;
		real u1, u2, v1, v2, determinant;
		short corner;

		for (corner = 0; corner < NUMBEROF(v); corner++)
		{
			if (indices[corner] >= count)
			{
				error(_error_silent, "custom edition: triangle %ld names vertex %u of %ld",
					index, indices[corner], count);
				return FALSE;
			}
			v[corner] = (void *)(vertices + indices[corner] * stride);
		}
		if (tangent_frame_valid(v[0]) && tangent_frame_valid(v[1]) && tangent_frame_valid(v[2]))
			continue;
		u1 = v[1]->texcoord.x - v[0]->texcoord.x;
		u2 = v[2]->texcoord.x - v[0]->texcoord.x;
		v1 = v[1]->texcoord.y - v[0]->texcoord.y;
		v2 = v[2]->texcoord.y - v[0]->texcoord.y;
		determinant = u1*v2 - u2*v1;
		if (!__builtin_isfinite(determinant) || fabs(determinant) < 0.000001f)
			continue;
		vector_from_points3d(&v[0]->position, &v[1]->position, &a);
		vector_from_points3d(&v[0]->position, &v[2]->position, &b);
		du.i = (a.i*v2 - b.i*v1) / determinant;
		du.j = (a.j*v2 - b.j*v1) / determinant;
		du.k = (a.k*v2 - b.k*v1) / determinant;
		dv.i = (b.i*u1 - a.i*u2) / determinant;
		dv.j = (b.j*u1 - a.j*u2) / determinant;
		dv.k = (b.k*u1 - a.k*u2) / determinant;
		for (corner = 0; corner < NUMBEROF(v); corner++)
			if (!tangent_frame_valid(v[corner]))
				tangent_frame_make(v[corner], &du, &dv);
	}
	for (index = 0; index < count; index++)
	{
		struct environment_vertex_uncompressed *vertex = (void *)(vertices + index * stride);

		if (!tangent_frame_valid(vertex) && !tangent_frame_make(vertex, NULL, NULL))
			return FALSE;
	}
	return TRUE;
}

/* The byte range was checked at load. Only a separate, wholly missing
   strip may be dropped. Leave its bytes alone, as other parts can share them. */
static long custom_edition_strip_triangle_count(
	struct custom_edition_model_part const *part,
	word const *strip)
{
	long length = part->strip_triangle_count + 2;
	long i;

	for (i = 0; i < length; i++)
	{
		if (strip[i] >= part->vertex_count)
		{
			if (model_strip_missing_vertices(strip, length, i, part->vertex_count))
				return i - 3;
			error(_error_silent, "custom edition: strip index %ld is %u, outside %ld vertices",
				i, (unsigned)strip[i], part->vertex_count);
			return NONE;
		}
	}
	return part->strip_triangle_count;
}

/* Whether this build can draw the part `part` of `model` (`part_count`
parts in its geometry) from `vertices`: each node, shader and part index
names what exists. Tangents are checked on conversion.
Node indices are checked as the model data holds them, local to the part
when the model's parts have local nodes. */
static boolean custom_edition_model_part_verify(
	struct model const *model,
	struct custom_edition_model_part const *part,
	long part_count,
	struct model_vertex_uncompressed const *vertices)
{
	boolean local_nodes = TEST_FLAG(model->flags, _gbxmodel_parts_have_local_nodes_bit);
	long node_limit = local_nodes ? part->local_node_count : model->nodes.count;
	long vertex_index;
	long node_index;

	if (part->shader_index < 0 || part->shader_index >= model->shaders.count ||
		part->centroid_primary_node_index < 0 || part->centroid_primary_node_index >= model->nodes.count ||
		part->centroid_secondary_node_index < 0 || part->centroid_secondary_node_index >= model->nodes.count ||
		part->previous_part_index < NONE || part->previous_part_index >= part_count ||
		part->next_part_index < NONE || part->next_part_index >= part_count ||
		(local_nodes && part->local_node_count == 0))
	{
		return FALSE;
	}
	if (local_nodes)
	{
		for (node_index = 0; node_index < part->local_node_count; node_index++)
		{
			if (part->local_node_indices[node_index] >= model->nodes.count)
			{
				return FALSE;
			}
		}
	}
	for (vertex_index = 0; vertex_index < part->vertex_count; vertex_index++)
	{
		struct model_vertex_uncompressed const *vertex = &vertices[vertex_index];

		if (vertex->nodes[0] < 0 || vertex->nodes[0] >= node_limit ||
			vertex->nodes[1] < 0 || vertex->nodes[1] >= node_limit ||
			!__builtin_isfinite(vertex->node_weights[0]) ||
			!__builtin_isfinite(vertex->node_weights[1]))
		{
			return FALSE;
		}
	}

	return TRUE;
}

/* whether the model has more nodes than the renderer skins at once, and so
is drawn a part's own nodes at a time */
static boolean model_has_many_nodes(
	struct model const *model)
{
	return model->nodes.count >= RASTERIZER_MAXIMUM_NODES_PER_MODEL;
}

/* The nodes the part's vertices name, at most
MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART of them, into `nodes`: their count, or
NONE when there are more, or a vertex names a node the model lacks. */
static long part_nodes_used(
	struct model const *model,
	struct custom_edition_model_part const *part,
	struct model_vertex_uncompressed const *vertices,
	byte nodes[MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART])
{
	long count = 0;
	long vertex_index;

	for (vertex_index = 0; vertex_index < part->vertex_count; vertex_index++)
	{
		long slot;

		for (slot = 0; slot < 2; slot++)
		{
			short node = vertices[vertex_index].nodes[slot];
			long index;

			if (node < 0 || node >= model->nodes.count)
				return NONE;
			for (index = 0; index < count && nodes[index] != node; index++)
				;
			if (index == count)
			{
				if (count == MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART)
					return NONE;
				nodes[count++] = (byte)node;
			}
		}
	}

	return count;
}

/* Halo PC skins a model's nodes all at once; this build's renderer at most
RASTERIZER_MAXIMUM_NODES_PER_MODEL - 1, so a model of more is drawn a part's
own nodes at a time (local nodes). A model of more whose parts have none is
given them here: each part the nodes its vertices name, its vertices naming
them by their place there. FALSE, with nothing changed, when a part's
vertices name more than one part holds. */
static boolean model_local_nodes_make(
	struct model *model,
	byte *model_data)
{
	long pass;

	/* (every part checked before any is changed) */
	for (pass = 0; pass < 2; pass++)
	{
		long geometry_index;

		for (geometry_index = 0; geometry_index < model->geometries.count; geometry_index++)
		{
			struct model_geometry const *geometry = TAG_BLOCK_GET_ELEMENT(
				&model->geometries,
				geometry_index,
				struct model_geometry);
			long part_index;

			for (part_index = 0; part_index < geometry->parts.count; part_index++)
			{
				struct custom_edition_model_part *part = TAG_BLOCK_GET_ELEMENT(
					&geometry->parts,
					part_index,
					struct custom_edition_model_part);
				struct model_vertex_uncompressed *vertices =
					(struct model_vertex_uncompressed *)(model_data + part->vertex_offset);
				byte nodes[MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART];
				long count = part_nodes_used(model, part, vertices, nodes);
				long vertex_index;

				if (count == NONE)
					return FALSE;
				if (pass == 0)
					continue;
				for (vertex_index = 0; vertex_index < part->vertex_count; vertex_index++)
				{
					long slot;

					for (slot = 0; slot < 2; slot++)
					{
						short local = 0;

						while (nodes[local] != vertices[vertex_index].nodes[slot])
							local++;
						vertices[vertex_index].nodes[slot] = local;
					}
				}
				part->local_node_count = (byte)count;
				csmemcpy(part->local_node_indices, nodes, (size_t)count);
			}
		}
	}
	SET_FLAG(model->flags, _gbxmodel_parts_have_local_nodes_bit, TRUE);

	return TRUE;
}

/* Gives each part of `model` that names a shader past the model's shaders
the model's last one, rather than the map refused: bigass_v3's oak tree has
geometries left from a third shader the tag no longer has, which no region
permutation draws, beside the same ones drawn with its leaves (its last
shader). Halo PC reads such a part's shader from past the model's
shaders. A model with no shaders is refused. */
static boolean custom_edition_model_prepare(
	struct model *model,
	char const *name,
	struct custom_edition_load_report const *report)
{
	long bound = 0;
	long geometry_index;

	for (geometry_index = 0; geometry_index < model->geometries.count; geometry_index++)
	{
		struct model_geometry const *geometry = TAG_BLOCK_GET_ELEMENT(
			&model->geometries,
			geometry_index,
			struct model_geometry);
		long part_index;

		for (part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			struct custom_edition_model_part *part = TAG_BLOCK_GET_ELEMENT(
				&geometry->parts,
				part_index,
				struct custom_edition_model_part);

			if (!model->shaders.count)
			{
				error(_error_silent, "custom edition: model '%s', geometry %ld, part %ld needs a shader but the model has none",
					name, geometry_index, part_index);
				return custom_edition_load_refuse("A model is missing its materials. Check for an updated map.");
			}
			/* (a protected model may have been identified only after the
			file walk. Even making local nodes reads its vertices.) */
			if (!custom_edition_model_part_valid((byte const *)part, report))
			{
				error(_error_silent, "custom edition: model '%s', geometry %ld, part %ld has invalid model data",
					name, geometry_index, part_index);
				return FALSE;
			}
			if (part->shader_index < 0 || part->shader_index >= model->shaders.count)
			{
				part->shader_index = (short)(model->shaders.count - 1);
				bound++;
			}
		}
	}
	if (bound)
	{
		error(_error_silent, "custom edition: %ld parts of the model '%s' name shaders it has not got, and are given its last",
			bound, name);
	}

	return TRUE;
}

/* Adds to `bytes` the room for `vertex_count` vertices of `vertex_size`
bytes and `index_count` strip indices, unless the total would pass
MAXIMUM_GEOMETRY_BYTES. */
static boolean geometry_bytes_add(
	unsigned long *bytes,
	unsigned long vertex_count,
	unsigned long vertex_size,
	unsigned long index_count)
{
	unsigned long added;

	if (vertex_count > MAXIMUM_GEOMETRY_BYTES / vertex_size ||
		index_count > MAXIMUM_GEOMETRY_BYTES / sizeof(word))
	{
		return FALSE;
	}
	added = vertex_count * vertex_size + index_count * sizeof(word);
	if (added > MAXIMUM_GEOMETRY_BYTES - *bytes)
	{
		return FALSE;
	}
	*bytes += added;

	return TRUE;
}

/* Whether this build can draw `model`: every part must pass
custom_edition_model_part_verify, and a model of more nodes than the
renderer skins at once must have local nodes (each part few enough). Adds
what its parts need to `totals`. */
static boolean custom_edition_model_verify(
	struct model const *model,
	char const *name,
	struct custom_edition_load_report const *report,
	byte const *model_data,
	struct model_geometry_totals *totals)
{
	long geometry_index;

	if (model->nodes.count < 1 || model->nodes.count > MAXIMUM_NODES_PER_MODEL ||
		(model_has_many_nodes(model) && !TEST_FLAG(model->flags, _gbxmodel_parts_have_local_nodes_bit)))
	{
		error(
			_error_silent,
			"custom edition: the model '%s' has %ld nodes; this build draws models of 1 to %d, or up to %d whose parts have local nodes",
			name,
			model->nodes.count,
			RASTERIZER_MAXIMUM_NODES_PER_MODEL - 1,
			MAXIMUM_NODES_PER_MODEL);
		return FALSE;
	}
	for (geometry_index = 0; geometry_index < model->geometries.count; geometry_index++)
	{
		struct model_geometry const *geometry = TAG_BLOCK_GET_ELEMENT(
			&model->geometries,
			geometry_index,
			struct model_geometry);
		long part_index;

		for (part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			long triangles;
			struct custom_edition_model_part *part = TAG_BLOCK_GET_ELEMENT(
				&geometry->parts,
				part_index,
				struct custom_edition_model_part);

			triangles = custom_edition_strip_triangle_count(part,
				(word const *)(model_data + report->model_index_data_offset + part->strip_offset));
			if (triangles == NONE || !custom_edition_model_part_verify(
				model,
				part,
				geometry->parts.count,
				(struct model_vertex_uncompressed const *)(model_data + part->vertex_offset)))
			{
				error(
					_error_silent,
					"custom edition: part %ld of geometry %ld of the model '%s' names a node, vertex, shader or part that does not exist, or has non-finite node weights",
					part_index,
					geometry_index,
					name);
				return FALSE;
			}
			if (triangles != part->strip_triangle_count)
			{
				error(_error_silent, "custom edition: model '%s', geometry %ld, part %ld kept %ld triangles before missing vertices",
					name, geometry_index, part_index, triangles);
				part->strip_triangle_count = triangles;
			}
			if (!geometry_bytes_add(
				&totals->geometry_bytes,
				(unsigned long)part->vertex_count,
				(unsigned long)rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_model_compressed),
				(unsigned long)part->strip_triangle_count + 2))
			{
				error(
					_error_silent,
					"custom edition: the models' parts, to part %ld of geometry %ld of the model '%s', take more than 0x%X bytes of geometry",
					part_index,
					geometry_index,
					name,
					MAXIMUM_GEOMETRY_BYTES);
				return custom_edition_load_refuse("The models exceed the geometry size limit. See debug.txt for details.");
			}
			totals->part_count++;
			if (model_has_many_nodes(model))
				totals->many_node_part_count++;
			totals->vertex_count += part->vertex_count;
			totals->strip_index_count += part->strip_triangle_count + 2;
			totals->largest_part_vertex_count = MAX(totals->largest_part_vertex_count, part->vertex_count);
		}
	}

	return TRUE;
}

/* The model's node for a node the part `part` names by its index among its
local nodes; an index past them is left as it is. */
static short part_model_node(
	struct custom_edition_model_part const *part,
	short node_index)
{
	if (node_index >= 0 && node_index < part->local_node_count)
	{
		return part->local_node_indices[node_index];
	}

	return node_index;
}

/* Makes `part` this build's part for the Custom Edition part `source`,
compressing its vertices (by way of `scratch`, room for all of them) to
`vertices` and copying its strip to `strip`, and gives it buffers. Its
vertices name the model's nodes when local_nodes, else as they are. */
static boolean custom_edition_model_part_convert(
	struct model_geometry_part *part,
	struct custom_edition_model_part const *source,
	boolean local_nodes,
	struct model_vertex_uncompressed const *source_vertices,
	word const *source_strip,
	struct model_vertex_uncompressed *scratch,
	struct model_vertex_compressed *vertices,
	word *strip)
{
	long vertex_size = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_model_compressed);
	long uncompressed_vertex_size = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_model_uncompressed);
	long strip_index_count = source->strip_triangle_count + 2;
	long invalid;

	/* A failure here must never release the map's raw offsets as buffers. */
	csmemset(&part->triangle_buffer, 0, sizeof(part->triangle_buffer));
	csmemset(&part->vertex_buffer, 0, sizeof(part->vertex_buffer));
	csmemcpy(scratch, source_vertices, source->vertex_count * uncompressed_vertex_size);
	invalid = invalid_tangent_count((byte const *)scratch, source->vertex_count, uncompressed_vertex_size);
	if (invalid)
	{
		if (invalid == NONE || !reconstruct_tangents((byte *)scratch, source->vertex_count,
				uncompressed_vertex_size, source_strip, NULL, source->strip_triangle_count))
			return custom_edition_load_refuse("A model could not be rebuilt. Check for an updated map.");
		error(_error_silent, "custom edition: reconstructed %ld model vertex tangent frames", invalid);
	}
	if (local_nodes)
	{
		long vertex_index;

		for (vertex_index = 0; vertex_index < source->vertex_count; vertex_index++)
		{
			short *nodes = scratch[vertex_index].nodes;

			nodes[0] = source->local_node_indices[nodes[0]];
			nodes[1] = source->local_node_indices[nodes[1]];
		}
	}
	rasterizer_geometry_compress_vertices(
		_rasterizer_vertex_type_model_uncompressed,
		source->vertex_count,
		vertices,
		source->vertex_count * vertex_size,
		scratch,
		source->vertex_count * uncompressed_vertex_size);
	csmemcpy(strip, source_strip, strip_index_count * sizeof(*strip));

	part->flags = source->flags & ~FLAG(_model_geometry_part_local_nodes_bit);
	part->shader_index = source->shader_index;
	part->previous_part_index = source->previous_part_index;
	part->next_part_index = source->next_part_index;
	part->centroid_primary_node_index = source->centroid_primary_node_index;
	part->centroid_secondary_node_index = source->centroid_secondary_node_index;
	part->centroid_primary_node_weight = source->centroid_primary_node_weight;
	part->centroid_secondary_node_weight = source->centroid_secondary_node_weight;
	part->centroid = source->centroid;
	/* empty, as in Xbox caches (whatever the map held: the game draws from
	the buffers alone) */
	csmemset(&part->uncompressed_vertices, 0, sizeof(part->uncompressed_vertices));
	csmemset(&part->compressed_vertices, 0, sizeof(part->compressed_vertices));
	csmemset(&part->triangles, 0, sizeof(part->triangles));

	return rasterizer_vertex_buffer_new(
			&part->vertex_buffer,
			_rasterizer_vertex_type_model_compressed,
			source->vertex_count,
			vertices,
			source->vertex_count * vertex_size) &&
		rasterizer_triangle_buffer_new(
			&part->triangle_buffer,
			_triangle_buffer_type_precompiled_strip,
			source->strip_triangle_count,
			strip);
}

/* Converts every part of `model`, repacking each geometry's parts from
Custom Edition's size to this build's in place, and records them in the
globals; the geometry goes to `*vertices` and `*strips`, which advance. */
static boolean custom_edition_model_convert(
	struct model *model,
	struct custom_edition_load_report const *report,
	byte const *model_data,
	struct model_vertex_uncompressed *scratch,
	struct model_vertex_compressed **vertices,
	word **strips)
{
	struct custom_edition_geometry_globals *globals = &custom_edition_geometry_globals;
	boolean local_nodes = TEST_FLAG(model->flags, _gbxmodel_parts_have_local_nodes_bit);
	/* (the renderer skins with the model's nodes, or a part's own when the
	model has more than it skins at once) */
	boolean part_palettes = model_has_many_nodes(model);
	long geometry_index;

	for (geometry_index = 0; geometry_index < model->geometries.count; geometry_index++)
	{
		struct model_geometry *geometry = TAG_BLOCK_GET_ELEMENT(
			&model->geometries,
			geometry_index,
			struct model_geometry);
		long part_index;

		/* a part is never written over a Custom Edition part not yet read:
		this build's parts are smaller, and each is read first */
		for (part_index = 0; part_index < geometry->parts.count; part_index++)
		{
			struct custom_edition_model_part source = *TAG_BLOCK_GET_ELEMENT(
				&geometry->parts,
				part_index,
				struct custom_edition_model_part);
			struct model_geometry_part *part = TAG_BLOCK_GET_ELEMENT(
				&geometry->parts,
				part_index,
				struct model_geometry_part);

			globals->model_parts[globals->model_part_count++] = part;
			/* a part with local nodes names its centroid's nodes among them
			too, and the renderer places a transparent part by them */
			if (local_nodes)
			{
				source.centroid_primary_node_index = part_model_node(&source, source.centroid_primary_node_index);
				source.centroid_secondary_node_index = part_model_node(&source, source.centroid_secondary_node_index);
			}
			if (!custom_edition_model_part_convert(
				part,
				&source,
				local_nodes && !part_palettes,
				(struct model_vertex_uncompressed const *)(model_data + source.vertex_offset),
				(word const *)(model_data + report->model_index_data_offset + source.strip_offset),
				scratch,
				*vertices,
				*strips))
			{
				error(_error_silent, "custom edition: could not convert geometry %ld, part %ld",
					geometry_index, part_index);
				return FALSE;
			}
			if (part_palettes)
			{
				struct part_palette *palette = &globals->palettes[globals->palette_count++];

				palette->vertex_buffer = &part->vertex_buffer;
				palette->node_count = source.local_node_count;
				csmemcpy(palette->nodes, source.local_node_indices, sizeof(palette->nodes));
			}
			*vertices += source.vertex_count;
			*strips += source.strip_triangle_count + 2;
		}
	}
	/* the parts' node indices are now the model's, or their own as the
	palettes say: the game's code knows nothing of local nodes */
	model->flags &= ~FLAG(_gbxmodel_parts_have_local_nodes_bit);

	return TRUE;
}

static void structure_bsp_buffers_release(
	struct structure_bsp *structure_bsp)
{
	long lightmap_index;

	for (lightmap_index = 0; lightmap_index < structure_bsp->lightmaps.count; lightmap_index++)
	{
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(
			&structure_bsp->lightmaps,
			lightmap_index,
			struct structure_lightmap);
		long material_index;

		for (material_index = 0; material_index < lightmap->materials.count; material_index++)
		{
			struct structure_material *material = TAG_BLOCK_GET_ELEMENT(
				&lightmap->materials,
				material_index,
				struct structure_material);

			rasterizer_vertex_buffer_delete(&material->vertices);
			rasterizer_vertex_buffer_delete(&material->lightmap_vertices);
		}
	}

	return;
}

/* Gives `material` compressed vertices at `vertices` and buffers made from
them. Its uncompressed vertices (cache_file_formats.c checked their size and
place) stay where they are. */
/* geometry the renderer draws from: in the Xbox's contiguous memory, as the
game's own vertex and index buffers are (physical_memory_map.c), which the
renderer keeps on the GPU (d3d8_gl.c's mirror: anything outside it is sent
again at every draw); in the game's heap when that memory is spent */
static void *geometry_allocate(
	unsigned long size,
	boolean *contiguous)
{
	void *geometry = XPhysicalAlloc(size, (unsigned long)-1, 0, PAGE_READWRITE);

	*contiguous = geometry != NULL;
	if (!geometry)
	{
		error(_error_silent, "custom edition: 0x%lX bytes of geometry drawn from outside contiguous memory (slower)",
			size);
		geometry = system_malloc(size);
	}

	return geometry;
}

static void geometry_free(
	void *geometry,
	boolean contiguous)
{
	if (contiguous)
		XPhysicalFree(geometry);
	else
		system_free(geometry);
}

static boolean structure_material_convert(
	struct structure_material *material,
	struct tag_block const *surfaces,
	byte *vertices)
{
	long vertex_count = material->vertices.count;
	long lightmap_vertex_count = material->lightmap_vertices.count;
	long vertex_size = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_compressed);
	long lightmap_vertex_size = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_lightmap_compressed);
	byte *uncompressed_vertices = XBOX_POINTER(byte, material->uncompressed_vertex_data.address);
	byte *lightmap_vertices = vertices + vertex_count * vertex_size;
	boolean success = TRUE;

	/* the lightmap vertices follow the environment vertices, as object
	lights and the structure's point queries expect of the compressed ones */
	if (vertex_count)
	{
		long stride = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_uncompressed);
		long invalid = invalid_tangent_count(uncompressed_vertices, vertex_count, stride);
		byte *scratch = NULL;

		if (invalid)
		{
			struct structure_surface const *surface = surfaces->address;

			if (invalid == NONE || !surface || material->surface_count <= 0 ||
				material->surface_count > MAXIMUM_SURFACES_PER_STRUCTURE_MATERIAL ||
				material->first_surface_index < 0 ||
				material->first_surface_index > surfaces->count - material->surface_count)
				return FALSE;
			scratch = malloc(vertex_count * stride);
			if (!scratch)
			{
				error(_error_silent, "custom edition: out of memory for structure BSP tangent frames");
				return custom_edition_cache_error(_cache_file_status_out_of_memory, _resource_map_none);
			}
			csmemcpy(scratch, uncompressed_vertices, vertex_count * stride);
			if (!reconstruct_tangents(scratch, vertex_count, stride, NULL,
				surface + material->first_surface_index, material->surface_count))
			{
				free(scratch);
				return FALSE;
			}
			error(_error_silent, "custom edition: reconstructed %ld structure BSP vertex tangent frames", invalid);
		}
		rasterizer_geometry_compress_vertices(
			_rasterizer_vertex_type_environment_uncompressed,
			vertex_count,
			vertices,
			vertex_count * vertex_size,
			scratch ? scratch : uncompressed_vertices,
			vertex_count * stride);
		if (scratch)
			free(scratch);
		success = rasterizer_vertex_buffer_new(
			&material->vertices,
			_rasterizer_vertex_type_environment_compressed,
			vertex_count,
			vertices,
			vertex_count * vertex_size);
	}
	if (success && lightmap_vertex_count)
	{
		rasterizer_geometry_compress_vertices(
			_rasterizer_vertex_type_environment_lightmap_uncompressed,
			lightmap_vertex_count,
			lightmap_vertices,
			lightmap_vertex_count * lightmap_vertex_size,
			uncompressed_vertices + vertex_count * rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_uncompressed),
			lightmap_vertex_count * rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_lightmap_uncompressed));
		success = rasterizer_vertex_buffer_new(
			&material->lightmap_vertices,
			_rasterizer_vertex_type_environment_lightmap_compressed,
			lightmap_vertex_count,
			lightmap_vertices,
			lightmap_vertex_count * lightmap_vertex_size);
	}
	material->compressed_vertex_data.size = vertex_count * vertex_size + lightmap_vertex_count * lightmap_vertex_size;
	material->compressed_vertex_data.address = XBOX_ADDRESS(vertices);

	return success;
}

/* ---------- public code */

boolean custom_edition_models_convert(
	byte *tag_cache,
	unsigned long loaded_bytes,
	struct custom_edition_load_report const *report,
	byte *model_data)
{
	struct custom_edition_geometry_globals *globals = &custom_edition_geometry_globals;
	struct model_geometry_totals totals = { 0, 0, 0, 0, 0, 0 };
	struct model_vertex_uncompressed *scratch;
	struct model_vertex_compressed *vertices;
	struct model *model;
	word *strips;
	int32_t tag_index = NONE;
	boolean success = TRUE;

	assert(!globals->model_parts && !globals->model_geometry);
	/* (every model's local nodes are made before any model is verified:
	making them writes node indices into the model data, and parts of
	different models may name the same vertices there, so a model verified
	earlier could otherwise be drawn from vertices changed after its check) */
	while ((model = custom_edition_cache_tag_next(tag_cache, loaded_bytes, GBXMODEL_GROUP_TAG, sizeof(*model), &tag_index)) != NULL)
	{
		char const *name = custom_edition_cache_tag_name(tag_cache, loaded_bytes, tag_index);

		if (!custom_edition_model_prepare(model, name, report))
			return FALSE;
		if (model_has_many_nodes(model) && !TEST_FLAG(model->flags, _gbxmodel_parts_have_local_nodes_bit) &&
			model->nodes.count <= MAXIMUM_NODES_PER_MODEL && model_local_nodes_make(model, model_data))
		{
			error(_error_silent, "custom edition: the model '%s', of %ld nodes, is drawn a part's nodes at a time",
				name, model->nodes.count);
		}
	}
	tag_index = NONE;
	while ((model = custom_edition_cache_tag_next(tag_cache, loaded_bytes, GBXMODEL_GROUP_TAG, sizeof(*model), &tag_index)) != NULL)
	{
		if (!custom_edition_model_verify(
			model,
			custom_edition_cache_tag_name(tag_cache, loaded_bytes, tag_index),
			report,
			model_data,
			&totals))
		{
			return FALSE;
		}
	}

	globals->model_parts = malloc((totals.part_count + 1) * sizeof(*globals->model_parts));
	globals->palettes = malloc((totals.many_node_part_count + 1) * sizeof(*globals->palettes));
	/* (totals.geometry_bytes is the vertices' and strips' room, at most
	MAXIMUM_GEOMETRY_BYTES) */
	globals->model_geometry = geometry_allocate(totals.geometry_bytes + 1, &globals->model_geometry_contiguous);
	scratch = malloc(totals.largest_part_vertex_count * sizeof(*scratch) + 1);
	if (!globals->model_parts || !globals->model_geometry || !globals->palettes || !scratch)
	{
		error(_error_silent, "custom edition: out of memory for the geometry of %ld model parts", totals.part_count);
		/* (the game's free, debug_free, does not take NULL) */
		if (scratch)
			free(scratch);
		return custom_edition_cache_error(_cache_file_status_out_of_memory, _resource_map_none);
	}
	vertices = (struct model_vertex_compressed *)globals->model_geometry;
	strips = (word *)(vertices + totals.vertex_count);

	tag_index = NONE;
	while (success &&
		(model = custom_edition_cache_tag_next(tag_cache, loaded_bytes, GBXMODEL_GROUP_TAG, sizeof(*model), &tag_index)) != NULL)
	{
		success = custom_edition_model_convert(model, report, model_data, scratch, &vertices, &strips);
		if (!success)
		{
			error(
				_error_silent,
				"custom edition: cannot make the buffers of the model '%s'",
				custom_edition_cache_tag_name(tag_cache, loaded_bytes, tag_index));
		}
	}
	free(scratch);
	if (success)
	{
		custom_edition_cache_tags_regroup(tag_cache, loaded_bytes, GBXMODEL_GROUP_TAG, MODELS_GROUP_TAG);
		error(
			_error_silent,
			"custom edition: %ld model parts converted (%ld vertices compressed, %ld parts drawn with their own nodes)",
			totals.part_count,
			totals.vertex_count,
			totals.many_node_part_count);
	}

	return success;
}

short custom_edition_part_palette(
	struct vertex_buffer const *vertex_buffer,
	byte const **nodes)
{
	struct custom_edition_geometry_globals *globals = &custom_edition_geometry_globals;
	long index;

	for (index = 0; index < globals->palette_count; index++)
	{
		if (globals->palettes[index].vertex_buffer == vertex_buffer)
		{
			*nodes = globals->palettes[index].nodes;
			return globals->palettes[index].node_count;
		}
	}
	/* (a mod's model of many nodes, drawn its parts' nodes at a time too:
	mod_models.c) */
	return mod_models_part_palette(vertex_buffer, nodes);
}

void custom_edition_models_dispose(
	void)
{
	struct custom_edition_geometry_globals *globals = &custom_edition_geometry_globals;
	long part_index;

	for (part_index = 0; part_index < globals->model_part_count; part_index++)
	{
		rasterizer_triangle_buffer_delete(&globals->model_parts[part_index]->triangle_buffer);
		rasterizer_vertex_buffer_delete(&globals->model_parts[part_index]->vertex_buffer);
	}
	/* the game's free stops on NULL (cseries.h), and a map can fail before
	its models are converted */
	if (globals->model_parts)
	{
		free(globals->model_parts);
	}
	if (globals->model_geometry)
	{
		geometry_free(globals->model_geometry, globals->model_geometry_contiguous);
	}
	if (globals->palettes)
	{
		free(globals->palettes);
	}
	globals->model_parts = NULL;
	globals->model_part_count = 0;
	globals->model_geometry = NULL;
	globals->palettes = NULL;
	globals->palette_count = 0;

	return;
}

boolean custom_edition_structure_bsp_load(
	struct structure_bsp *structure_bsp)
{
	struct custom_edition_geometry_globals *globals = &custom_edition_geometry_globals;
	long vertex_size = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_compressed);
	long lightmap_vertex_size = rasterizer_geometry_get_vertex_size(_rasterizer_vertex_type_environment_lightmap_compressed);
	unsigned long vertices_size = 0;
	unsigned long vertices_offset = 0;
	boolean success = TRUE;
	boolean too_large = FALSE;
	long lightmap_index;

	assert(!globals->structure_bsp);
	/* the Custom Edition buffer fields name nothing in this process: every
	material starts with none, so that a failure releases only what was
	made (cache_file_formats.c checked the counts and sizes) */
	for (lightmap_index = 0; lightmap_index < structure_bsp->lightmaps.count; lightmap_index++)
	{
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(
			&structure_bsp->lightmaps,
			lightmap_index,
			struct structure_lightmap);
		long material_index;

		for (material_index = 0; material_index < lightmap->materials.count; material_index++)
		{
			struct structure_material *material = TAG_BLOCK_GET_ELEMENT(
				&lightmap->materials,
				material_index,
				struct structure_material);
			long vertex_count = material->vertices.count;
			long lightmap_vertex_count = material->lightmap_vertices.count;

			csmemset(&material->vertices, 0, sizeof(material->vertices));
			csmemset(&material->lightmap_vertices, 0, sizeof(material->lightmap_vertices));
			material->vertices.type = _rasterizer_vertex_type_environment_compressed;
			material->vertices.count = vertex_count;
			material->lightmap_vertices.type = _rasterizer_vertex_type_environment_lightmap_compressed;
			material->lightmap_vertices.count = lightmap_vertex_count;
			/* (every material is still emptied when the sizes are past the
			most there is room for, so that the failure releases nothing) */
			if (!too_large &&
				(!geometry_bytes_add(&vertices_size, (unsigned long)vertex_count, (unsigned long)vertex_size, 0) ||
				!geometry_bytes_add(&vertices_size, (unsigned long)lightmap_vertex_count, (unsigned long)lightmap_vertex_size, 0)))
			{
				too_large = TRUE;
			}
		}
	}

	globals->structure_bsp = structure_bsp;
	if (too_large)
	{
		error(_error_silent, "custom edition: the structure BSP's materials take more than 0x%X bytes of vertices",
			MAXIMUM_GEOMETRY_BYTES);
		custom_edition_structure_bsp_unload();
		return custom_edition_load_refuse("The level exceeds the geometry size limit. See debug.txt for details.");
	}
	/* (in Xbox memory either way: the material points at them by Xbox address) */
	globals->structure_bsp_vertices = geometry_allocate(vertices_size + 1,
		&globals->structure_bsp_vertices_contiguous);
	if (!globals->structure_bsp_vertices)
	{
		error(_error_silent, "custom edition: out of memory for 0x%lX bytes of structure BSP vertices", vertices_size);
		custom_edition_structure_bsp_unload();
		return custom_edition_cache_error(_cache_file_status_out_of_memory, _resource_map_none);
	}
	for (lightmap_index = 0; success && lightmap_index < structure_bsp->lightmaps.count; lightmap_index++)
	{
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(
			&structure_bsp->lightmaps,
			lightmap_index,
			struct structure_lightmap);
		long material_index;

		for (material_index = 0; success && material_index < lightmap->materials.count; material_index++)
		{
			struct structure_material *material = TAG_BLOCK_GET_ELEMENT(
				&lightmap->materials,
				material_index,
				struct structure_material);

			map_loading_pulse();
			success = structure_material_convert(material, &structure_bsp->surfaces,
				globals->structure_bsp_vertices + vertices_offset);
			if (!success)
				error(_error_silent, "custom edition: could not convert lightmap %ld, material %ld",
					lightmap_index, material_index);
			else
				vertices_offset += material->compressed_vertex_data.size;
		}
	}
	if (success)
	{
		error(
			_error_silent,
			"custom edition: the structure BSP lit by bitmap tag 0x%08lX has its vertices compressed (0x%lX bytes)",
			(unsigned long)structure_bsp->lightmap_group.index,
			vertices_size);
	}
	else
	{
		error(_error_silent, "custom edition: cannot make the buffers of the structure BSP's materials");
		custom_edition_structure_bsp_unload();
		return custom_edition_cache_error(_cache_file_status_bad_structure_bsp_geometry, _resource_map_none);
	}

	return success;
}

void custom_edition_structure_bsp_unload(
	void)
{
	struct custom_edition_geometry_globals *globals = &custom_edition_geometry_globals;

	if (globals->structure_bsp)
	{
		structure_bsp_buffers_release(globals->structure_bsp);
		/* (none when the load failed before they were made) */
		if (globals->structure_bsp_vertices)
			geometry_free(globals->structure_bsp_vertices, globals->structure_bsp_vertices_contiguous);
		globals->structure_bsp = NULL;
		globals->structure_bsp_vertices = NULL;
	}

	return;
}
