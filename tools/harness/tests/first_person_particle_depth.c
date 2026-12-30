/* Three successive transparent draws share a window: an ejected casing,
a world particle, then an attached weapon effect. Record the projection
and depth range seen at each actual queue draw. */
#include "harness.h"
#include "flags.inc"

enum { _particle_datum_attached_to_local_player_bit, _particle_datum_dont_draw_third_person_bit };
enum { _point_physics_structure_collisions_bit, _shader_type_transparent_water,
	_rasterizer_profile_water, _rasterizer_profile_queued_transparents, _rasterizer_target_render_primary };
struct particle_datum { int flags, object_index, definition_index; };
struct particle_definition { struct { int index; } physics; };
struct point_physics_definition { int flags; };
static struct particle_definition particle_tag;
static struct point_physics_definition physics_tag;
#define particle_definition_get(i) (&particle_tag)
#define point_physics_definition_get(i) (&physics_tag)

struct triangle_buffer;
enum { _render_model_effect_type_none, _render_model_effect_type_active_camouflage };
static short local_model_effect_type;
#define advanced_biped_record_depth(...) ((void)0)
struct vertex_buffer { long count; };
static struct { unsigned long geometry_flags; long unique_identifier; } parameters, *local_parameters = &parameters;
static struct { long first_person_legs_unit_index; } render;

struct shader { struct { int type; } base; };
struct transparent_geometry_group { unsigned long geometry_flags; struct shader *shader; };
static struct transparent_geometry_group transparent_geometry_groups[3];
static int transparent_geometry_group_count = 3, transparent_geometry_group_index;
static short transparent_geometry_group_sorted_indices[] = {0, 1, 2};
static struct { int window_index, rasterizer_target; } global_window_parameters;
static struct { int transparent_pixel_counter_active; } rasterizer_debug_options;
static struct { float first_person_weapon_near_clip_distance, first_person_weapon_far_clip_distance; }
	rasterizer_globals = {0.01f, 10.0f};
static int lens, weapon_depth, draws;
static int lens_at_draw[3], depth_at_draw[3];
#define rasterizer_profile_begin(p) ((void)(p))
#define rasterizer_profile_end(p) ((void)(p))
#define rasterizer_transparent_geometry_groups_begin() ((void)0)
#define rasterizer_transparent_geometry_groups_end() ((void)0)
#define rasterizer_sort_external() ((void)0)
#define shader_is_water_decal(s) (0)
#define rasterizer_set_stencil_mode(mode) ((void)0)
static void viewmodel_projection_begin(void) { CHECK(lens == 0, "nested lens"); lens = 1; }
static void viewmodel_projection_end(void) { CHECK(lens == 1, "unbalanced lens"); lens = 0; }
static void rasterizer_set_frustum_z(float near_clip, float far_clip) { weapon_depth = near_clip != 0; }
static void rasterizer_transparent_geometry_group_draw(struct transparent_geometry_group *g, int pass)
{
	CHECK(draws < 3 && g == &transparent_geometry_groups[draws], "wrong group order");
	lens_at_draw[draws] = lens;
	depth_at_draw[draws++] = weapon_depth;
}

#include "under_test.inc"

int main(void)
{
	struct particle_datum p = {FLAG(_particle_datum_attached_to_local_player_bit), NONE, 0};
	byte weapon = FLAG(_build_sprites_first_person_bit);
	byte casing = weapon | FLAG(_build_sprites_world_depth_bit);

	struct vertex_buffer vertices = {12};

	render.first_person_legs_unit_index = NONE;
	parameters.unique_identifier = 17;
	rasterizer_model_record_depth(TRUE, 4, &vertices, NULL);
	CHECK(render.first_person_legs_unit_index == NONE, "another model supplied leg depth");
	parameters.geometry_flags = FLAG(_rasterizer_geometry_first_person_legs_bit);
	rasterizer_model_record_depth(FALSE, 4, &vertices, NULL);
	rasterizer_model_record_depth(TRUE, 0, &vertices, NULL);
	rasterizer_model_record_depth(TRUE, 4, NULL, NULL);
	vertices.count = 0;
	rasterizer_model_record_depth(TRUE, 4, &vertices, NULL);
	CHECK(render.first_person_legs_unit_index == NONE, "empty or non-depth-writing part counted");
	vertices.count = 12;
	rasterizer_model_record_depth(TRUE, 4, &vertices, NULL);
	CHECK(render.first_person_legs_unit_index == 17, "solid posed body did not count");
	physics_tag.flags = FLAG(_point_physics_structure_collisions_bit);
	CHECK(render_particle_sprite_flags(&p, TRUE, TRUE) == casing, "detached casing");
	CHECK(render_particle_sprite_flags(&p, TRUE, FALSE) == weapon, "no submitted body");
	CHECK(render_particle_sprite_flags(&p, FALSE, TRUE) == 0, "another split-screen player");
	p.object_index = 4;
	CHECK(render_particle_sprite_flags(&p, TRUE, TRUE) == weapon, "still attached");
	p.object_index = NONE;
	particle_tag.physics.index = NONE;
	CHECK(render_particle_sprite_flags(&p, TRUE, TRUE) == weapon, "no physics");
	particle_tag.physics.index = 0;
	physics_tag.flags = 0;
	CHECK(render_particle_sprite_flags(&p, TRUE, TRUE) == weapon, "no structure collision");
	p.flags = 0;
	CHECK(render_particle_sprite_flags(&p, TRUE, TRUE) == 0, "ordinary world particle");
	transparent_geometry_groups[0].geometry_flags = sprite_geometry_flags(casing);
	transparent_geometry_groups[1].geometry_flags = sprite_geometry_flags(0);
	transparent_geometry_groups[2].geometry_flags = sprite_geometry_flags(weapon);
	rasterizer_transparent_geometry_draw(FALSE);
	CHECK(draws == 3 && lens_at_draw[0] && !depth_at_draw[0], "casing lost weapon lens or world depth");
	CHECK(!lens_at_draw[1] && !depth_at_draw[1], "next world group inherited weapon state");
	CHECK(lens_at_draw[2] && depth_at_draw[2], "attached effect lost its weapon pass");
	CHECK(!lens && !weapon_depth, "state leaked to the next view");
	return 0;
}
