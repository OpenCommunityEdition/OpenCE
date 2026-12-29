/* Scenery, device and unit decal collision indices, attachment lifetime and node-space submission. */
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
#define HALO_PORT_MAXIMUM_OBJECTS_PER_MAP 2
#define csmemset memset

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
	short region_index, node_index, bsp_index;
	real_point3d point;
	real_plane3d plane;
	byte flags;
};
#include "definitions.inc"

struct object_datum
{
	long definition_index;
	struct { unsigned long flags; short type; word damage_flags; byte region_permutations[MAXIMUM_REGIONS_PER_OBJECT]; } object;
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
static struct collision_node nodes[2];
static struct collision_model model;
static struct object_datum object;
static real_matrix4x3 matrices[2];
static struct unit_datum { struct { short type; } object; struct { real active_camouflage; } unit; } test_unit;
static struct fixture_object_headers { boolean valid; } test_object_headers = {TRUE};
static struct fixture_object_headers *object_header_data = &test_object_headers;
static struct { long scene_index, first_person_legs_unit_index; } render = {1, NONE};
static long unit_decal_depth_scene_index = NONE;
static long unit_decal_depth_objects[HALO_PORT_MAXIMUM_OBJECTS_PER_MAP];
/* Only the symbols used by the real rasterizer depth hook are needed. */
enum { _rasterizer_geometry_first_person_bit, _rasterizer_geometry_first_person_legs_bit };
enum { _render_model_effect_type_none, _render_model_effect_type_active_camouflage };
static short local_model_effect_type;
static struct fixture_model_parameters { unsigned long geometry_flags; long unique_identifier; struct { real_matrix4x3 const *node_matrices; short node_matrix_count; } skinning; } model_parameters;
static struct fixture_model_parameters *local_parameters = &model_parameters;
struct vertex_buffer { long count; };
struct triangle_buffer { long count; };
enum { _decal_projection_classic, _decal_projection_basic, _decal_projection_advanced };
static int projection_mode = _decal_projection_basic;
static boolean enabled = TRUE;
static int advanced_decals_mode(void) { return enabled ? projection_mode : _decal_projection_classic; }
static boolean advanced_effect_receiver;
static unsigned int advanced_effect_calls;
static void *object_try_and_get_and_verify_type(long index, unsigned long type_flags);
static short debug_advanced_decals;
enum { _advanced_decal_debug_metal_impacts = 4 };
static boolean advanced_biped_collision_receiver(struct collision_result const *collision)
{
	return advanced_decals_mode()==_decal_projection_advanced && collision->type==_collision_result_object &&
		object_try_and_get_and_verify_type(collision->object_index,
			_object_mask_unit | _object_mask_device | _object_mask_scenery)!=NULL;
}
static struct collision_bsp *global_collision_bsp_get(void) { return &bsps[0]; }
static boolean advanced_biped_effect_impact(long e, long o, short n, long d, real_vector3d const *v, real r)
{ (void)e; (void)o; (void)n; (void)d; (void)v; (void)r; advanced_effect_calls++; return advanced_effect_receiver; }
static void advanced_biped_record_depth(long index, struct vertex_buffer const *v, struct triangle_buffer const *t, real_matrix4x3 const *m, short count)
{ (void)index; (void)v; (void)t; (void)m; (void)count; }
static long object_index = 0x12340000;
static long decal_index = 0x56780000;
static struct decal_datum test_decal;
static struct object_decal_attachment object_decal_attachments[1];
static struct object_decal_effect_impact object_decal_effect_impacts[HALO_PORT_MAXIMUM_EFFECTS];
static boolean debug_decals_verbose;
static struct decal_globals { long locked_count; } globals;
static struct decal_globals *decal_globals = &globals;
static boolean warned_about_collision_surface_edges;
static boolean warned_about_collision_surface_index;
static boolean decal_collision_edge_vertices_reported;
static boolean has_collision = TRUE;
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
#define decal_collision_projection_enabled() (advanced_decals_mode()!=_decal_projection_classic)

static void *object_try_and_get_and_verify_type(long index, unsigned long type_flags)
{
	return object_index == index && TEST_FLAG(type_flags, object.object.type) ? &object : NULL;
}

static struct unit_datum *unit_try_and_get(long index)
{
	test_unit.object.type = object.object.type;
	return object_try_and_get_and_verify_type(index, _object_mask_unit) ? &test_unit : NULL;
}

static boolean collision_model_instance_new(struct collision_model_instance *instance, long index)
{
	if (!has_collision || index != object_index)
		return FALSE;
	instance->model = &model;
	instance->matrices = &matrices[0];
	instance->region_permutation_indices = object.object.region_permutations;
	instance->node_count = (short)model.nodes.count;
	return TRUE;
}

static void scenario_location_from_point(struct location *location, real_point3d const *point)
{
	/* A simulated door pocket in solid BSP, with visible clusters on either side. */
	location->cluster_index = point->x >= 20.0f && point->x < 30.0f ? NONE :
		point->x >= 10.0f ? 2 : 1;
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
	nodes[0].bsps = (struct tag_block){2, bsps};
	model.nodes = (struct tag_block){1, nodes};
	object.definition_index = 42;
	object.object.type = _object_type_scenery;
	matrices[0].scale = 2.0f;
	matrices[0].forward.j = 1.0f;
	matrices[0].left.i = -1.0f;
	matrices[0].up.k = 1.0f;
	matrices[0].position.x = 3.0f;
	test_decal.flags = FLAG(_decal_object_bit);
	test_decal.cluster_index = 1;
	ray_hit.type = _collision_result_object;
	ray_hit.object_index = object_index;
	ray_hit.point = (real_point3d){3, 2, 0};
	ray_hit.plane = (real_plane3d){{0,1,0}, 2};
	stock_hit.type = _collision_result_structure;
}

static void setup_device_child(void)
{
	object.object.type = _object_type_machine;
	nodes[1] = nodes[0];
	nodes[1].region_index = 1;
	model.nodes.count = 2;
	matrices[1] = (real_matrix4x3){1.0f, {1,0,0}, {0,1,0}, {0,0,1}, {5,0,0}};
	ray_hit.node_index = 1;
	ray_hit.region_index = 1;
	ray_hit.point = (real_point3d){6,0,0};
	ray_hit.plane = (real_plane3d){{1,0,0}, 6};
}

int main(int argc, char **argv)
{
	struct object_decal_attachment attachment = {0};
	struct collision_bsp *bsp;
	real_matrix4x3 const *resolved;
	struct collision_result hit;
	const char *case_name;

	CHECK(argc == 2, "missing case");
	case_name = argv[1];
	setup();
	CHECK(decal_object_collision(&ray_hit, &attachment, &bsp, &resolved), "valid scenery hit refused");
	CHECK(bsp == &bsps[0] && resolved == &matrices[0], "wrong node BSP or transform");
	attachment.decal_index = decal_index;
	attachment.position.x = 1.0f;
	attachment.normal.i = 1.0f;
	object_decal_attachments[0] = attachment;

	CASE("surface")
	{
		CHECK(decal_object_surface_valid(bsp, 0), "valid polygon refused");
		CHECK(!decal_object_surface_valid(bsp, 1), "invalid surface index accepted");
		surface.plane_designator = 1;
		CHECK(!decal_object_surface_valid(bsp, 0), "invalid plane accepted");
		surface.plane_designator = 0;
		edges[1].vertex_indices[1] = 4;
		CHECK(!decal_object_surface_valid(bsp, 0), "invalid vertex accepted");
		edges[1].vertex_indices[1] = 2;
		edges[1].surface_indices[0] = NONE;
		CHECK(!decal_object_surface_valid(bsp, 0), "unrelated edge accepted");
		edges[1].surface_indices[0] = 0;
		edges[2].vertex_indices[0] = 1;
		CHECK(!decal_object_surface_valid(bsp, 0), "discontinuous ring accepted");
		edges[2].vertex_indices[0] = 2;
		edges[2].edge_indices[0] = 1;
		CHECK(!decal_object_surface_valid(bsp, 0), "open ring accepted");
	}
	else CASE("plane_designators")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,1,0}; /* inward relative to the flipped plane */

		bsp->bsp3d.planes.count = 2;
		surface.plane_designator = 1;
		CHECK(decal_object_surface_valid(bsp, 0), "valid nonzero plane index refused");
		surface.plane_designator = LONG_MIN | 1L;
		CHECK(decal_object_surface_valid(bsp, 0), "valid flipped plane refused");
		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "flipped plane impact refused");
		CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"flipped plane decal refused");
		CHECK(created == 1 && created_collision.plane.n.j == -1 && created_collision.plane.d == -2,
			"flipped plane not transformed with its normal reversed");
		surface.plane_designator = 2;
		CHECK(!decal_object_surface_valid(bsp, 0), "out-of-range positive plane accepted");
		surface.plane_designator = LONG_MIN | 2L;
		CHECK(!decal_object_surface_valid(bsp, 0), "out-of-range flipped plane accepted");
		surface.plane_designator = NONE;
		CHECK(!decal_object_surface_valid(bsp, 0), "invalid plane sentinel accepted");
	}
	else CASE("flags")
	{
		surface.flags = FLAG(_collision_surface_invisible_bit);
		CHECK(!decal_object_surface_valid(bsp, 0), "invisible surface accepted");
		surface.flags = FLAG(_collision_surface_two_sided_bit);
		CHECK(!decal_object_surface_valid(bsp, 0), "two-sided surface accepted");
		surface.flags = FLAG(_collision_surface_breakable_bit);
		CHECK(!decal_object_surface_valid(bsp, 0), "breakable surface accepted");
		surface.flags = FLAG(_collision_surface_climbable_bit);
		CHECK(decal_object_surface_valid(bsp, 0), "solid climbable surface refused");
	}
	else CASE("ray")
	{
		real_point3d origin = {2, 3, 4};
		real_vector3d velocity = {0, 0, -1};
		CHECK(decal_object_test_vector(&origin, &velocity, &hit), "scenery ray refused");
		CHECK((ray_flags & _collision_test_objects_all_types_flags) ==
			(FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_objects_machines_bit) |
			FLAG(_collision_test_objects_controls_bit) | FLAG(_collision_test_objects_light_fixtures_bit) |
			FLAG(_collision_test_objects_vehicles_bit)),
			"ray targets unsupported objects or omits devices or units");
		CHECK(TEST_FLAG(ray_flags, _collision_test_objects_bit) &&
			TEST_FLAG(ray_flags, _collision_test_structure_bit) &&
			TEST_FLAG(ray_flags, _collision_test_media_bit), "ray ignores object or occluder");
		CHECK(fabsf(ray_start.z-4.002f) < 0.00001f &&
			fabsf(ray_start.z+ray_vector.k-3.0f) < 0.00001f, "incorrect backed-up ray");
		ray_hit.type = _collision_result_structure;
		CHECK(!decal_object_test_vector(&origin, &velocity, &hit), "structure accepted as scenery");
		ray_hit.type = _collision_result_mesh;
		CHECK(!decal_object_test_vector(&origin, &velocity, &hit), "render-only mesh accepted");
		ray_hit.type = _collision_result_object;
		object.object.type = _object_type_weapon;
		CHECK(!decal_object_test_vector(&origin, &velocity, &hit), "weapon accepted");
		object.object.type = _object_type_scenery;
		has_collision = FALSE;
		CHECK(!decal_object_test_vector(&origin, &velocity, &hit), "missing collision accepted");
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
		CHECK(decal_object_render_matrix(decal_index, &resolved) && resolved == &matrices[0], "attachment lost");
		enabled = FALSE;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "disabled scenery drawn");
		test_decal.flags = 0;
		CHECK(decal_object_render_matrix(decal_index, &resolved) && !resolved, "stock decal changed");
		test_decal.flags = FLAG(_decal_object_bit);
		enabled = TRUE;
		object.object.region_permutations[0] = 1;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "old permutation drawn");
		object.object.region_permutations[0] = 0;
		object_index++;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "replaced object drawn");
		object_index--;
		object_decal_attachments[0].decal_index += 0x10000;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "reused decal slot drawn");
	}
	else CASE("movement")
	{
		CHECK(decal_object_update(decal_index, &test_decal), "valid decal discarded");
		CHECK(test_decal.position.x == 3 && test_decal.position.y == 2 && !unlinked, "wrong translated/rotated position");
		matrices[0].position.x = 11;
		CHECK(decal_object_update(decal_index, &test_decal), "moved decal discarded");
		CHECK(unlinked == 1 && reinserted == 1 && reinserted_cluster == 2 &&
			test_decal.position.x == 11, "decal not moved to new cluster");
		test_decal.flags |= FLAG(_decal_locked_bit);
		globals.locked_count = 1;
		decal_object_discard(decal_index, &test_decal);
		CHECK(discarded == 1 && !globals.locked_count &&
			!TEST_FLAG(test_decal.flags, _decal_locked_bit), "locked attachment not discarded");
	}
	else CASE("bsp_transition")
	{
		/* A disconnected decal's saved world point can match the new pose,
		but it still needs to be linked to the new BSP's clusters. */
		CHECK(decal_object_update(decal_index, &test_decal), "initial object decal invalid");
		test_decal.cluster_index = NONE;
		CHECK(decal_object_update(decal_index, &test_decal) && reinserted_cluster == 1 && reinserted == 1,
			"unchanged object not reattached after BSP switch");
		test_decal.cluster_index = NONE;
		matrices[0].position.x = 25;
		CHECK(decal_object_update(decal_index, &test_decal) && object_decal_attachments[0].hidden_in_structure,
			"valid object in unloaded/solid BSP lost its decal");
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "unlocated decal drawn");
		matrices[0].position.x = 11;
		CHECK(decal_object_update(decal_index, &test_decal) && reinserted_cluster == 2 &&
			!object_decal_attachments[0].hidden_in_structure, "object decal not restored in new cluster");
		object_index++;
		CHECK(!decal_object_update(decal_index, &test_decal), "stale object persisted after BSP switch");
	}
	else CASE("impact")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,-1,0};
		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "confirmed impact lost");
		/* Delayed event: change the object pose before generating the decal. */
		matrices[0].position.y = 7;
		matrices[0].position.x = 11;
		CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 2.0f),
			"inward effect failed on retained collision");
		CHECK(ray_count == 0 && created == 1 && created_type == _collision_result_object, "impact cast a second ray");
		CHECK(created_collision.surface_index == ray_hit.surface_index && created_collision.object_index == object_index,
			"wrong surface or object");
		CHECK(created_collision.point.x == 11 && created_collision.point.y == 9 &&
			created_collision.plane.n.j == 1 && created_collision.plane.d == 9, "impact did not follow node pose");
		CHECK(created_radius == 2.0f && created_velocity.j == -1, "authored radius or velocity changed");
		velocity.j = -0.01f;
		CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1.0f) &&
			ray_count == 0 && created == 2 && created_velocity.j == -0.01f, "short inward velocity lost confirmed hit");
	}
	else CASE("impact_direction")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,0,0};

		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "valid impact refused");
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"zero-velocity part forced onto scenery");
		velocity.j = 1;
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"outward part forced onto scenery");
		velocity.j = 0;
		velocity.i = 1;
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"tangent part forced onto scenery");
		CHECK(!created && !ray_count, "non-projecting parts created a retained decal");

		/* A separate splatter effect which really projects into the model
		can still use the same collision. The tag's name/type is irrelevant. */
		velocity.j = -0.001f;
		CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
			"grazing inward projection rejected");
		CHECK(created == 1 && ray_count == 0, "inward part did not use retained collision");
	}
	else CASE("impact_lifetime")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,-1,0};
		enabled = FALSE;
		CHECK(!decal_object_record_effect_impact(effect_index, &ray_hit), "disabled setting retained impact");
		enabled = TRUE;
		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "valid impact refused");
		CHECK(!decal_object_new_from_effect_impact(effect_index + 0x10000, object_index, 0, 1, &velocity, 1),
			"reused effect slot consumed old impact");
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 1, 1, &velocity, 1), "wrong node accepted");
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index + 1, 0, 1, &velocity, 1), "wrong object accepted");
		enabled = FALSE;
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "disabled setting created impact");
		enabled = TRUE;
		test_definition.flags = FLAG(_decal_definition_water_effect_bit);
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "water decal redirected");
		test_definition.flags = 0;
		object.object.region_permutations[0] = 1;
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "stale permutation accepted");
		object.object.region_permutations[0] = 0;
		decal_object_forget_effect_impact(effect_index);
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1), "deleted effect retained impact");
		CHECK(!created && !ray_count, "invalid impact reached creation");
	}
	else CASE("object_types")
	{
		short type;
		real_vector3d velocity = {0,-1,0};
		real_point3d origin = ray_hit.point;
		long effect_index = 0x12340001;
		for (type = 0; type < NUMBER_OF_OBJECT_TYPES; type++)
		{
			boolean eligible = type == _object_type_scenery || type == _object_type_machine ||
				type == _object_type_control || type == _object_type_light_fixture ||
				type == _object_type_vehicle;
			object.object.type = type;
			CHECK(decal_object_test_vector(&origin, &velocity, &hit) == eligible,
				"incorrect object type eligibility in ray");
			CHECK(decal_object_record_effect_impact(effect_index, &ray_hit) == eligible,
				"incorrect object type eligibility in effect");
			if (eligible)
			{
				int rays_before = ray_count;
				CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 0, 1, &velocity, 1),
					"supported type could not project impact");
				CHECK(ray_count == rays_before && created_collision.object_index == object_index,
					"retained effect cast a second ray");
				decal_object_forget_effect_impact(effect_index);
			}
		}
		CHECK(created == 5, "unexpected number of supported object types");
	}
	else CASE("device_movement")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {-1,0,0};
		struct decal_vertex quad[4] = {{{1,0,0}, 123}, {{1,1,0}, 9}, {{1,0,1}, 9}, {{1,1,1}, 42}};
		byte color[4] = {17, 0, 0, 0};
		setup_device_child();
		CHECK(decal_object_collision(&ray_hit, &attachment, &bsp, &resolved) &&
			resolved == &matrices[1], "door did not resolve its moving collision node");
		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "door collision not retained");
		attachment.decal_index = decal_index;
		attachment.position = (real_point3d){1,0,0};
		attachment.normal = (real_vector3d){1,0,0};
		object_decal_attachments[0] = attachment;
		CHECK(decal_object_update(decal_index, &test_decal) && test_decal.position.x == 6,
			"door attachment initialized at wrong world point");

		/* The child turns 90 degrees and slides across a cluster boundary;
		the root remains stationary. Delayed impact parts follow the child too. */
		matrices[1] = (real_matrix4x3){1.0f, {0,1,0}, {-1,0,0}, {0,0,1}, {11,4,0}};
		velocity = (real_vector3d){0,-1,0};
		CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 1, 1, &velocity, 1) &&
			created == 1 && ray_count == 0 && created_collision.point.x == 11 &&
			created_collision.point.y == 5 && created_collision.plane.n.j == 1,
			"delayed device effect failed to follow animated node");
		CHECK(decal_object_update(decal_index, &test_decal) && test_decal.position.x == 11 &&
			test_decal.position.y == 5 && reinserted == 1 && reinserted_cluster == 2,
			"door decal did not follow animation across clusters");
		CHECK(decal_object_render_matrix(decal_index, &resolved) && resolved == &matrices[1],
			"door decal resolved the wrong render matrix");
		rasterizer_object_decal_draw(quad, 4, color, resolved);
		CHECK(submitted == 4 && emitted[0].x == 11 && emitted[0].y == 5 &&
			emitted[1].x == 10 && emitted[1].y == 5 && quad[0].position.x == 1,
			"moving door quad did not follow child pose or cache was modified");

		/* A wall pocket is not a deletion of the device. Do not draw the decal
		while it is inside solid geometry; when it emerges, reinsert it. */
		matrices[1].position.x = 25;
		CHECK(decal_object_update(decal_index, &test_decal) &&
			!decal_object_render_matrix(decal_index, &resolved) && discarded == 0,
			"door decal was discarded or rendered in solid BSP");
		CHECK(decal_object_update(decal_index, &test_decal) && discarded == 0,
			"stationary concealed door decal discarded");
		matrices[1].position.x = 4;
		CHECK(decal_object_update(decal_index, &test_decal) &&
			decal_object_render_matrix(decal_index, &resolved) && resolved == &matrices[1] &&
			test_decal.cluster_index == 1 && reinserted == 2 && discarded == 0,
			"door decal did not reappear after emerging from wall");
	}
	else CASE("device_lifetime")
	{
		setup_device_child();
		CHECK(decal_object_collision(&ray_hit, &attachment, &bsp, &resolved),
			"valid device hit refused");
		attachment.decal_index = decal_index;
		attachment.position = (real_point3d){1,0,0};
		attachment.normal = (real_vector3d){1,0,0};
		object_decal_attachments[0] = attachment;
		object.object.region_permutations[1] = 1;
		CHECK(!decal_object_update(decal_index, &test_decal), "stale device permutation retained");
		object.object.region_permutations[1] = 0;
		enabled = FALSE;
		CHECK(!decal_object_update(decal_index, &test_decal), "disabled setting retained device decal");
		enabled = TRUE;
		object.object.flags = FLAG(_object_invisible_bit);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "hidden device rendered decal");
		object.object.flags = FLAG(_object_no_collisions_bit);
		CHECK(!decal_object_update(decal_index, &test_decal), "disabled collision retained device decal");
		object.object.flags = FLAG(_object_forge_phased_bit);
		CHECK(!decal_object_update(decal_index, &test_decal), "phased device retained decal");
		object.object.flags = 0;
		has_collision = FALSE;
		CHECK(!decal_object_update(decal_index, &test_decal), "missing collision model retained decal");
		has_collision = TRUE;
		model.nodes.count = 1;
		CHECK(!decal_object_update(decal_index, &test_decal), "missing child node retained decal");
		model.nodes.count = 2;
		object_index++;
		CHECK(!decal_object_update(decal_index, &test_decal), "reused device datum retained decal");
		object_index--;
		object.object.type = _object_type_control;
		CHECK(!decal_object_update(decal_index, &test_decal), "changed object type retained decal");
		object.object.type = _object_type_machine;
		CHECK(decal_object_update(decal_index, &test_decal), "unchanged valid device refused");
	}
	else CASE("metal_debug_receiver")
	{
		real_vector3d velocity = {0,-1,0};
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,1.f);
		CHECK(!created,"Basic created metal test decal");
		projection_mode=_decal_projection_advanced;
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,1.f);
		CHECK(!created,"normal mode created metal test decal");
		debug_advanced_decals=_advanced_decal_debug_metal_impacts;
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,1.f);
		CHECK(created==1 && created_type==_collision_result_object && ray_count==0,"valid scenery hit not retained");
		object.object.type=_object_type_vehicle;
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,1.f);
		CHECK(created==2,"vehicle hit excluded");
		object.object.type=_object_type_weapon;
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,1.f);
		CHECK(created==2,"invalid receiver accepted");
		object.object.type=_object_type_biped;
		
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,.5f);
		CHECK(created==3 && created_radius==.5f,"biped render receiver excluded");
		test_definition.flags=FLAG(_decal_definition_water_effect_bit);
		decal_debug_impact_from_collision(1,&ray_hit,&velocity,1.f);
		CHECK(created==3,"water decal submitted to biped");
		test_definition.flags=0;
		decal_debug_impact_from_collision(1,&stock_hit,&velocity,1.f);
		CHECK(created==4 && created_type==_collision_result_structure && ray_count==0,"structure hit not retained");
		stock_hit.surface_index=NONE;
		decal_debug_impact_from_collision(1,&stock_hit,&velocity,1.f);
		CHECK(created==4,"invalid structure surface accepted");
		stock_hit.type=_collision_result_media;
		decal_debug_impact_from_collision(1,&stock_hit,&velocity,1.f);
		CHECK(created==4,"media received test decal");
	}
	else CASE("mode_routing")
	{
		real_vector3d velocity={0,-1,0};
		long effect_index=0x12340001;
		CHECK(decal_object_record_effect_impact(effect_index,&ray_hit),"Basic impact not recorded");
		CHECK(decal_object_render_matrix(decal_index,&resolved),"Basic collision mark not visible");
		projection_mode=_decal_projection_advanced;
		CHECK(!decal_object_render_matrix(decal_index,&resolved) &&
			!decal_object_update(decal_index,&test_decal),"Advanced retained a Basic collision mark");
		decal_object_discard(decal_index,&test_decal);
		CHECK(discarded==1,"incompatible mark not discarded");
		CHECK(!decal_object_collision(&ray_hit,&attachment,&bsp,&resolved) &&
			!decal_object_record_effect_impact(effect_index,&ray_hit),"Advanced allocated a stock attachment");
		CHECK(!decal_object_new_from_effect_impact(effect_index,object_index,0,1,&velocity,1.f) &&
			advanced_effect_calls==1 && !created,"failed Advanced impact fell back to Basic");
		advanced_effect_receiver=TRUE;
		CHECK(decal_object_new_from_effect_impact(effect_index,object_index,0,1,&velocity,1.f) &&
			advanced_effect_calls==2 && !created,"Advanced effect not routed to render receiver");
		CHECK(decal_object_test_vector(&ray_hit.point,&velocity,&hit),"Advanced object ray rejected scenery");
		test_decal.flags=0;
		CHECK(decal_object_render_matrix(decal_index,&resolved) && !resolved,"Advanced hid a structure decal");
		projection_mode=_decal_projection_basic;
		CHECK(decal_object_collision(&ray_hit,&attachment,&bsp,&resolved),"Basic collision path not restored");
	}
	else CASE("biped_exclusion")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {0,-1,0};

		object.object.type = _object_type_biped;
		CHECK(!decal_object_test_vector(&ray_hit.point, &velocity, &hit), "biped ray accepted");
		CHECK(!decal_object_record_effect_impact(effect_index, &ray_hit), "biped projectile impact accepted");
		CHECK(!decal_object_collision(&ray_hit, &attachment, &bsp, &resolved), "biped collision accepted");
		decal_unit_record_model_depth(object_index);
		CHECK(!decal_unit_model_depth_drawn(object_index), "biped collision decal depth marked");
		/* An effect aimed at nearby level geometry still uses the classic path. */
		decal_new(1, &ray_hit.point, &velocity, 1.0f, FALSE, NONE, NULL);
		CHECK(created == 1 && created_type == _collision_result_structure, "biped prevented the BSP fallback");
	}
	else CASE("unit_movement")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {-1,0,0};
		struct decal_vertex quad[4] = {{{1,0,0}, 123}, {{1,1,0}, 9}, {{1,0,1}, 9}, {{1,1,1}, 42}};
		byte color[4] = {17,0,0,0};
		setup_device_child();
		object.object.type = _object_type_vehicle;
		CHECK(decal_object_collision(&ray_hit, &attachment, &bsp, &resolved) &&
			resolved == &matrices[1], "vehicle did not resolve animated collision node");
		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "vehicle hit not retained");
		attachment.decal_index = decal_index;
		attachment.position = (real_point3d){1,0,0};
		attachment.normal = (real_vector3d){1,0,0};
		object_decal_attachments[0] = attachment;
		CHECK(decal_object_update(decal_index, &test_decal) && test_decal.position.x == 6,
			"vehicle decal world point incorrect");

		matrices[1] = (real_matrix4x3){1.0f, {0,1,0}, {-1,0,0}, {0,0,1}, {11,4,0}};
		velocity = (real_vector3d){0,-1,0};
		CHECK(decal_object_new_from_effect_impact(effect_index, object_index, 1, 1, &velocity, 1) &&
			created == 1 && ray_count == 0 && created_collision.point.x == 11 &&
			created_collision.point.y == 5 && created_collision.plane.n.j == 1,
			"delayed unit effect failed to follow animated node");
		CHECK(decal_object_update(decal_index, &test_decal) && test_decal.position.x == 11 &&
			test_decal.position.y == 5 && reinserted == 1 && reinserted_cluster == 2,
			"unit decal failed to follow pose across clusters");
		decal_unit_record_model_depth(object_index);
		CHECK(decal_object_render_matrix(decal_index, &resolved) && resolved == &matrices[1],
			"wrong animated unit matrix");
		rasterizer_object_decal_draw(quad, 4, color, resolved);
		CHECK(submitted == 4 && emitted[0].x == 11 && emitted[0].y == 5 &&
			emitted[1].x == 10 && emitted[1].y == 5 && quad[0].position.x == 1,
			"unit quad did not follow animated node");

		matrices[1].position.x = 25;
		CHECK(decal_object_update(decal_index, &test_decal) &&
			!decal_object_render_matrix(decal_index, &resolved) && discarded == 0,
			"unit decal lost or drawn in solid BSP");
		matrices[1].position.x = 4;
		CHECK(decal_object_update(decal_index, &test_decal) &&
			decal_object_render_matrix(decal_index, &resolved) && reinserted == 2 && discarded == 0,
			"unit decal failed to reappear");
	}
	else CASE("unit_visibility")
	{
		struct vertex_buffer buffer = {3};
		object.object.type = _object_type_vehicle;
		CHECK(decal_object_collision(&ray_hit, &attachment, &bsp, &resolved), "valid vehicle hit refused");
		attachment.decal_index = decal_index;
		object_decal_attachments[0] = attachment;
		model_parameters.unique_identifier = object_index;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "undrawn unit decal visible");
		model_parameters.unique_identifier = 0;
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "unsalted non-object model marked");
		model_parameters.unique_identifier = object_index;
		test_object_headers.valid = FALSE;
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "invalid object array marked");
		test_object_headers.valid = TRUE;
		rasterizer_model_record_depth(FALSE, 1, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "non-depth-writing unit marked");
		rasterizer_model_record_depth(TRUE, 0, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "empty unit model marked");
		model_parameters.geometry_flags = FLAG(_rasterizer_geometry_first_person_bit);
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "first-person model marked");
		model_parameters.geometry_flags = FLAG(_rasterizer_geometry_first_person_legs_bit);
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(render.first_person_legs_unit_index == object_index &&
			!decal_object_render_matrix(decal_index, &resolved), "first-person legs affected by normal decals");
		model_parameters.geometry_flags = 0;
		local_model_effect_type = _render_model_effect_type_active_camouflage;
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "camouflage path marked");
		local_model_effect_type = _render_model_effect_type_none;
		test_unit.unit.active_camouflage = 0.5f;
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "camouflaged unit decal visible");
		CHECK(decal_object_update(decal_index, &test_decal), "cloaking deleted valid decal");
		test_unit.unit.active_camouflage = 0;
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(decal_object_render_matrix(decal_index, &resolved) && resolved == &matrices[0],
			"visible vehicle decal refused");
		render.scene_index++;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "previous view leaked unit decal");
		/* A new object reusing that slot must have been drawn in this view. */
		object_index += 0x10000;
		object_decal_attachments[0].object_index = object_index;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "reused unit slot visible");
		model_parameters.unique_identifier = object_index;
		rasterizer_model_record_depth(TRUE, 1, &buffer, NULL);
		CHECK(decal_object_render_matrix(decal_index, &resolved), "subsequent visible unit refused");
		enabled = FALSE;
		CHECK(!decal_object_render_matrix(decal_index, &resolved), "disabled unit rendered");
	}
	else CASE("unit_lifetime")
	{
		long effect_index = 0x12340001;
		real_vector3d velocity = {-1,0,0};
		setup_device_child();
		object.object.type = _object_type_vehicle;
		/* Both render selections clamp to the same collision BSP. */
		nodes[1].bsps.count = 1;
		CHECK(decal_object_collision(&ray_hit, &attachment, &bsp, &resolved), "valid unit hit refused");
		CHECK(decal_object_record_effect_impact(effect_index, &ray_hit), "valid unit impact not retained");
		attachment.decal_index = decal_index;
		object_decal_attachments[0] = attachment;
		object.object.damage_flags = FLAG(_object_dead_bit);
		CHECK(decal_object_update(decal_index, &test_decal), "valid corpse collision lost");
		object.object.region_permutations[1] = 1;
		CHECK(!decal_object_update(decal_index, &test_decal), "changed region with same BSP retained");
		CHECK(!decal_object_new_from_effect_impact(effect_index, object_index, 1, 1, &velocity, 1),
			"delayed unit impact retained destroyed region");
		object.object.region_permutations[1] = 0;
		ray_hit.region_index = 0;
		CHECK(!decal_object_collision(&ray_hit, &attachment, &bsp, &resolved), "mismatched collision region accepted");
		ray_hit.region_index = NONE;
		ray_hit.node_index = NONE;
		ray_hit.bsp_index = NONE;
		CHECK(!decal_object_collision(&ray_hit, &attachment, &bsp, &resolved), "physics-only vehicle hit accepted");
		object_index += 0x10000;
		CHECK(!decal_object_update(decal_index, &test_decal), "deleted unit slot retained");
	}
	else CASE("render")
	{
		struct decal_vertex quad[4] = {{{1,0,0}, 123}, {{0,1,0}, 9}, {{0,0,1}, 9}, {{1,1,1}, 42}};
		byte color[4] = {17, 0, 0, 0};
		rasterizer_object_decal_draw(quad, 4, color, &matrices[0]);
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
