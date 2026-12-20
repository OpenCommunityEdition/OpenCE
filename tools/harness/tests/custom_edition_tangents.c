/*
CUSTOM_EDITION_TANGENTS.C

Capture the uncompressed vertices used by each converter.
*/

#include "harness.h"
#include <math.h>
#include <stdint.h>

typedef struct { real x, y; } real_point2d;
typedef struct { short x, y; } point2d;
typedef unsigned short word;
struct tag_block { long count; void *address, *definition; };
struct custom_edition_load_report { uint32_t model_index_data_offset, model_data_bytes; };
struct model_geometry { struct tag_block parts; };
struct model { struct tag_block geometries, shaders; };
#define TAG_BLOCK_GET_ELEMENT(block, index, type) ((type *)(block)->address + (index))
struct vertex_buffer { long count; };
struct triangle_buffer { long count; };
struct structure_material
{
	long first_surface_index, surface_count;
	struct vertex_buffer vertices, lightmap_vertices;
	struct { long size; byte *address; } uncompressed_vertex_data, compressed_vertex_data;
};

#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define NUMBER_OF_VERTICES_PER_TRIANGLE 3
#define MAXIMUM_NODES_PER_MODEL_GEOMETRY_PART 22
#define MAXIMUM_SURFACES_PER_STRUCTURE_MATERIAL 20000
#define _model_geometry_part_local_nodes_bit 1
#define csmemset memset
#define csmemcpy memcpy
#define error(...) ((void)0)
#define custom_edition_load_refuse(reason) FALSE
#define custom_edition_cache_error(status, resource) FALSE
#define XBOX_ADDRESS(p) (p)
#define XBOX_POINTER(type, p) (p)
#define rasterizer_vertex_buffer_new(...) TRUE
#define rasterizer_triangle_buffer_new(...) TRUE

static long vertex_sizes[] = {56, 32, 20, 8, 68, 32};
static byte captured[4 * 68];
static boolean out_of_memory;
#define malloc(size) (out_of_memory ? NULL : malloc(size))
#define rasterizer_geometry_get_vertex_size(type) vertex_sizes[type]
#define rasterizer_geometry_compress_vertices(type, count, dst, bytes, src, size) memcpy(captured, src, size)

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	struct environment_vertex_uncompressed input[4] = {0}, original[4], result;
	struct structure_surface surfaces[] = {{{4, 4, 4}}, {{0, 0, 1}}, {{0, 1, 2}}};
	struct tag_block block = {3, surfaces};
	struct structure_material material = {0};
	byte compressed[4 * 32];
	int i;

	CASE("recovered-model")
	{
		struct custom_edition_model_part part = {0};
		struct model_geometry geometry = {{1, &part}};
		struct model model = {{1, &geometry}, {1, NULL}};
		struct custom_edition_load_report report = {204, 210};

		part.vertex_count = 3;
		part.vertex_type = VERTEX_TYPE_MODEL_UNCOMPRESSED;
		part.strip_type = TRIANGLE_BUFFER_TYPE_PRECOMPILED_STRIP;
		part.strip_triangle_count = 1;
		CHECK(custom_edition_model_prepare(&model, "other", &report), "lost a complete part");
		part.vertex_offset = 4;
		CHECK(!custom_edition_model_prepare(&model, "other", &report), "vertices crossed into strips");
		part.vertex_offset = 0;
		part.strip_offset = 2;
		CHECK(!custom_edition_model_prepare(&model, "other", &report), "strip crossed the model data");
		part.strip_offset = 0;
		part.strip_triangle_count = INT32_MAX;
		CHECK(!custom_edition_model_prepare(&model, "other", &report), "unchecked strip length");
		return 0;
	}
	CASE("strip-tail")
	{
		struct custom_edition_model_part part = {0};
		word indices[] = {0, 1, 2, 2, 3, 3, 4, 5};

		part.strip_triangle_count = 6;
		part.vertex_count = 3;
		CHECK(custom_edition_strip_triangle_count(&part, indices) == 1, "lost the complete triangle");
		CHECK(indices[7] == 5 && part.strip_triangle_count == 6, "changed source");
		indices[7] = 0;
		CHECK(custom_edition_strip_triangle_count(&part, indices) == NONE, "ignored return to part");
		indices[7] = 5;
		indices[3] = 1;
		CHECK(custom_edition_strip_triangle_count(&part, indices) == NONE, "invented join");
		part.vertex_count = 6;
		CHECK(custom_edition_strip_triangle_count(&part, indices) == 6, "shortened valid strip");
		return 0;
	}
	for (i = 0; i < 4; i++)
	{
		input[i].normal.k = 1.f;
		input[i].position.x = input[i].texcoord.x = i == 1;
		input[i].position.y = i == 2;
		input[i].texcoord.y = i == 2 ? -1.f : 0.f;
	}
	input[0].tangent.j = 0.25f;
	input[1].tangent.k = NAN;
	input[2].binormal.j = 2.f;
	input[3].binormal.i = INFINITY;
	if (!strcmp(case_name, "strip") || !strcmp(case_name, "bad-strip"))
	{
		struct custom_edition_model_part source = {0};
		struct model_geometry_part part;
		struct model_vertex_uncompressed model[4] = {0}, scratch[4];
		struct model_vertex_compressed output[4];
		word strip[] = {0, 0, 1, 2}, copied[4];

		for (i = 0; i < 4; i++)
		{
			memcpy(&model[i], &input[i], sizeof(input[i]));
			model[i].nodes[0] = (short)i;
		}
		source.vertex_count = 4;
		source.strip_triangle_count = 2;
		CASE("bad-strip")
		{
			memset(&part, 0xFF, sizeof(part));
			strip[3] = 4;
			CHECK(!custom_edition_model_part_convert(&part, &source, FALSE, model, strip, scratch, output, copied),
				"accepted invalid final strip index");
			CHECK(!part.vertex_buffer.count && !part.triangle_buffer.count, "left unsafe buffer descriptors");
			return 0;
		}
		CHECK(custom_edition_model_part_convert(&part, &source, FALSE, model, strip, scratch, output, copied),
			"strip conversion failed");
		CHECK(isnan(model[1].tangent.k) && !memcmp(strip, copied, sizeof(strip)), "modified source or strip");
		CHECK(!memcmp(model, scratch, sizeof(*model)) && scratch[1].nodes[0] == 1, "changed good vertex or bones");
		CHECK(scratch[1].tangent.i == 1.f && scratch[2].binormal.j == -1.f, "mirrored strip lost handedness");
		CHECK(tangent_frame_valid((void *)&scratch[3]), "unused vertex not compressible");
		return 0;
	}
	material.first_surface_index = 1;
	material.surface_count = 2;
	material.vertices.count = 4;
	material.uncompressed_vertex_data.address = (byte *)input;
	CASE("out-of-memory") out_of_memory = TRUE;
	CASE("valid")
	{
		out_of_memory = TRUE;
		input[1].tangent.k = input[2].binormal.j = input[3].binormal.i = 1.f;
		CHECK(structure_material_convert(&material, &block, compressed), "required scratch for valid tangents");
		CHECK(!memcmp(input, captured, sizeof(input)), "rewrote valid frames");
		return 0;
	}
	CASE("bad-index") surfaces[2].vertex_indices[2] = 4;
	CASE("zero-normal") input[1].normal.k = 0;
	CASE("nonfinite") input[2].texcoord.x = NAN;
	CASE("collapsed") input[1].texcoord.x = 0;
	memcpy(original, input, sizeof(input));
	if (strcmp(case_name, "material") && strcmp(case_name, "collapsed"))
	{
		CHECK(!structure_material_convert(&material, &block, compressed), "accepted invalid geometry");
		return 0;
	}
	CHECK(structure_material_convert(&material, &block, compressed), "material failed");
	CHECK(!memcmp(input, original, sizeof(input)), "rewrote material source");
	CHECK(!memcmp(captured, input, sizeof(*input)), "changed good vertex");
	memcpy(&result, captured + sizeof(result), sizeof(result));
	CHECK(tangent_frame_valid(&result) && dot_product3d(&result.tangent, &result.tangent) == 1.f,
		"did not recover a unit tangent");
	CASE("material") CHECK(result.tangent.i == 1.f && result.binormal.j == -1.f, "wrong UV derivatives");
	return 0;
}
