#include "harness.h"
#include <math.h>

typedef unsigned long pixel32;
typedef struct { short x, y; } point2d;
typedef struct { real x, y; } real_point2d;
typedef struct { real i, j; } real_vector2d;
typedef struct { real x0, y0, x1, y1; } real_rectangle2d;
struct bitmap_data { int unused; };
struct dynamic_screen_vertex { real_point2d position, texture_coordinates; pixel32 color; };
struct rasterizer_dynamic_screen_geometry_parameters
{
	real_vector2d map_texture_scale[1], map_scale[1];
	void *meter_parameters;
	int point_sampled, framebuffer_blend_function;
	struct bitmap_data *map[1];
};
struct { struct { struct { short x0, y0, x1, y1; } window_bounds, viewport_bounds; } camera; } render;
static boolean reticle_active;
static real_point2d reticle_offset;
static short hud_draw_last_left;
static struct dynamic_screen_vertex drawn[4];
#define get_return_eip() 0
#define STACK_BUFFER_LENGTH 1
#define csmemset memset
#define fast_ftol(x) ((long)(x))
#define SHORT_MAX 32767
#define MIN(a,b) ((a)<(b)?(a):(b))
#define local_player_count() 1
#define _shader_framebuffer_blend_function_alpha_multiply_add 0
#define halo_custom_edition_hud_meter(enabled) ((void)0)
#define match_assert_stack_frame(file,line) ((void)0)

static void rasterizer_psuedo_dynamic_screen_quad_draw(
	struct rasterizer_dynamic_screen_geometry_parameters *parameters, struct dynamic_screen_vertex *vertices)
{
	memcpy(drawn, vertices, sizeof(drawn));
}

#include "geometry.inc"

static void check_reticle(real scale, boolean passenger)
{
	real_rectangle2d clip = {0, 0, 1, 1}, bounds = {-8, -6, 8, 6};
	real_vector2d xy_scale = {1, 1};
	point2d piece = {164, 120}; /* Four pixels right of the aim in viewport coordinates. */
	real aim_x = passenger ? 200 : 160, aim_y = passenger ? 100 : 120;

	reticle_active = passenger;
	passenger_camera_reticle_offset(&piece);
	hud_draw_bitmap_internal(NULL, NULL, &piece, &clip, &bounds, &xy_scale, 0, 0, scale);
	CHECK(drawn[0].position.x == aim_x - 4 * scale && drawn[2].position.x == aim_x + 12 * scale,
		"piece lost its horizontal aim at %g", scale);
	CHECK(drawn[0].position.y == aim_y - 6 * scale && drawn[2].position.y == aim_y + 6 * scale,
		"piece lost its vertical aim at %g", scale);
}

int main(void)
{
	render.camera.window_bounds.x0 = render.camera.viewport_bounds.x0 = 320;
	render.camera.window_bounds.y0 = render.camera.viewport_bounds.y0 = 240;
	render.camera.window_bounds.x1 = 640;
	render.camera.window_bounds.y1 = 480;
	reticle_offset.x = 40;
	reticle_offset.y = -20;
	check_reticle(0.5f, TRUE);
	check_reticle(1.0f, TRUE);
	check_reticle(2.0f, TRUE);
	check_reticle(2.0f, FALSE);
	return 0;
}
