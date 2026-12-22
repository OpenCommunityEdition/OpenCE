/*
SURFACE_BLOOM.C (test)

Several lightmap draws can cover one pixel. Only the nearest one may
supply light, and the next view may have no sand at all.
*/
#include "harness.h"

typedef int BOOL;
enum { _rasterizer_target_render_primary = 0 };
struct shader { struct { struct { int material_type; } physics; } base; };
struct surface { int Data; };
static struct { struct surface back_buffer, *render_target; } device;
static struct { int rasterizer_target; } global_window_parameters;
static struct { unsigned framebuffer; } gl_state;
static struct render_target_entry { struct { int gl_width, gl_height, samples; } target; } scene;
static int bloom_active, surface_bloom_enabled, material_preparing;
static unsigned char surface_bloom_lightmap;
static int begins, ends, disposals, fail, surface;
static float gain;
#define config_boolean(name) (surface && !strcmp(name, "display.surface_bloom"))
#define config_string(name) (!strcmp(name, "display.bloom") ? preset : "")
#define xgpu_post_prepare_bloom(hdr, strength) (gain = (strength), TRUE)
#define xgpu_post_prepare_surface_bloom(hdr) (!fail)
#define xgpu_post_surface_bloom_dispose() (++disposals)
#define bind_targets(depth) (*(depth) = TRUE)
#define render_target_get(surface) (&scene)
#define xgpu_gl_state_invalidate() ((void)0)
#define xgpu_post_surface_bloom_end(keep) (++ends)

static int xgpu_post_surface_bloom_begin(unsigned framebuffer, int width, int height, int samples)
{
	CHECK(framebuffer == 7 && width == 960 && height == 540 && samples == 4, "use the scene target");
	begins++;
	return !fail;
}

#include "under_test.inc"

int main(void)
{
	struct shader sand = {{{_material_sand}}}, snow = {{{_material_snow}}}, ice = {{{_material_ice}}};

	device.render_target = &device.back_buffer;
	gl_state.framebuffer = 7;
	scene.target.gl_width = 960;
	scene.target.gl_height = 540;
	scene.target.samples = 4;
	set_bloom("default");
	CHECK(bloom_active && !surface_bloom_enabled && gain == 1.0f, "Bloom alone needs no mask");
	draw(&sand);
	surface = TRUE;
	set_bloom("strong");
	CHECK(bloom_active && surface_bloom_enabled && gain == 1.25f, "Strong includes sand");
	bloom_active = FALSE; /* A failed pass disables bloom until the settings change. */
	draw(&sand);
	set_bloom("stronger");
	CHECK(bloom_active && surface_bloom_enabled && gain == 1.50f, "Stronger includes sand");
	set_bloom("off");
	CHECK(!bloom_active && !surface_bloom_enabled && disposals == 2, "Off releases the mask");
	draw(&sand);
	fail = TRUE;
	set_bloom("default");
	CHECK(bloom_active && !surface_bloom_enabled, "ordinary bloom survives shader failure");
	draw(&sand);
	fail = FALSE;
	set_bloom("default");
	CHECK(bloom_active && surface_bloom_enabled && gain == 1.0f, "Default includes sand");
	material_preparing = TRUE;
	draw(&sand);
	material_preparing = FALSE;
	global_window_parameters.rasterizer_target = 1;
	draw(&sand);
	global_window_parameters.rasterizer_target = _rasterizer_target_render_primary;
	draw(&snow);
	draw(&ice);
	halo_surface_bloom_end();
	CHECK(!begins && !ends && !surface_bloom_lightmap, "disabled, preparation, mirror and snow views need no mask");

	draw(&sand);
	CHECK(surface_bloom_lightmap == _surface_bloom_sand, "visible sand writes its light");
	draw(&snow);
	CHECK(surface_bloom_lightmap == _surface_bloom_occluder, "foreground snow covers the sand");
	draw(&sand);
	CHECK(surface_bloom_lightmap == _surface_bloom_sand && begins == 1, "one clear per view");
	halo_surface_bloom_end();
	draw(&ice);
	halo_surface_bloom_end();
	CHECK(!surface_bloom_lightmap && ends == 1, "the next view does not inherit the output");

	surface = FALSE;
	set_bloom("stronger");
	CHECK(bloom_active && !surface_bloom_enabled && disposals == 4, "turning off sand keeps ordinary bloom");
	draw(&sand);
	surface = TRUE;
	set_bloom("default");
	fail = TRUE;
	draw(&sand);
	draw(&sand);
	halo_surface_bloom_end();
	CHECK(begins == 2 && ends == 1 && !surface_bloom_lightmap && bloom_active, "ordinary bloom survives allocation failure");
	return 0;
}
