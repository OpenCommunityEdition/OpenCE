/* Scenery decal collision indices, attachment lifetime and node-space submission. */
#include "harness.h"
#include <math.h>
#include <limits.h>

/* The engine uses signed 32-bit plane designators even in this fixture
when it is compiled natively on an LP64 host. */
#undef LONG_MAX
#undef LONG_MIN
#define LONG_MAX 2147483647L
#define LONG_MIN (-2147483647L-1L)
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define PIN(i, a, b) MIN(MAX(i, a), b)
#define SET_FLAG(flags, bit, value) ((flags) = (value) ? (flags) | FLAG(bit) : (flags) & ~FLAG(bit))
#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&((type *)(block)->address)[index])
#define _real_epsilon 0.00001f
#define REAL_MAX 3.4028235e38f
#define _error_silent 0
#define error(...) ((void)0)
#define HALO_PORT_MAXIMUM_EFFECTS 2

typedef struct { real_vector3d n; real d; } real_plane3d;
typedef unsigned short word;
typedef struct real_matrix4x3 { real scale; real_vector3d forward, left, up; real_point3d position; } real_matrix4x3;
struct tag_block { long count; void *address; };
struct bsp3d { struct tag_block planes; };
struct bsp2d { struct tag_block nodes; };
struct collision_result
{
	short type;
	long object_index, surface_index;
	short node_index, bsp_index;
	real_point3d point;
	real_plane3d plane;
	byte flags;
};
#include "definitions.inc"

struct object_datum
{
	long definition_index;
	struct { unsigned long flags; short type; } object;
};
struct collision_model { struct tag_block nodes; };
struct location { short cluster_index; };
struct decal_datum { unsigned long flags; real_point3d position; short cluster_index, layer; };
struct decal_vertex { real_point3d position; unsigned long texcoord; };
struct decal_editor_geometry;
struct decal_definition { unsigned long flags; };

static struct collision_surface surface = {0};
static real_plane3d test_planes[2] = {{{1,0,0}, 1}, {{1,0,0}, 1}};
static struct collision_edge edges[4];
static struct collision_vertex vertices[4];
static struct collision_bsp bsps[2];
static struct collision_node node;
static struct collision_model model;
static struct object_datum object;
static real_matrix4x3 matrix;
static byte permutations[MAXIMUM_REGIONS_PER_OBJECT];
static long object_index = 0x12340000;
static long decal_index = 0x56780000;
static struct decal_datum test_decal;
static struct scenery_decal_attachment scenery_decal_attachments[1];
static struct scenery_decal_effect_impact scenery_decal_effect_impacts[HALO_PORT_MAXIMUM_EFFECTS];
static boolean debug_decals;
static struct decal_globals { long locked_count; } globals;
static struct decal_globals *decal_globals = &globals;
static boolean warned_about_collision_surface_edges;
static boolean warned_about_collision_surface_index;
static boolean decal_collision_edge_vertices_reported;
static boolean enabled = TRUE, has_collision = TRUE;
static int discarded, unlinked, reinserted, submitted;
static short reinserted_cluster;
static real_point3d emitted[4];
static real emitted_u;
static byte emitted_color;
static boolean drawing;
static struct collision_result ray_hit, stock_hit;
static struct decal_definition test_definition;
static boolean decals_enabled = TRUE;
static unsigned long random_seed;
static int ray_count, created, media_created;
static short created_type;
static struct collision_result created_collision;
static real_vector3d created_velocity;
static real created_radius;
enum { MAXIMUM_COLLISION_USER_STACK_DEPTH = 8, _collision_user_decals = 1 };
static short global_current_collision_users[MAXIMUM_COLLISION_USER_STACK_DEPTH];
static short global_current_collision_user_depth = 1;
#define decal_definition_get(index) (&test_definition)
#define get_global_local_random_seed_address() (&random_seed)
static unsigned long ray_flags;
static real_point3d ray_start;
static real_vector3d ray_vector;

#define DECAL_GET(index) (&test_decal)
#define halo_decals_on_more_surfaces() (enabled)

static void *object_try_and_get_and_verify_type(long index, unsigned long type_flags)
{
	return object_index == index && TEST_FLAG(type_flags, object.object.type) ? &object : NULL;
}

static boolean collision_model_instance_new(struct collision_model_instance *instance, long index)
{
	if (!has_collision || index != object_index)
		return FALSE;
	instance->model = &model;
	instance->matrices = &matrix;
	instance->region_permutation_indices = permutations;
	instance->node_count = 1;
	return TRUE;
}

static void scenario_location_from_point(struct location *location, real_point3d const *point)
{
	location->cluster_index = point->x >= 10.0f ? 2 : 1;
}
static void decal_unlink(long index, struct decal_datum *d)
{
	CHECK(index == decal_index && d == &test_decal, "unlink wrong decal");
	unlinked++;
}
static void decal_reinsert(long index, short cluster, short layer)
{
	CHECK(index == decal_index && layer == test_decal.layer, "move wrong decal");
	reinserted++;
	test_decal.cluster_index = reinserted_cluster = cluster;
}
static void rasterizer_decal_vertices_delete(long index)
{
	CHECK(index == decal_index, "delete wrong decal");
	discarded++;
}

static real normalize3d(real_vector3d *v)
{
	real length = sqrtf(v->i*v->i + v->j*v->j + v->k*v->k);
	if (length > 0.0f)
	{
		v->i /= length;
		v->j /= length;
		v->k /= length;
	}
	return length;
}
static void point_from_line3d(real_point3d const *p, real_vector3d const *v, real t, real_point3d *out)
{
	out->x = p->x + v->i*t;
	out->y = p->y + v->j*t;
	out->z = p->z + v->k*t;
}
static void scale_vector3d(real_vector3d const *v, real t, real_vector3d *out)
{
	out->i = v->i*t;
	out->j = v->j*t;
	out->k = v->k*t;
}
static void add_vectors3d(real_vector3d const *a, real_vector3d const *b, real_vector3d *out)
{
	out->i = a->i+b->i;
	out->j = a->j+b->j;
	out->k = a->k+b->k;
}
static boolean collision_test_vector(unsigned long flags, real_point3d const *start,
	real_vector3d const *vector, long ignore, struct collision_result *collision)
{
	CHECK(ignore == NONE, "unexpected ignored object");
	ray_flags = flags;
	ray_start = *start;
	ray_vector = *vector;
	ray_count++;
	*collision = TEST_FLAG(flags, _collision_test_objects_bit) ? ray_hit : stock_hit;
	return TRUE;
}

static void decal_new_from_collision(long index, struct collision_result const *collision,
	real_vector3d const *velocity, real radius, boolean permanent, short sequence,
	struct decal_editor_geometry *editor)
{
	created++;
	created_type = collision->type;
	created_collision = *collision;
	created_velocity = *velocity;
	created_radius = radius;
}
static void decal_new_from_media_collision(long index, struct collision_result const *collision,
	real_vector3d const *velocity, real radius, boolean permanent, short sequence,
	struct decal_editor_geometry *editor)
{
	media_created++;
}

static void emit_vertex(real x, real y, real z)
{
	CHECK(drawing && submitted < 4, "unexpected vertex");
	emitted[submitted++] = (real_point3d){x, y, z};
}
#define IDirect3DDevice8_Begin(device, type) (drawing = TRUE)
#define IDirect3DDevice8_End(device) (drawing = FALSE)
#define IDirect3DDevice8_SetVertexData4ub(device, reg, r, g, b, a) (emitted_color = (r))
#define IDirect3DDevice8_SetVertexData2f(device, reg, u, v) (emitted_u = (u))
#define IDirect3DDevice8_SetVertexData4f(device, reg, x, y, z, w) emit_vertex(x, y, z)

#include "under_test.inc"

static void setup(void)
{
	int i;
	for (i = 0; i < 4; i++)
	{
		edges[i].vertex_indices[0] = i;
		edges[i].vertex_indices[1] = (i+1)%4;
		edges[i].edge_indices[0] = (i+1)%4;
		edges[i].surface_indices[0] = 0;
		edges[i].surface_indices[1] = NONE;
	}
	bsps[0].surfaces = (struct tag_block){1, &surface};
	bsps[0].edges = (struct tag_block){4, edges};
	bsps[0].vertices = (struct tag_block){4, vertices};
	bsps[0].bsp3d.planes = (struct tag_block){1, test_planes};
	bsps[1] = bsps[0];
	node.bsps = (struct tag_block){2, bsps};
	model.nodes = (struct tag_block){1, &node};
	object.definition_index = 42;
	object.object.type = _object_type_scenery;
	matrix.scale = 2.0f;
	matrix.forward.j = 1.0f;
	matrix.left.i = -1.0f;
	matrix.up.k = 1.0f;
	matrix.position.x = 3.0f;
	test_decal.flags = FLAG(_decal_scenery_bit);
	test_decal.cluster_index = 1;
	ray_hit.type = _collision_result_object;
	ray_hit.object_index = object_index;
	ray_hit.point = (real_point3d){3, 2, 0};
	ray_hit.plane = (real_plane3d){{0,1,0}, 2};
	stock_hit.type = _collision_result_structure;
}

int main(int argc, char **argv)
{
	struct scenery_decal_attachment attachment = {0};
	struct collision_bsp *bsp;
	real_matrix4x3 const *resolved;
	struct collision_result hit;
	const char *case_name;

	CHECK(argc == 2, "missing case");
	case_name = argv[1];
	setup();
	CHECK(decal_scenery_collision(&ray_hit, &attachment, &bsp, &resolved), "valid scenery hit refused");
	CHECK(bsp == &bsps[0] && resolved == &matrix, "wrong node BSP or transform");
	attachment.decal_index = decal_index;
	attachment.position.x = 1.0f;
	scenery_decal_attachments[0] = attachment;

	CASE("surface")
	{
		CHECK(decal_scenery_surface_valid(bsp, 0), "valid polygon refused");
		CHECK(!decal_scenery_surface_valid(bsp, 1), "invalid surface index accepted");
		surface.plane_designator = 1;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "invalid plane accepted");
		surface.plane_designator = 0;
		edges[1].vertex_indices[1] = 4;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "invalid vertex accepted");
		edges[1].vertex_indices[1] = 2;
		edges[1].surface_indices[0] = NONE;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "unrelated edge accepted");
		edges[1].surface_indices[0] = 0;
		edges[2].vertex_indices[0] = 1;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "discontinuous ring accepted");
		edges[2].vertex_indices[0] = 2;
		edges[2].edge_indices[0] = 1;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "open ring accepted");
	}
	else CASE("plane_designators")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,1,0}; /* inward relative to the flipped plane */

		bsp->bsp3d.planes.count = 2;
		surface.plane_designator = 1;
		CHECK(decal_scenery_surface_valid(bsp, 0), "valid nonzero plane index refused");
		surface.plane_designator = LONG_MIN | 1L;
		CHECK(decal_scenery_surface_valid(bsp, 0), "valid flipped plane refused");
		CHECK(decal_scenery_record_effect_impact(effect_index, &ray_hit), "flipped plane impact refused");
		CHECK(decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"flipped plane decal refused");
		CHECK(created == 1 && created_collision.plane.n.j == -1 && created_collision.plane.d == -2,
			"flipped plane not transformed with its normal reversed");
		surface.plane_designator = 2;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "out-of-range positive plane accepted");
		surface.plane_designator = LONG_MIN | 2L;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "out-of-range flipped plane accepted");
		surface.plane_designator = NONE;
		CHECK(!decal_scenery_surface_valid(bsp, 0), "invalid plane sentinel accepted");
	}
	else CASE("flags")
	{
		surface.flags = FLAG(_collision_surface_invisible_bit);
		CHECK(!decal_scenery_surface_valid(bsp, 0), "invisible surface accepted");
		surface.flags = FLAG(_collision_surface_two_sided_bit);
		CHECK(!decal_scenery_surface_valid(bsp, 0), "two-sided surface accepted");
		surface.flags = FLAG(_collision_surface_breakable_bit);
		CHECK(!decal_scenery_surface_valid(bsp, 0), "breakable surface accepted");
		surface.flags = FLAG(_collision_surface_climbable_bit);
		CHECK(decal_scenery_surface_valid(bsp, 0), "solid climbable surface refused");
	}
	else CASE("ray")
	{
		real_point3d origin = {2, 3, 4};
		real_vector3d velocity = {0, 0, -1};
		CHECK(decal_scenery_test_vector(&origin, &velocity, &hit), "scenery ray refused");
		CHECK((ray_flags & _collision_test_objects_all_types_flags) ==
			FLAG(_collision_test_objects_scenery_bit), "ray targets non-scenery objects");
		CHECK(TEST_FLAG(ray_flags, _collision_test_objects_bit) &&
			TEST_FLAG(ray_flags, _collision_test_structure_bit) &&
			TEST_FLAG(ray_flags, _collision_test_media_bit), "ray ignores object or occluder");
		CHECK(fabsf(ray_start.z-4.002f) < 0.00001f &&
			fabsf(ray_start.z+ray_vector.k-3.0f) < 0.00001f, "incorrect backed-up ray");
		ray_hit.type = _collision_result_structure;
		CHECK(!decal_scenery_test_vector(&origin, &velocity, &hit), "structure accepted as scenery");
		ray_hit.type = _collision_result_mesh;
		CHECK(!decal_scenery_test_vector(&origin, &velocity, &hit), "render-only mesh accepted");
		ray_hit.type = _collision_result_object;
		object.object.type = _object_type_machine;
		CHECK(!decal_scenery_test_vector(&origin, &velocity, &hit), "device accepted");
		object.object.type = _object_type_scenery;
		has_collision = FALSE;
		CHECK(!decal_scenery_test_vector(&origin, &velocity, &hit), "missing collision accepted");
	}
	else CASE("routing")
	{
		union { real_point3d point; unsigned long words[3]; } origin = {{2, 3, 4}};
		real_vector3d velocity = {0, 0, -1};

		enabled = FALSE;
		decal_new(1, &origin.point, &velocity, 1.0f, FALSE, NONE, NULL);
		CHECK(ray_count == 1 && created == 1 && created_type == _collision_result_structure &&
			!TEST_FLAG(ray_flags, _collision_test_objects_bit), "disabled setting changed the BSP path");
		enabled = TRUE;
		decal_new(1, &origin.point, &velocity, 1.0f, FALSE, NONE, NULL);
		CHECK(ray_count == 2 && created == 2 && created_type == _collision_result_object,
			"enabled setting did not choose the scenery hit");
		decal_new(1, &origin.point, &velocity, 1.0f, TRUE, NONE, NULL);
		CHECK(ray_count == 3 && created == 3 && created_type == _collision_result_structure,
			"permanent map decal targeted scenery");
		ray_hit.type = _collision_result_structure;
		decal_new(1, &origin.point, &velocity, 1.0f, FALSE, NONE, NULL);
		CHECK(ray_count == 5 && created == 4 && created_type == _collision_result_structure,
			"structure fallback lost");
		test_definition.flags = FLAG(_decal_definition_water_effect_bit);
		stock_hit.type = _collision_result_media;
		decal_new(1, &origin.point, &velocity, 1.0f, FALSE, NONE, NULL);
		CHECK(ray_count == 6 && media_created == 1 && created == 4, "water decal path changed");
		CHECK(global_current_collision_user_depth == 1, "collision usage stack unbalanced");
	}
	else CASE("attachment")
	{
		CHECK(decal_scenery_render_matrix(decal_index, &resolved) && resolved == &matrix, "attachment lost");
		enabled = FALSE;
		CHECK(!decal_scenery_render_matrix(decal_index, &resolved), "disabled scenery drawn");
		test_decal.flags = 0;
		CHECK(decal_scenery_render_matrix(decal_index, &resolved) && !resolved, "stock decal changed");
		test_decal.flags = FLAG(_decal_scenery_bit);
		enabled = TRUE;
		permutations[0] = 1;
		CHECK(!decal_scenery_render_matrix(decal_index, &resolved), "old permutation drawn");
		permutations[0] = 0;
		object_index++;
		CHECK(!decal_scenery_render_matrix(decal_index, &resolved), "replaced object drawn");
		object_index--;
		scenery_decal_attachments[0].decal_index += 0x10000;
		CHECK(!decal_scenery_render_matrix(decal_index, &resolved), "reused decal slot drawn");
	}
	else CASE("movement")
	{
		CHECK(decal_scenery_update(decal_index, &test_decal), "valid decal discarded");
		CHECK(test_decal.position.x == 3 && test_decal.position.y == 2 && !unlinked, "wrong translated/rotated position");
		matrix.position.x = 11;
		CHECK(decal_scenery_update(decal_index, &test_decal), "moved decal discarded");
		CHECK(unlinked == 1 && reinserted == 1 && reinserted_cluster == 2 &&
			test_decal.position.x == 11, "decal not moved to new cluster");
		test_decal.flags |= FLAG(_decal_locked_bit);
		globals.locked_count = 1;
		decal_scenery_discard(decal_index, &test_decal);
		CHECK(discarded == 1 && !globals.locked_count &&
			!TEST_FLAG(test_decal.flags, _decal_locked_bit), "locked attachment not discarded");
	}
	else CASE("impact")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,-1,0};
		CHECK(decal_scenery_record_effect_impact(effect_index, &ray_hit), "confirmed impact lost");
		/* Delayed event: change the object pose before generating the decal. */
		matrix.position.y = 7;
		matrix.position.x = 11;
		CHECK(decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 2.0f),
			"inward effect failed on retained collision");
		CHECK(ray_count == 0 && created == 1 && created_type == _collision_result_object, "impact cast a second ray");
		CHECK(created_collision.surface_index == ray_hit.surface_index && created_collision.object_index == object_index,
			"wrong surface or object");
		CHECK(created_collision.point.x == 11 && created_collision.point.y == 9 &&
			created_collision.plane.n.j == 1 && created_collision.plane.d == 9, "impact did not follow node pose");
		CHECK(created_radius == 2.0f && created_velocity.j == -1, "authored radius or velocity changed");
		velocity.j = -0.01f;
		CHECK(decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1.0f) &&
			ray_count == 0 && created == 2 && created_velocity.j == -0.01f, "short inward velocity lost confirmed hit");
	}
	else CASE("impact_direction")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,0,0};

		CHECK(decal_scenery_record_effect_impact(effect_index, &ray_hit), "valid impact refused");
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"zero-velocity part forced onto scenery");
		velocity.j = 1;
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"outward part forced onto scenery");
		velocity.j = 0;
		velocity.i = 1;
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"tangent part forced onto scenery");
		CHECK(!created && !ray_count, "non-projecting parts created a retained decal");

		/* A separate splatter effect which really projects into the model
		can still use the same collision. The tag's name/type is irrelevant. */
		velocity.j = -0.001f;
		CHECK(decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"grazing inward projection rejected");
		CHECK(created == 1 && ray_count == 0, "inward part did not use retained collision");
	}
	else CASE("impact_lifetime")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,-1,0};
		enabled = FALSE;
		CHECK(!decal_scenery_record_effect_impact(effect_index, &ray_hit), "disabled setting retained impact");
		enabled = TRUE;
		CHECK(decal_scenery_record_effect_impact(effect_index, &ray_hit), "valid impact refused");
		CHECK(!decal_scenery_new_from_effect_impact(effect_index + 0x10000, object_index, 0, 1, &velocity, 1),
			"reused effect slot consumed old impact");
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 1, 1, &velocity, 1), "wrong node accepted");
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index + 1, 0, 1, &velocity, 1), "wrong object accepted");
		enabled = FALSE;
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "disabled setting created impact");
		enabled = TRUE;
		test_definition.flags = FLAG(_decal_definition_water_effect_bit);
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "water decal redirected");
		test_definition.flags = 0;
		permutations[0] = 1;
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "stale permutation accepted");
		permutations[0] = 0;
		decal_scenery_forget_effect_impact(effect_index);
		CHECK(!decal_scenery_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "deleted effect retained impact");
		CHECK(!created && !ray_count, "invalid impact reached creation");
	}
	else CASE("render")
	{
		struct decal_vertex quad[4] = {{{1,0,0}, 123}, {{0,1,0}, 9}, {{0,0,1}, 9}, {{1,1,1}, 42}};
		byte color[4] = {17, 0, 0, 0};
		rasterizer_scenery_decal_draw(quad, 4, color, &matrix);
		CHECK(submitted == 4 && !drawing, "incorrect quad submission");
		CHECK(emitted[0].x == 3 && emitted[0].y == 2 && emitted[1].x == 1 &&
			emitted[2].z == 2 && emitted[3].y == 2, "node transform not applied");
		CHECK(quad[0].position.x == 1 && quad[0].position.y == 0, "cache modified");
		CHECK(emitted_color == 17 && emitted_u == 42/32767.0f, "texture or color changed");
	}
	else
		return 2;
	return 0;
}
