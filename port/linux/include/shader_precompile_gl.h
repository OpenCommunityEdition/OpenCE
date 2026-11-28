/*
SHADER_PRECOMPILE_GL.H

Pure stateless interface between the game-side shader universe enumerator
(port/linux/game/shader_precompile.c) and the OpenGL renderer
(port/linux/src/d3d8_gl.c). No live draws, no render targets, no texture
uploads, and no engine state mutation occur during precompilation.
*/

#ifndef __HALO_SHADER_PRECOMPILE_GL_H
#define __HALO_SHADER_PRECOMPILE_GL_H

struct halo_precompile_settings
{
	int enabled;
	int per_pixel_lighting;
	int msaa_samples;
	int high_res_hud;
	int is_gles;
	int is_web;
	int atomic_counters;
};

struct halo_precompile_pixel_shader
{
	/* struct pixel_shader_definition const * (layout matches D3DPIXELSHADERDEF) */
	const void *definition;
	/* 0 = none, 1 = 2D, 2 = 3D, 3 = cube */
	unsigned char sampler_type[4];
	unsigned char alpha_kill[4];
	/* 0 = disabled, or Xbox D3DCMP_* (Halo CE uses D3DCMP_GREATER = 516 / 0x0204) */
	unsigned long alpha_test_function;
	unsigned char fog_enable;
	unsigned char coverage_alpha;
	unsigned char point_threshold;
	unsigned char ce_meter_channels;
	unsigned char per_pixel_lighting;
	unsigned char alpha_test_samples;
	unsigned char source_blend;
	unsigned char mcc_bump_attenuation;
	unsigned char count_samples;
	/* On OpenGL ES (monolithic programs), the vertex shader handles this pixel
	shader can pair with (0 denotes the fixed-function vertex shader). Ignored
	on desktop OpenGL 4.5 where vertex and fragment stages are separate shader
	objects. */
	const unsigned long *vertex_shaders;
	unsigned long vertex_shader_count;
};

/* Compiles and links the engine's fixed vertex shaders (and lit/fixed-function
variants) once at startup in a single parallel batch. */
void halo_precompile_vertex_shaders(const unsigned long *handles, unsigned long count);

/* Begins a pure stateless pixel-shader precompile batch and reports active
renderer settings. */
void halo_precompile_begin(struct halo_precompile_settings *settings);

/* Canonicalizes, deduplicates, and queues a single pixel shader for parallel
compilation (or loads its cached binary on desktop). */
void halo_precompile_pixel_shader(const struct halo_precompile_pixel_shader *spec);

/* Finishes linking and caching all queued shaders from the current batch. */
void halo_precompile_end(const char *label);

#endif /* __HALO_SHADER_PRECOMPILE_GL_H */
