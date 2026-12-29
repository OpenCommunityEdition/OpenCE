/* The actual mesh filter and renderer material rules, with synthetic shader tags. */
#include "harness.h"
#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&((type *)(block)->address)[index])
struct tag_block { long count; void *address; };
struct bitmap_data { short format; };
struct bitmap_group { struct tag_block bitmaps; };
struct shader { struct { short type; } base; };
struct tag_reference { long index; };
struct shader_model_definition { struct shader shader; struct { unsigned short flags; struct tag_reference base_map; } model; };
struct shader_environment_definition
{
	struct shader shader;
	struct { unsigned short flags; struct { struct tag_reference base_map; } diffuse; } environment;
};
enum { _shader_type_model, _shader_type_environment, _shader_type_transparent, _shader_type_invalid };
static struct bitmap_data bitmaps[2];
static struct bitmap_group group = {{2, bitmaps}};
static int bitmap_lookups;
static struct bitmap_group *bitmap_group_get(long index)
{
	CHECK(index == 17, "invalid bitmap looked up");
	bitmap_lookups++;
	return &group;
}
static boolean shader_type_is_valid_for_model(short type) { return type != _shader_type_invalid; }
static boolean shader_type_is_transparent(short type) { return type == _shader_type_transparent; }
#include "under_test.inc"

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct shader_model_definition model = {{ {_shader_type_model} }, {0, {17}}};
	struct shader_environment_definition environment = {{ {_shader_type_environment} }, {0, {{17}}}};
	struct shader transparent = {{_shader_type_transparent}};
	bitmaps[0].format = 6; /* R5G6B5 */
	bitmaps[1].format = 10; /* X8R8G8B8 */
	CASE("overlay")
	{
		model.model.flags = FLAG(_shader_model_not_alpha_tested_bit);
		CHECK(object_mesh_shader_eligible(&model.shader, TRUE), "opaque model rejected");
		model.model.flags |= FLAG(_shader_model_alpha_blended_decal_bit);
		CHECK(!object_mesh_shader_eligible(&model.shader, TRUE), "non-depth-writing overlay accepted");
		CHECK(object_mesh_shader_eligible(&model.shader, FALSE), "legacy mesh eligibility changed");
		CHECK(!bitmap_lookups, "unneeded bitmap lookup");
	}
	else CASE("cutout")
	{
		CHECK(object_mesh_shader_eligible(&model.shader, TRUE), "alpha-tested model with opaque bitmaps rejected");
		bitmaps[1].format = 14; /* DXT1 can encode transparent texels. */
		CHECK(!object_mesh_shader_eligible(&model.shader, TRUE), "potential cutout permutation accepted");
		CHECK(object_mesh_shader_eligible(&model.shader, FALSE), "legacy cutout eligibility changed");
		model.model.flags = FLAG(_shader_model_not_alpha_tested_bit);
		CHECK(object_mesh_shader_eligible(&model.shader, TRUE), "opaque model using DXT1 rejected");
	}
	else CASE("environment")
	{
		bitmaps[0].format = 16; /* DXT5 */
		CHECK(object_mesh_shader_eligible(&environment.shader, TRUE), "non-alpha-tested environment rejected");
		environment.environment.flags = FLAG(_shader_environment_alpha_tested_bit);
		CHECK(!object_mesh_shader_eligible(&environment.shader, TRUE), "environment cutout accepted");
		bitmaps[0].format = 1; /* Y8 */
		CHECK(object_mesh_shader_eligible(&environment.shader, TRUE), "opaque environment bitmaps rejected");
	}
	else CASE("missing")
	{
		model.model.base_map.index = NONE;
		CHECK(!object_mesh_shader_eligible(&model.shader, TRUE) && !bitmap_lookups, "missing bitmap looked up or accepted");
		model.model.base_map.index = 17;
		group.bitmaps.address = NULL;
		CHECK(!object_mesh_shader_eligible(&model.shader, TRUE), "missing bitmap block accepted");
		group.bitmaps.address = bitmaps;
		group.bitmaps.count = 0;
		CHECK(!object_mesh_shader_eligible(&model.shader, TRUE), "empty bitmap block accepted");
		CHECK(!object_mesh_shader_eligible(NULL, TRUE), "missing shader accepted");
		CHECK(!object_mesh_shader_eligible(&transparent, TRUE) && !object_mesh_shader_eligible(&transparent, FALSE),
			"unsupported transparent shader accepted");
	}
	else return 2;
	return 0;
}
