/*
SHADER_PRECOMPILE.C

Pure, read-only shader precompiler for Halo CE (Pillar 3).

Instead of running Halo's live renderer on synthetic frames (which mutates
render targets, texture caches, stencil/fog state, and per-frame caches),
this module enumerates the exact set of NV2A pixel shader configurations
reachable on the current map:

  1. Vertex shaders: all 67 engine vertex shaders (plus lit/fixed-function
     variants) compiled once at startup in a single parallel batch.
  2. Fixed engine passes: every hardcoded pixel shader across environment
     lighting/fog, water, glass, meter, plasma, Cortana depth, effects,
     decals, shadows, fog screen, detail objects, sun glows, active
     camouflage, screen effects/flash, HUD meters & quads, motion sensor,
     text, widgets, and the loading screen.
  3. Map shader tags: a single read-only walk of SHADER_DEFINITION_TAG across
     all BSPs loaded with the map ('senv', 'soso', 'schi'/'scex', 'sotr'),
     calling the pure combiner preprocessors directly and applying the exact
     runtime fog/fade/sky/MCC combiner stage rules.

On desktop OpenGL 4.5 (Separate Shader Objects), each unique canonical pixel
shader is a single independent fragment program cached on disk, eliminating
the V x F cross-product completely. On OpenGL ES / WebGL, each spec passes
only the exact vertex shader handles that draw site can bind.
*/

#include "cseries.h"
#include "cseries/errors.h"
#include "cache/cache_files.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/shader_transparent_chicago_preprocessor.h"
#include "mcc_cache.h"
#include "shader_precompile_gl.h"
#include "shader_precompile.h"

#include <stddef.h>

/* ---------- external pure preprocessor */

boolean shader_transparent_generic_create(
	struct shader *shader,
	struct pixel_shader_definition *pixel_shader);

/* ---------- constants */

enum
{
	/* Xbox D3D8 uses OpenGL comparison enums (port/include/xdk/xdk_pdb.h) */
	PRECOMPILE_D3DCMP_GREATER = 516,
};

enum
{
	PRECOMPILE_SHADER_TYPE_ENVIRONMENT = 3,
	PRECOMPILE_SHADER_TYPE_MODEL = 4,
	PRECOMPILE_SHADER_TYPE_TRANSPARENT_GENERIC = 5,
	PRECOMPILE_SHADER_TYPE_TRANSPARENT_CHICAGO = 6,
	PRECOMPILE_SHADER_TYPE_TRANSPARENT_WATER = 7,
	PRECOMPILE_SHADER_TYPE_TRANSPARENT_GLASS = 8,
	PRECOMPILE_SHADER_TYPE_TRANSPARENT_METER = 9,
	PRECOMPILE_SHADER_TYPE_TRANSPARENT_PLASMA = 10,
};

struct precompile_map_features
{
	boolean is_main_menu;
	boolean has_senv;
	boolean has_swat;
	boolean has_sgla;
	boolean has_smet;
	boolean has_spla;
	boolean has_deca;
	boolean has_dobj;
	boolean has_fog;
	boolean has_lens;
	boolean has_effe;
};

enum
{
	PRECOMPILE_SENV_ALPHA_TESTED_BIT = 0,
	PRECOMPILE_SENV_BUMP_IS_SPECULAR_MASK_BIT = 1,
	PRECOMPILE_SENV_TRUE_ATMOSPHERIC_FOG_BIT = 2,
};

enum
{
	PRECOMPILE_SENV_SPECULAR_OVERBRIGHT_BIT = 0,
	PRECOMPILE_SENV_SPECULAR_EXTRA_SHINY_BIT = 1,
	PRECOMPILE_SENV_SPECULAR_LIGHTMAP_BIT = 2,
};

enum
{
	PRECOMPILE_SENV_REFLECTION_DYNAMIC_MIRROR_BIT = 0,
};

enum
{
	PRECOMPILE_SENV_REFLECTION_BUMPED_CUBE_MAP = 0,
	PRECOMPILE_SENV_REFLECTION_FLAT_CUBE_MAP = 1,
	PRECOMPILE_SENV_REFLECTION_BUMPED_RADIOSITY = 2,
};

enum
{
	PRECOMPILE_SENV_TYPE_NORMAL = 0,
	PRECOMPILE_SENV_TYPE_BLENDED = 1,
	PRECOMPILE_SENV_TYPE_BLENDED_BASE_SPECULAR = 2,
	PRECOMPILE_NUMBER_OF_SENV_TYPES = 3,
};

enum
{
	PRECOMPILE_DETAIL_DOUBLE_BIASED_MULTIPLY = 0,
	PRECOMPILE_DETAIL_MULTIPLY = 1,
	PRECOMPILE_DETAIL_DOUBLE_BIASED_ADD = 2,
	PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS = 3,
};

enum
{
	PRECOMPILE_SOSO_DETAIL_AFTER_REFLECTION_BIT = 0,
	PRECOMPILE_SOSO_TWO_SIDED_BIT = 1,
	PRECOMPILE_SOSO_NOT_ALPHA_TESTED_BIT = 2,
	PRECOMPILE_SOSO_ALPHA_BLENDED_DECAL_BIT = 3,
	PRECOMPILE_SOSO_TRUE_ATMOSPHERIC_FOG_BIT = 4,
	PRECOMPILE_NUMBER_OF_DETAIL_MASKS = 9,
};

enum
{
	PRECOMPILE_TRANSPARENT_ALPHA_TESTED_BIT = 0,
	PRECOMPILE_TRANSPARENT_FIRST_MAP_SCREENSPACE_BIT = 3,
	PRECOMPILE_MAXIMUM_GENERIC_STAGES = 7,
	PRECOMPILE_MAXIMUM_CHICAGO_MAPS = 4,
};

enum
{
	PRECOMPILE_BLEND_ALPHA_BLEND = 0,
	PRECOMPILE_BLEND_MULTIPLY = 1,
	PRECOMPILE_BLEND_DOUBLE_MULTIPLY = 2,
	PRECOMPILE_BLEND_ADD = 3,
	PRECOMPILE_BLEND_REVERSE_SUBTRACT = 4,
	PRECOMPILE_BLEND_MIN = 5,
	PRECOMPILE_BLEND_MAX = 6,
	PRECOMPILE_BLEND_ALPHA_MULTIPLY_ADD = 7,
};

enum
{
	PRECOMPILE_FADE_NONE = 0,
	PRECOMPILE_FADE_PERPENDICULAR = 1,
	PRECOMPILE_FADE_PARALLEL = 2,
};

/* ---------- read-only tag views (verified by compile-time offset asserts) */

struct precompile_senv_diffuse
{
	word flags;
	short pad02;
	byte reserved04[0x18];
	struct tag_reference base_map;
	byte reserved2C[0x18];
	short detail_map_function;
	short pad46;
	real primary_detail_map_scale;
	struct tag_reference primary_detail_map;
	real secondary_detail_map_scale;
	struct tag_reference secondary_detail_map;
	byte reserved70[0x18];
	short micro_detail_map_function;
	short pad8A;
	real micro_detail_map_scale;
	struct tag_reference micro_detail_map;
	real_rgb_color material_color;
	byte reservedAC[0xC];
	real bump_map_scale;
	struct tag_reference bump_map;
	real_vector2d runtime_bump_map_scale;
	byte reservedD4[0x40];
};

struct precompile_senv_self_illumination
{
	word flags;
	short pad02;
	byte reserved04[0xCC];
	real map_scale;
	struct tag_reference map;
};

struct precompile_senv_specular
{
	word flags;
	short type;
	long unused04[4];
	real brightness;
	byte reserved18[0x3C];
};

struct precompile_senv_reflection
{
	word flags;
	short type;
	real lightmap_brightness_scale;
	long unused1[7];
	real view_perpendicular_brightness;
	real view_parallel_brightness;
	long unused2[4];
	real mirror_index_of_refraction;
	real mirror_depth;
	long unused3[4];
	struct tag_reference cube_map;
	long unused4[4];
};

struct precompile_senv_definition
{
	struct shader shader;
	word flags;
	short type;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	long unused[11];
	struct precompile_senv_diffuse diffuse;
	struct precompile_senv_self_illumination self_illumination;
	byte reserved264[0x18];
	struct precompile_senv_specular specular;
	struct precompile_senv_reflection reflection;
};

typedef char precompile_senv_diffuse_offset_assert[
	offsetof(struct precompile_senv_definition, diffuse) == 0x6C ? 1 : -1];
typedef char precompile_senv_detail_fn_offset_assert[
	offsetof(struct precompile_senv_definition, diffuse.detail_map_function) == 0xB0 ? 1 : -1];
typedef char precompile_senv_micro_fn_offset_assert[
	offsetof(struct precompile_senv_definition, diffuse.micro_detail_map_function) == 0xF4 ? 1 : -1];
typedef char precompile_senv_bump_offset_assert[
	offsetof(struct precompile_senv_definition, diffuse.bump_map) == 0x128 ? 1 : -1];
typedef char precompile_senv_illum_map_offset_assert[
	offsetof(struct precompile_senv_definition, self_illumination.map) == 0x254 ? 1 : -1];
typedef char precompile_senv_specular_offset_assert[
	offsetof(struct precompile_senv_definition, specular) == 0x27C ? 1 : -1];
typedef char precompile_senv_reflection_offset_assert[
	offsetof(struct precompile_senv_definition, reflection) == 0x2D0 ? 1 : -1];
typedef char precompile_senv_reflection_cube_offset_assert[
	offsetof(struct precompile_senv_definition, reflection.cube_map) == 0x324 ? 1 : -1];
typedef char precompile_senv_size_assert[
	sizeof(struct precompile_senv_definition) == 0x344 ? 1 : -1];

struct precompile_soso_definition
{
	struct shader shader;
	word flags;
	short type;
	byte reserved2C[0xA8];
	short detail_function;
	short detail_mask;
	byte reservedD8[0xE0];
};

typedef char precompile_soso_flags_offset_assert[
	offsetof(struct precompile_soso_definition, flags) == 0x28 ? 1 : -1];
typedef char precompile_soso_detail_fn_offset_assert[
	offsetof(struct precompile_soso_definition, detail_function) == 0xD4 ? 1 : -1];
typedef char precompile_soso_detail_mask_offset_assert[
	offsetof(struct precompile_soso_definition, detail_mask) == 0xD6 ? 1 : -1];
typedef char precompile_soso_size_assert[
	sizeof(struct precompile_soso_definition) == 0x1B8 ? 1 : -1];

struct precompile_sotr_definition
{
	struct shader shader;
	byte numeric_counter_limit;
	byte flags;
	short first_map_type;
	short framebuffer_blend_function;
	short framebuffer_fade_mode;
	short framebuffer_fade_source;
	short pad32;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	struct tag_block extra_layers;
	struct tag_block maps;
	struct tag_block stages;
};

typedef char precompile_sotr_maps_offset_assert[
	offsetof(struct precompile_sotr_definition, maps) == 0x54 ? 1 : -1];
typedef char precompile_sotr_stages_offset_assert[
	offsetof(struct precompile_sotr_definition, stages) == 0x60 ? 1 : -1];

struct precompile_schi_definition
{
	struct shader shader;
	byte numeric_counter_limit;
	byte flags;
	short first_map_type;
	short framebuffer_blend_function;
	short framebuffer_fade_mode;
	short framebuffer_fade_source;
	short pad32;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	struct tag_block extra_layers;
	struct tag_block maps;
	word extra_flags;
	word pad62;
};

typedef char precompile_schi_maps_offset_assert[
	offsetof(struct precompile_schi_definition, maps) == 0x54 ? 1 : -1];
typedef char precompile_schi_extra_flags_offset_assert[
	offsetof(struct precompile_schi_definition, extra_flags) == 0x60 ? 1 : -1];

/* ---------- helper utilities */

static unsigned char sampler_type_for_texture_mode(unsigned long mode)
{
	switch (mode)
	{
	case 0x01: /* PROJECT2D */
	case 0x06: /* BUMPENVMAP */
	case 0x07: /* BUMPENVMAP_LUM */
	case 0x09: /* DOT_ST */
	case 0x0F: /* DPNDNT_AR */
	case 0x10: /* DPNDNT_GB */
		return 1; /* 2D */
	case 0x02: /* PROJECT3D */
	case 0x0D: /* DOT_STR_3D */
		return 2; /* 3D */
	case 0x03: /* CUBEMAP */
	case 0x0B: /* DOT_RFLCT_DIFF */
	case 0x0C: /* DOT_RFLCT_SPEC */
	case 0x0E: /* DOT_STR_CUBE */
	case 0x12: /* DOT_RFLCT_SPEC_CONST */
		return 3; /* cube */
	default:
		return 0; /* none / DOTPRODUCT / DOT_ZW / CLIPPLANE / PASS_THROUGH */
	}
}

static void init_spec_from_ps(
	struct halo_precompile_pixel_shader *spec,
	const struct pixel_shader_definition *ps,
	unsigned long alpha_test_function,
	unsigned char alpha_test_samples)
{
	int stage;

	csmemset(spec, 0, sizeof(*spec));
	spec->definition = ps;
	for (stage = 0; stage < 4; stage++)
		spec->sampler_type[stage] = sampler_type_for_texture_mode((ps->texture_modes >> (stage * 5)) & 0x1FUL);
	spec->alpha_test_function = alpha_test_function;
	spec->alpha_test_samples = alpha_test_function ? alpha_test_samples : 0;
	spec->fog_enable = 1;
}

static unsigned long collect_vs_handles(const short *indices, unsigned long count, unsigned long *out)
{
	unsigned long i, n = 0;

	for (i = 0; i < count; i++)
	{
		short idx = indices[i];

		if (idx < 0)
		{
			/* -1 denotes the fixed-function vertex shader (handle 0). */
			out[n++] = 0;
		}
		else if (idx < NUMBER_OF_VERTEX_SHADERS && vertex_shader_table[idx].handle != (unsigned long)NONE)
		{
			out[n++] = vertex_shader_table[idx].handle;
		}
	}
	return n;
}

static void submit_ps_with_vs(
	struct halo_precompile_pixel_shader *spec,
	const struct halo_precompile_settings *settings,
	const short *vs_indices,
	unsigned long vs_count)
{
	unsigned long handles[16];

	if (settings->is_gles && vs_indices && vs_count > 0)
	{
		spec->vertex_shaders = handles;
		spec->vertex_shader_count = collect_vs_handles(
			vs_indices, vs_count < 16 ? vs_count : 16, handles);
	}
	else
	{
		spec->vertex_shaders = NULL;
		spec->vertex_shader_count = 0;
	}
	halo_precompile_pixel_shader(spec);
}

static unsigned char active_msaa_samples(const struct halo_precompile_settings *settings)
{
	return settings->msaa_samples > 1 ? (unsigned char)settings->msaa_samples : 0;
}

/* ---------- soso / senv-on-model pixel shader builder */

/* Exact mirror of rasterizer_xbox_models.c:set_environment_shader_pixel_shader() */
static void build_model_base_ps(
	struct pixel_shader_definition *ps,
	short detail_function,
	short detail_mask,
	boolean detail_after_reflection,
	boolean true_atmospheric_fog)
{
	static const unsigned long detail_mask_alpha_inputs[PRECOMPILE_NUMBER_OF_DETAIL_MASKS] =
	{
		0x20, /* ONE */
		0x2D, /* 1 - R1 */
		0x0D, /* R1 */
		0x3C, /* 1 - R0.a */
		0x1C, /* R0.a */
		0x39, /* 1 - T1.a */
		0x19, /* T1.a */
		0x3A, /* 1 - T2.a */
		0x1A, /* T2.a */
	};
	static const unsigned long detail_function_alpha_inputs[PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS] =
	{
		0xA0, /* ONE_HALF */
		0x20, /* ONE */
		0xA0, /* ONE_HALF */
	};
	static const unsigned long detail_after_rgb_inputs[PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS] =
	{
		0x0C090C09, /* R0*T1 + R0*T1 */
		0x0C090000, /* R0*T1 */
		0x0C204920, /* R0*1 + expand(T1)*1 */
	};
	static const unsigned long detail_before_rgb_inputs[PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS] =
	{
		0x08090809, /* T0*T1 + T0*T1 */
		0x08090000, /* T0*T1 */
		0x08204920, /* T0*1 + expand(T1)*1 */
	};
	unsigned long mask_in;

	if (detail_function < 0 || detail_function >= PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS)
		detail_function = 0;
	if (detail_mask < 0 || detail_mask >= PRECOMPILE_NUMBER_OF_DETAIL_MASKS)
		detail_mask = 0;

	csmemset(ps, 0, sizeof(*ps));
	ps->texture_modes = 0x00018421; /* 2D, 2D, 2D, CUBEMAP */
	ps->combiner_count = 0x00011008; /* 8 stages, unique C0/C1 */

	ps->alpha_inputs[0] = 0x0A200000;
	ps->alpha_outputs[0] = 0x000000C0;
	ps->rgb_inputs[0] = 0x0A020A01;
	ps->rgb_outputs[0] = 0x000030CD;

	ps->alpha_inputs[1] = 0x1C200000;
	ps->alpha_outputs[1] = 0x00000090;
	ps->rgb_inputs[1] = 0x04200C01;
	ps->rgb_outputs[1] = 0x00000400;

	ps->alpha_inputs[2] = 0x0C200D15;
	ps->alpha_outputs[2] = 0x000000CD;
	ps->rgb_inputs[2] = 0x3C201C01;
	ps->rgb_outputs[2] = 0x00000C00;

	mask_in = detail_mask_alpha_inputs[detail_mask];
	ps->rgb_inputs[3] =
		((mask_in ^ 0x20UL) << 24) |
		(detail_function_alpha_inputs[detail_function] << 16) |
		(mask_in << 8) |
		0x09UL;
	ps->rgb_outputs[3] = 0x00000900;

	ps->rgb_inputs[4] = 0x0B05040C;
	ps->rgb_outputs[4] = 0x000000B4;

	ps->rgb_inputs[5] = 0x022014E1;
	ps->rgb_outputs[5] = 0x00000D00;

	if (detail_after_reflection)
	{
		ps->rgb_inputs[6] = 0x08040B1D;
		ps->rgb_outputs[6] = 0x00000C00;
		ps->rgb_inputs[7] = detail_after_rgb_inputs[detail_function];
		ps->rgb_outputs[7] = 0x00000C00;
	}
	else
	{
		ps->rgb_inputs[6] = detail_before_rgb_inputs[detail_function];
		ps->rgb_outputs[6] = 0x00000800;
		ps->rgb_inputs[7] = 0x08040B1D;
		ps->rgb_outputs[7] = 0x00000C00;
	}

	if (true_atmospheric_fog)
	{
		ps->final_combiner_inputs_abcd = 0x330C0300;
		ps->final_combiner_inputs_efg = 0x00001800;
	}
	else
	{
		ps->final_combiner_inputs_abcd = 0x340F010D;
		ps->final_combiner_inputs_efg = 0x0C111800;
	}
}

static void submit_model_variants(
	const struct pixel_shader_definition *ps,
	const struct halo_precompile_settings *settings,
	unsigned long alpha_test_function,
	unsigned char alpha_test_samples)
{
	static const short model_vs[4] = { 17, 10, 9, 27 };
	struct halo_precompile_pixel_shader spec;
	unsigned char ppl;
	unsigned char max_ppl = settings->per_pixel_lighting ? 2 : 0;

	for (ppl = 0; ppl <= max_ppl; ppl++)
	{
		init_spec_from_ps(&spec, ps, alpha_test_function, alpha_test_samples);
		spec.per_pixel_lighting = ppl;
		submit_ps_with_vs(&spec, settings, model_vs, NUMBEROF(model_vs));
	}
}

/* ---------- senv pass builders (map-driven) */

static void emit_senv_lightmap(
	const struct halo_precompile_settings *settings,
	boolean has_self_illum,
	boolean alpha_tested,
	boolean mcc_bump_attenuation)
{
	static const short lightmap_vs[1] = { 16 };
	int lightmap_missing;

	for (lightmap_missing = 0; lightmap_missing < 2; lightmap_missing++)
	{
		struct pixel_shader_definition ps;
		struct halo_precompile_pixel_shader spec;

		csmemset(&ps, 0, sizeof(ps));
		if (!has_self_illum)
		{
			ps.combiner_count = 2;
			ps.texture_modes = lightmap_missing ? 0x00018001 : 0x00018401;
			ps.rgb_inputs[0] = 0x484B0A01;
			ps.rgb_outputs[0] = 0x0000208C;
			ps.alpha_inputs[1] = 0x34201408;
			ps.alpha_outputs[1] = 0x00000C00;
			ps.final_combiner_inputs_abcd = 0x0A0F000C;
			ps.final_combiner_inputs_efg = 0x1C011800;
		}
		else
		{
			ps.texture_modes = lightmap_missing ? 0x00018021 : 0x00018421;
			ps.combiner_count = 0x00011106;
			ps.alpha_inputs[0] = 0x1120B920;
			ps.alpha_outputs[0] = 0x00000C00;
			ps.rgb_inputs[0] = 0x1920B120;
			ps.rgb_outputs[0] = 0x00000C00;
			ps.alpha_inputs[1] = 0xDCDCCCCC;
			ps.alpha_outputs[1] = 0x00024C00;
			ps.rgb_inputs[1] = 0x484B0A01;
			ps.rgb_outputs[1] = 0x00002080;
			ps.alpha_inputs[2] = 0x1C1C0920;
			ps.alpha_outputs[2] = 0x000000C9;
			ps.rgb_inputs[2] = 0x09010902;
			ps.rgb_outputs[2] = 0x000030CD;
			ps.alpha_inputs[3] = 0x00005C5C;
			ps.alpha_outputs[3] = 0x00004C00;
			ps.rgb_inputs[3] = 0x0C010D02;
			ps.rgb_outputs[3] = 0x00000D00;
			ps.alpha_inputs[4] = 0x34201408;
			ps.alpha_outputs[4] = 0x00000C00;
			ps.rgb_inputs[4] = 0x011C0220;
			ps.rgb_outputs[4] = 0x00000C00;
			ps.rgb_inputs[5] = 0x0C190D20;
			ps.rgb_outputs[5] = 0x00000C00;
			ps.final_combiner_inputs_abcd = 0x0A0F000C;
			ps.final_combiner_inputs_efg = 0x1C011800;
		}

		init_spec_from_ps(
			&spec,
			&ps,
			alpha_tested ? PRECOMPILE_D3DCMP_GREATER : 0,
			alpha_tested ? active_msaa_samples(settings) : 0);
		spec.mcc_bump_attenuation = mcc_bump_attenuation ? 1 : 0;
		submit_ps_with_vs(&spec, settings, lightmap_vs, NUMBEROF(lightmap_vs));

		/* Unlit custom CE maps (lightmap_group == NONE -> _rasterizer_lightmap_mode_no_lightmap) */
		if (lightmap_missing)
		{
			ps.final_combiner_inputs_abcd = 0x2004000C;
			init_spec_from_ps(
				&spec,
				&ps,
				alpha_tested ? PRECOMPILE_D3DCMP_GREATER : 0,
				alpha_tested ? active_msaa_samples(settings) : 0);
			spec.mcc_bump_attenuation = mcc_bump_attenuation ? 1 : 0;
			submit_ps_with_vs(&spec, settings, lightmap_vs, NUMBEROF(lightmap_vs));
		}
	}
}

static void emit_senv_diffuse_texture(
	const struct halo_precompile_settings *settings,
	short env_type,
	short detail_fn,
	short micro_fn)
{
	static const short diffuse_vs[1] = { 40 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00008421;
	ps.combiner_count = 3;

	switch (env_type)
	{
	case PRECOMPILE_SENV_TYPE_NORMAL:
		ps.alpha_inputs[0] = 0x3A1A1A19;
		ps.rgb_inputs[0] = 0x3A0A1A09;
		ps.alpha_inputs[1] = 0x181C0000;
		ps.alpha_outputs[1] = 0x000000C0;
		ps.alpha_outputs[0] = 0x00000C00;
		ps.rgb_outputs[0] = 0x00000C00;
		break;
	case PRECOMPILE_SENV_TYPE_BLENDED:
		ps.alpha_inputs[0] = 0x381A1819;
		ps.rgb_inputs[0] = 0x380A1809;
		ps.alpha_outputs[1] = 0;
		ps.alpha_outputs[0] = 0x00000C00;
		ps.rgb_outputs[0] = 0x00000C00;
		break;
	case PRECOMPILE_SENV_TYPE_BLENDED_BASE_SPECULAR:
		ps.alpha_inputs[0] = 0x18200000;
		ps.alpha_outputs[0] = 0x000000C0;
		ps.rgb_inputs[0] = 0x380A1809;
		ps.alpha_outputs[1] = 0;
		ps.rgb_outputs[0] = 0x00000C00;
		break;
	default:
		return;
	}

	switch (detail_fn)
	{
	case PRECOMPILE_DETAIL_DOUBLE_BIASED_MULTIPLY:
		ps.rgb_inputs[1] = 0x080C080C;
		ps.rgb_outputs[1] = 0x00000C00;
		break;
	case PRECOMPILE_DETAIL_MULTIPLY:
		ps.rgb_inputs[1] = 0x080C0000;
		ps.rgb_outputs[1] = 0x00000C00;
		break;
	case PRECOMPILE_DETAIL_DOUBLE_BIASED_ADD:
		ps.rgb_inputs[1] = 0x08204C20;
		ps.rgb_outputs[1] = 0x00000C00;
		break;
	default:
		return;
	}

	ps.alpha_inputs[2] = 0x1C1B0000;
	ps.alpha_outputs[2] = 0x000000C0;
	switch (micro_fn)
	{
	case PRECOMPILE_DETAIL_DOUBLE_BIASED_MULTIPLY:
		ps.rgb_inputs[2] = 0x0C0B0C0B;
		ps.rgb_outputs[2] = 0x00000C00;
		break;
	case PRECOMPILE_DETAIL_MULTIPLY:
		ps.rgb_inputs[2] = 0x0C0B0000;
		ps.rgb_outputs[2] = 0x00000C00;
		break;
	case PRECOMPILE_DETAIL_DOUBLE_BIASED_ADD:
		ps.rgb_inputs[2] = 0x0C204B20;
		ps.rgb_outputs[2] = 0x00000C00;
		break;
	default:
		return;
	}

	ps.final_combiner_inputs_abcd = 0x0000000C;
	ps.final_combiner_inputs_efg = 0x00001C00;

	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, diffuse_vs, NUMBEROF(diffuse_vs));
}

static void emit_senv_specular_variant(
	const struct halo_precompile_settings *settings,
	int kind, /* 0 = point, 1 = spot, 2 = lightmap */
	boolean bump_is_mask,
	boolean overbright,
	boolean extra_shiny)
{
	static const short spec_light_vs[2] = { 21, 41 };
	static const short spec_lm_vs[1] = { 59 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;

	csmemset(&ps, 0, sizeof(ps));
	if (kind == 0)
	{
		ps.texture_modes = 0x00018C41;
		ps.final_combiner_inputs_efg = 0x1D200D00;
	}
	else if (kind == 1)
	{
		ps.texture_modes = 0x00018C61;
		ps.final_combiner_inputs_efg = 0x1D330D00;
	}
	else
	{
		ps.texture_modes = 0x00018C21;
		ps.final_combiner_inputs_efg = 0x1D110D00;
	}

	ps.alpha_inputs[0] = 0x4B204B20;
	ps.alpha_outputs[0] = 0x00020400;
	if (kind == 2)
	{
		ps.rgb_inputs[0] = bump_is_mask ? 0x014A0911 : 0x484A0911;
		ps.rgb_outputs[0] = 0x000030C9;
	}
	else
	{
		ps.rgb_inputs[0] = bump_is_mask ? 0x014A0000 : 0x484A0000;
		ps.rgb_outputs[0] = 0x000020C0;
	}
	ps.alpha_inputs[1] = 0x4A204A20;
	ps.alpha_outputs[1] = 0x00020500;
	ps.rgb_inputs[1] = bump_is_mask ? 0x01CC8A40 : 0x48CC8A40;
	ps.rgb_outputs[1] = 0x00010D00;
	ps.alpha_inputs[2] = 0x2C120C11;
	ps.alpha_outputs[2] = 0x00000C00;
	ps.rgb_inputs[2] = 0xCD4B0809;
	ps.rgb_outputs[2] = bump_is_mask ? 0x000020D9 : 0x000020D0;
	ps.alpha_inputs[3] = 0x0D0D1415;
	ps.alpha_outputs[3] = 0x000000D5;
	ps.rgb_inputs[3] = 0x2C020C01;
	ps.rgb_outputs[3] = 0x00000C00;
	ps.alpha_inputs[4] = 0x1D1D151C;
	ps.alpha_outputs[4] = 0x000000D5;
	ps.rgb_inputs[4] = 0x0C091C09;
	ps.rgb_outputs[4] = overbright ? 0x000210CD : 0x000110CD;
	ps.alpha_inputs[5] = 0x1D1D0000;
	ps.alpha_outputs[5] = 0x000000D0;
	ps.rgb_inputs[5] = 0x0C150D1D;
	ps.rgb_outputs[5] = 0x000010CD;
	if (extra_shiny)
	{
		ps.combiner_count = 0x00011008;
		ps.alpha_inputs[6] = 0x1D1D0000;
		ps.alpha_outputs[6] = 0x000000D0;
		ps.alpha_inputs[7] = 0x1D1D0000;
		ps.alpha_outputs[7] = 0x000000D0;
	}
	else
	{
		ps.combiner_count = 0x00011006;
	}
	ps.final_combiner_inputs_abcd = 0x0C0F0000;

	/* Specular lights & lightmaps draw with ALPHABLENDENABLE = TRUE, ALPHATESTENABLE = TRUE. */
	init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, 0);
	if (kind == 2)
		submit_ps_with_vs(&spec, settings, spec_lm_vs, NUMBEROF(spec_lm_vs));
	else
		submit_ps_with_vs(&spec, settings, spec_light_vs, NUMBEROF(spec_light_vs));
}

static void emit_senv_reflection(
	const struct halo_precompile_settings *settings,
	int kind, /* 0 = bumped, 1 = flat, 2 = mirror */
	boolean bump_none,
	boolean bump_is_mask)
{
	static const short refl_vs[3] = { 26, 42, 44 };
	static const short mirror_vs[1] = { 51 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;

	csmemset(&ps, 0, sizeof(ps));
	if (kind == 0)
	{
		ps.texture_modes = 0x00062E21; /* 2D, DOTPRODUCT, DOT_RFLCT_DIFF, DOT_RFLCT_SPEC */
		ps.input_texture = 0;
		ps.dot_mapping = 0x00000111;
	}
	else if (kind == 1)
	{
		ps.texture_modes = 0x00018C61; /* 2D, CUBE, CUBE, CUBE */
	}
	else
	{
		ps.texture_modes = 0x00008C61; /* 2D, CUBE, CUBE, 2D */
	}
	ps.combiner_count = 0x00011005;
	ps.rgb_inputs[0] = (kind == 0 || bump_none) ? 0x4A410B0B : 0x49480B0B;
	ps.rgb_outputs[0] = 0x000020CD;
	ps.rgb_inputs[1] = 0x0C0C0D0D;
	ps.rgb_outputs[1] = 0x000000CD;
	ps.rgb_inputs[2] = 0x0C0C0D0D;
	ps.rgb_outputs[2] = 0x0000000D;
	ps.alpha_inputs[3] = 0x2C120C11;
	ps.alpha_outputs[3] = 0x00000C00;
	ps.rgb_inputs[3] = 0x2C020C01;
	ps.rgb_outputs[3] = 0x00000C00;
	ps.rgb_inputs[4] = 0x2C0D0C0B;
	ps.rgb_outputs[4] = 0x00000C00;
	ps.final_combiner_inputs_abcd = 0x0C0F0000;
	ps.final_combiner_inputs_efg = 0x1C000000 | ((bump_is_mask ? 0x08UL : 0x20UL) << 16);

	init_spec_from_ps(&spec, &ps, 0, 0);
	if (kind == 2)
		submit_ps_with_vs(&spec, settings, mirror_vs, NUMBEROF(mirror_vs));
	else
		submit_ps_with_vs(&spec, settings, refl_vs, NUMBEROF(refl_vs));
}

static void emit_senv_on_model(
	const struct halo_precompile_settings *settings,
	short detail_fn,
	boolean true_atmospheric_fog,
	boolean alpha_tested)
{
	struct pixel_shader_definition ps;

	build_model_base_ps(&ps, detail_fn, 0, FALSE, true_atmospheric_fog);
	/* Exact runtime overrides from rasterizer_xbox_models.c:1537-1560 */
	ps.rgb_inputs[0] = 0x0A021819;
	ps.rgb_outputs[0] = 0x000020CD;
	ps.final_combiner_inputs_efg = 0x0C111A00;

	submit_model_variants(
		&ps,
		settings,
		alpha_tested ? PRECOMPILE_D3DCMP_GREATER : 0,
		alpha_tested ? active_msaa_samples(settings) : 0);
}

/* ---------- transparent tag-programmable builders (schi / sotr) */

static void apply_transparent_fog_stage(
	struct pixel_shader_definition *ps,
	short stage_count,
	short fade_mode,
	short blend_fn)
{
	unsigned long combiner_constant = 0;

	if (stage_count < 0 || stage_count >= 8)
		return;
	switch (fade_mode)
	{
	case PRECOMPILE_FADE_NONE:
		combiner_constant = 0x14;
		break;
	case PRECOMPILE_FADE_PERPENDICULAR:
		combiner_constant = 0x15;
		break;
	case PRECOMPILE_FADE_PARALLEL:
		combiner_constant = 0x05;
		break;
	default:
		return;
	}

	switch (blend_fn)
	{
	case PRECOMPILE_BLEND_ALPHA_BLEND:
		ps->alpha_inputs[stage_count] = (combiner_constant | 0x1C00UL) << 16;
		ps->alpha_outputs[stage_count] = 0x00000C00;
		break;
	case PRECOMPILE_BLEND_MULTIPLY:
	case PRECOMPILE_BLEND_MIN:
		ps->rgb_inputs[stage_count] = ((combiner_constant ^ 0x20UL) | (combiner_constant << 16)) | 0x0C002000UL;
		ps->rgb_outputs[stage_count] = 0x00000C00;
		break;
	case PRECOMPILE_BLEND_DOUBLE_MULTIPLY:
		ps->rgb_inputs[stage_count] = ((combiner_constant ^ 0x20UL) | (combiner_constant << 16)) | 0x0C00A000UL;
		ps->rgb_outputs[stage_count] = 0x00000C00;
		break;
	case PRECOMPILE_BLEND_ADD:
	case PRECOMPILE_BLEND_REVERSE_SUBTRACT:
	case PRECOMPILE_BLEND_MAX:
		ps->rgb_inputs[stage_count] = (combiner_constant | 0x0C00UL) << 16;
		ps->rgb_outputs[stage_count] = 0x00000C00;
		break;
	case PRECOMPILE_BLEND_ALPHA_MULTIPLY_ADD:
		ps->alpha_inputs[stage_count] = (combiner_constant | 0x1C00UL) << 16;
		ps->alpha_outputs[stage_count] = 0x00000C00;
		ps->rgb_inputs[stage_count] = (combiner_constant | 0x0C00UL) << 16;
		ps->rgb_outputs[stage_count] = 0x00000C00;
		break;
	default:
		break;
	}
}

static unsigned long select_transparent_vs_indices(
	short first_map_type,
	byte flags,
	short *out)
{
	unsigned long n = 0;

	/* Exact permutation mapping from shaders.c:291-336 + vertex_shader_translation_tables:
	env [0..4] = {24, 48, 34, 19, 35}, model [0..5] = {47, 60, 57, 45, 62, 31}. */
	switch (first_map_type)
	{
	case 0:
		if (TEST_FLAG(flags, PRECOMPILE_TRANSPARENT_FIRST_MAP_SCREENSPACE_BIT))
		{
			out[n++] = 48;
			out[n++] = 60;
		}
		else
		{
			out[n++] = 24;
			out[n++] = 47;
		}
		break;
	case 1:
		out[n++] = 34;
		out[n++] = 57;
		break;
	case 2:
		out[n++] = 19;
		out[n++] = 45;
		break;
	case 3:
		out[n++] = 35;
		out[n++] = 62;
		break;
	default:
		out[n++] = 24;
		out[n++] = 47;
		break;
	}
	/* Lit model transparent permutation (perm 5) */
	out[n++] = 31;
	return n;
}

static void emit_schi_shader(
	const struct halo_precompile_settings *settings,
	struct shader *shader,
	boolean mcc_loaded)
{
	struct precompile_schi_definition *schi = (struct precompile_schi_definition *)shader;
	struct pixel_shader_definition base_ps, ps;
	struct halo_precompile_pixel_shader spec;
	short vs_indices[6];
	unsigned long vs_count;
	short stage_count;
	unsigned long alpha_test;

	if (schi->maps.count <= 0 || !schi->maps.address)
		return;
	shader_transparent_chicago_create(shader, &base_ps);
	stage_count = (short)PIN(schi->maps.count, 0, PRECOMPILE_MAXIMUM_CHICAGO_MAPS);
	alpha_test = TEST_FLAG(schi->flags, PRECOMPILE_TRANSPARENT_ALPHA_TESTED_BIT) ?
		PRECOMPILE_D3DCMP_GREATER : 0;
	vs_count = select_transparent_vs_indices(schi->first_map_type, schi->flags, vs_indices);

	/* Normal fog/fade variant (ALPHABLENDENABLE = TRUE -> alpha_test_samples = 0) */
	ps = base_ps;
	apply_transparent_fog_stage(&ps, stage_count, schi->framebuffer_fade_mode, schi->framebuffer_blend_function);
	if (mcc_loaded && (schi->extra_flags & 4) &&
		schi->framebuffer_blend_function == PRECOMPILE_BLEND_DOUBLE_MULTIPLY &&
		stage_count < 8)
	{
		ps.rgb_inputs[stage_count] &= 0xFFFF0000UL;
	}
	init_spec_from_ps(&spec, &ps, alpha_test, 0);
	submit_ps_with_vs(&spec, settings, vs_indices, vs_count);

	/* Sky planar fog variant for alpha-blended shaders */
	if (schi->framebuffer_blend_function == PRECOMPILE_BLEND_ALPHA_BLEND && stage_count < 8)
	{
		ps = base_ps;
		ps.rgb_inputs[stage_count] = 0x310C1101;
		ps.rgb_outputs[stage_count] = 0x00000C00;
		init_spec_from_ps(&spec, &ps, alpha_test, 0);
		submit_ps_with_vs(&spec, settings, vs_indices, vs_count);
	}
}

enum
{
	PRECOMPILE_SOTR_STAGE_INPUTS = 25,
	PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS = 8,
	PRECOMPILE_SOTR_STAGE_OUTPUTS = 9,
	PRECOMPILE_SOTR_STAGE_OUTPUT_MAPPINGS = 6,
	PRECOMPILE_SOTR_STAGE_OUTPUT_FUNCTIONS = 2,
};

struct precompile_sotr_stage
{
	word flags;
	byte reserved_before_color1[42];
	real_argb_color color1;
	short color_input_A;
	short color_input_A_mapping;
	short color_input_B;
	short color_input_B_mapping;
	short color_input_C;
	short color_input_C_mapping;
	short color_input_D;
	short color_input_D_mapping;
	short color_output_AB;
	short color_output_AB_function;
	short color_output_CD;
	short color_output_CD_function;
	short color_output_AB_CD_mux_sum;
	short color_output_mapping;
	short alpha_input_A;
	short alpha_input_A_mapping;
	short alpha_input_B;
	short alpha_input_B_mapping;
	short alpha_input_C;
	short alpha_input_C_mapping;
	short alpha_input_D;
	short alpha_input_D_mapping;
	short alpha_output_A;
	short alpha_output_B;
	short alpha_output_C;
	short alpha_output_mapping;
};

typedef char precompile_sotr_stage_color1_offset_assert[
	offsetof(struct precompile_sotr_stage, color1) == 0x2C ? 1 : -1];
typedef char precompile_sotr_stage_alpha_map_offset_assert[
	offsetof(struct precompile_sotr_stage, alpha_output_mapping) == 0x6E ? 1 : -1];
typedef char precompile_sotr_stage_size_assert[
	sizeof(struct precompile_sotr_stage) == 0x70 ? 1 : -1];

static boolean sotr_stage_enums_valid(const struct precompile_sotr_stage *s)
{
	return
		s->color_input_A >= 0 && s->color_input_A < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->color_input_B >= 0 && s->color_input_B < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->color_input_C >= 0 && s->color_input_C < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->color_input_D >= 0 && s->color_input_D < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->color_input_A_mapping >= 0 && s->color_input_A_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->color_input_B_mapping >= 0 && s->color_input_B_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->color_input_C_mapping >= 0 && s->color_input_C_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->color_input_D_mapping >= 0 && s->color_input_D_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->color_output_AB >= 0 && s->color_output_AB < PRECOMPILE_SOTR_STAGE_OUTPUTS &&
		s->color_output_CD >= 0 && s->color_output_CD < PRECOMPILE_SOTR_STAGE_OUTPUTS &&
		s->color_output_AB_CD_mux_sum >= 0 && s->color_output_AB_CD_mux_sum < PRECOMPILE_SOTR_STAGE_OUTPUTS &&
		s->color_output_mapping >= 0 && s->color_output_mapping < PRECOMPILE_SOTR_STAGE_OUTPUT_MAPPINGS &&
		s->color_output_AB_function >= 0 && s->color_output_AB_function < PRECOMPILE_SOTR_STAGE_OUTPUT_FUNCTIONS &&
		s->color_output_CD_function >= 0 && s->color_output_CD_function < PRECOMPILE_SOTR_STAGE_OUTPUT_FUNCTIONS &&
		s->alpha_input_A >= 0 && s->alpha_input_A < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->alpha_input_B >= 0 && s->alpha_input_B < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->alpha_input_C >= 0 && s->alpha_input_C < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->alpha_input_D >= 0 && s->alpha_input_D < PRECOMPILE_SOTR_STAGE_INPUTS &&
		s->alpha_input_A_mapping >= 0 && s->alpha_input_A_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->alpha_input_B_mapping >= 0 && s->alpha_input_B_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->alpha_input_C_mapping >= 0 && s->alpha_input_C_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->alpha_input_D_mapping >= 0 && s->alpha_input_D_mapping < PRECOMPILE_SOTR_STAGE_INPUT_MAPPINGS &&
		s->alpha_output_A >= 0 && s->alpha_output_A < PRECOMPILE_SOTR_STAGE_OUTPUTS &&
		s->alpha_output_B >= 0 && s->alpha_output_B < PRECOMPILE_SOTR_STAGE_OUTPUTS &&
		s->alpha_output_C >= 0 && s->alpha_output_C < PRECOMPILE_SOTR_STAGE_OUTPUTS &&
		s->alpha_output_mapping >= 0 && s->alpha_output_mapping < PRECOMPILE_SOTR_STAGE_OUTPUT_MAPPINGS;
}

static void emit_sotr_shader(
	const struct halo_precompile_settings *settings,
	struct shader *shader)
{
	struct precompile_sotr_definition *sotr = (struct precompile_sotr_definition *)shader;
	struct precompile_sotr_definition sotr_copy;
	struct precompile_sotr_stage stages_copy[PRECOMPILE_MAXIMUM_GENERIC_STAGES];
	struct pixel_shader_definition base_ps, ps;
	struct halo_precompile_pixel_shader spec;
	short vs_indices[6];
	unsigned long vs_count;
	short i, raw_stage_count, stage_count;
	unsigned long alpha_test;

	if (sotr->maps.count <= 0 && sotr->stages.count <= 0)
		return;
	if (sotr->maps.count < 0 || sotr->stages.count < 0)
		return;
	if ((sotr->maps.count > 0 && !sotr->maps.address) ||
		(sotr->stages.count > 0 && !sotr->stages.address))
		return;
	/* Copy stages into a local scratch buffer, validate all enum ranges that
	shader_transparent_generic_create() asserts on (protecting debug builds
	from malformed unused CE tags), and zero runtime-only color1 (ps_c1 is
	stripped from the shader key anyway, so out-of-range color1 floats never
	skip valid shaders or trip real_argb_color_to_pixel32 assertions). */
	sotr_copy = *sotr;
	raw_stage_count = (short)MIN(sotr->stages.count, PRECOMPILE_MAXIMUM_GENERIC_STAGES);
	for (i = 0; i < raw_stage_count; i++)
	{
		const struct precompile_sotr_stage *stage = TAG_BLOCK_GET_ELEMENT(
			&sotr->stages, i, struct precompile_sotr_stage);

		if (!stage || !sotr_stage_enums_valid(stage))
			return;
		stages_copy[i] = *stage;
		csmemset(&stages_copy[i].color1, 0, sizeof(stages_copy[i].color1));
	}
	if (raw_stage_count > 0)
	{
		sotr_copy.stages.count = raw_stage_count;
		sotr_copy.stages.address = stages_copy;
	}
	shader_transparent_generic_create((struct shader *)&sotr_copy, &base_ps);
	stage_count = (short)FLOOR(
		MIN(sotr->stages.count, PRECOMPILE_MAXIMUM_GENERIC_STAGES), 1);
	alpha_test = TEST_FLAG(sotr->flags, PRECOMPILE_TRANSPARENT_ALPHA_TESTED_BIT) ?
		PRECOMPILE_D3DCMP_GREATER : 0;
	vs_count = select_transparent_vs_indices(sotr->first_map_type, sotr->flags, vs_indices);

	/* Normal fog/fade variant */
	ps = base_ps;
	apply_transparent_fog_stage(&ps, stage_count, sotr->framebuffer_fade_mode, sotr->framebuffer_blend_function);
	init_spec_from_ps(&spec, &ps, alpha_test, 0);
	submit_ps_with_vs(&spec, settings, vs_indices, vs_count);

	/* Sky planar fog variant for alpha-blended shaders */
	if (sotr->framebuffer_blend_function == PRECOMPILE_BLEND_ALPHA_BLEND && stage_count < 8)
	{
		ps = base_ps;
		ps.rgb_inputs[stage_count] = 0x310C1101;
		ps.rgb_outputs[stage_count] = 0x00000C00;
		init_spec_from_ps(&spec, &ps, alpha_test, 0);
		submit_ps_with_vs(&spec, settings, vs_indices, vs_count);
	}
}

/* ---------- fixed engine passes (map-independent) */

static void precompile_fixed_environment(const struct halo_precompile_settings *settings)
{
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;

	/* Diffuse lights (rasterizer_xbox_environment.c:1280, 1390-1405) */
	{
		static const short vs[1] = { 49 };

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 0x00018861; /* 2D, CUBE, 3D, CUBE */
		ps.combiner_count = 4;
		ps.alpha_inputs[0] = 0x4B204B20;
		ps.alpha_outputs[0] = 0x00020C00;
		ps.rgb_inputs[0] = 0x090A484B;
		ps.rgb_outputs[0] = 0x000010CD;
		ps.rgb_inputs[1] = 0x0C0D0000;
		ps.rgb_outputs[1] = 0x000000C0;
		ps.rgb_inputs[2] = 0x0C1C0000;
		ps.rgb_outputs[2] = 0x000000C0;
		ps.rgb_inputs[3] = 0x0C010C01;
		ps.rgb_outputs[3] = 0x000010CD;
		ps.final_combiner_inputs_abcd = 0x0C010000;
		ps.final_combiner_inputs_efg = 0x00000D00;
		init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, 0);
		submit_ps_with_vs(&spec, settings, vs, NUMBEROF(vs));
	}

	/* Reflection lightmap mask (rasterizer_xbox_environment.c:2374-2384) */
	{
		static const short vs[1] = { 58 };

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 1;
		ps.combiner_count = 2;
		ps.rgb_inputs[0] = 0x08010000;
		ps.rgb_outputs[0] = 0x000020C0;
		ps.alpha_inputs[1] = 0x2C120C20;
		ps.alpha_outputs[1] = 0x00000C00;
		ps.final_combiner_inputs_abcd = 0;
		ps.final_combiner_inputs_efg = 0x00001C00;
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, vs, NUMBEROF(vs));
	}

	/* Environment fog (rasterizer_xbox_environment_fog.c:657-681) */
	{
		static const short vs[1] = { 6 };

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 0x00000021;
		ps.combiner_count = 0x00011002;
		ps.alpha_inputs[0] = 0x02191209;
		ps.alpha_outputs[0] = 0x00000C00;
		ps.rgb_inputs[0] = 0x11180118;
		ps.rgb_outputs[0] = 0x00000048;
		ps.alpha_inputs[1] = 0x283C311C;
		ps.alpha_outputs[1] = 0x000000CD;
		ps.rgb_inputs[1] = 0x0108021C;
		ps.rgb_outputs[1] = 0x000000CD;
		ps.final_combiner_inputs_abcd = 0x0C3D000F;
		ps.final_combiner_inputs_efg = 0x0D243C00;
		init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, 0);
		submit_ps_with_vs(&spec, settings, vs, NUMBEROF(vs));
	}
}

static void precompile_fixed_water(const struct halo_precompile_settings *settings)
{
	static const short bump_vs[1] = { 38 };
	static const short opacity_vs[2] = { 20, 18 };
	static const short refl_vs[2] = { 23, 14 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;
	int fog_bit;

	/* Bumpmap build (rasterizer_xbox_water.c:371-383) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00008421;
	ps.combiner_count = 0x00011004;
	ps.rgb_inputs[0] = 0x31481149;
	ps.rgb_outputs[0] = 0x00000C00;
	ps.rgb_inputs[1] = 0x314A114B;
	ps.rgb_outputs[1] = 0x00000D00;
	ps.rgb_inputs[2] = 0x31CC11CD;
	ps.rgb_outputs[2] = 0x00030C00;
	ps.rgb_inputs[3] = 0xCC20A020;
	ps.rgb_outputs[3] = 0x00000C00;
	ps.final_combiner_inputs_abcd = 0x310C0100;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, bump_vs, NUMBEROF(bump_vs));

	/* Depth-only pass (rasterizer_xbox_water.c:656-658) */
	csmemset(&ps, 0, sizeof(ps));
	ps.combiner_count = 1;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, opacity_vs, NUMBEROF(opacity_vs));

	/* Alpha reflection mask (rasterizer_xbox_water.c:770-782) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00000061; /* 2D, CUBE */
	ps.combiner_count = 2;
	ps.alpha_inputs[0] = 0x29120911;
	ps.alpha_outputs[0] = 0x00000C00;
	ps.alpha_inputs[1] = 0x1C180000;
	ps.alpha_outputs[1] = 0x000000C0;
	ps.final_combiner_inputs_efg = 0x00001C00;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, opacity_vs, NUMBEROF(opacity_vs));

	/* Background color modulation (rasterizer_xbox_water.c:841-847) */
	for (fog_bit = 0; fog_bit < 2; fog_bit++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 1;
		ps.combiner_count = 1;
		ps.final_combiner_inputs_abcd = (fog_bit ? 0x13000000UL : 0UL) | 0x00200800UL;
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, opacity_vs, NUMBEROF(opacity_vs));
	}

	/* Reflection (rasterizer_xbox_water.c:966-991) */
	for (fog_bit = 0; fog_bit < 2; fog_bit++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 0x00064621; /* 2D, DOTPRODUCT, DOTPRODUCT, DOT_RFLCT_SPEC */
		ps.dot_mapping = 0x00000111;
		if (fog_bit)
		{
			ps.combiner_count = 4;
			ps.rgb_inputs[0] = 0x0B0B0120;
			ps.rgb_outputs[0] = 0x000000CD;
			ps.rgb_inputs[1] = 0x0C0C0000;
			ps.rgb_outputs[1] = 0x000000C0;
			ps.rgb_inputs[2] = 0x0C0C0000;
			ps.rgb_outputs[2] = 0x000000C0;
			ps.rgb_inputs[3] = 0x2D0C0D0B;
			ps.rgb_outputs[3] = 0x00000C00;
			ps.final_combiner_inputs_abcd = 0x330C0000;
		}
		else
		{
			ps.combiner_count = 2;
			ps.rgb_inputs[0] = 0x0B0B0120;
			ps.rgb_outputs[0] = 0x000000CD;
			ps.rgb_inputs[1] = 0x0C0C0000;
			ps.rgb_outputs[1] = 0x000000C0;
			ps.final_combiner_inputs_abcd = 0x2D0F0B00;
			ps.final_combiner_inputs_efg = 0x0C0C0000;
		}
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, refl_vs, NUMBEROF(refl_vs));
	}
}

static void precompile_fixed_glass_meter_plasma_cortana(
	const struct halo_precompile_settings *settings,
	const struct precompile_map_features *features)
{
	static const short glass_tint_vs[2] = { 46, 30 };
	static const short glass_refl_vs[5] = { 28, 43, 61, 63, 36 };
	static const short glass_diff_vs[2] = { 25, 50 };
	static const short meter_vs[2] = { 22, 32 };
	static const short plasma_vs[1] = { 15 };
	static const short cortana_vs[1] = { 13 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;
	int camo, at, refl_type, bump_none, bump_mask, flash_neg, sb;

	if (features->has_sgla)
	{
	/* Glass tint (rasterizer_xbox_transparent_geometry.c:2948-2965) */
	for (camo = 0; camo < 2; camo++)
	{
		for (at = 0; at < 2; at++)
		{
			csmemset(&ps, 0, sizeof(ps));
			ps.texture_modes = 1;
			ps.combiner_count = 1;
			ps.rgb_inputs[0] = 0x08010000;
			ps.rgb_outputs[0] = 0x000000C0;
			if (camo)
			{
				ps.alpha_inputs[0] = 0x14320000;
				ps.alpha_outputs[0] = 0x00000040;
			}
			ps.final_combiner_inputs_abcd = 0x140C2000;
			ps.final_combiner_inputs_efg = 0x00001400;
			init_spec_from_ps(&spec, &ps, at ? PRECOMPILE_D3DCMP_GREATER : 0, 0);
			submit_ps_with_vs(&spec, settings, glass_tint_vs, NUMBEROF(glass_tint_vs));
		}
	}

	/* Glass reflection (rasterizer_xbox_transparent_geometry.c:3091-3168) */
	for (refl_type = 0; refl_type < 3; refl_type++)
	{
		int bump_modes = (refl_type == 0) ? 1 : 2;

		for (bump_none = 0; bump_none < bump_modes; bump_none++)
		{
			for (camo = 0; camo < 2; camo++)
			{
				for (bump_mask = 0; bump_mask < 2; bump_mask++)
				{
					csmemset(&ps, 0, sizeof(ps));
					if (refl_type == 0)
					{
						ps.texture_modes = 0x00062E21;
						ps.input_texture = 0;
						ps.dot_mapping = 0x00000111;
					}
					else if (refl_type == 1)
					{
						ps.texture_modes = 0x00018C61;
					}
					else
					{
						ps.texture_modes = 0x00008C61;
					}
					ps.combiner_count = 0x00011005;
					ps.rgb_inputs[0] = (refl_type != 0 && !bump_none) ? 0x49480B0B : 0x4A410B0B;
					ps.rgb_outputs[0] = 0x000020CD;
					ps.rgb_inputs[1] = 0x0C0C0D0D;
					ps.rgb_outputs[1] = 0x000000CD;
					if (camo)
					{
						ps.alpha_inputs[1] = 0x14320000;
						ps.alpha_outputs[1] = 0x00000040;
					}
					ps.rgb_inputs[2] = 0x0C0C0D0D;
					ps.rgb_outputs[2] = 0x0000000D;
					ps.alpha_outputs[3] = 0x00000C00;
					ps.rgb_outputs[3] = 0x00000C00;
					ps.rgb_outputs[4] = 0x00000C00;
					ps.alpha_inputs[3] = 0x2C120C11;
					ps.rgb_inputs[3] = 0x2C020C01;
					ps.rgb_inputs[4] = 0x2C0D0C0B;
					ps.final_combiner_inputs_abcd = 0x0C0F0000;
					ps.final_combiner_inputs_efg = ((bump_mask ? 0x08UL : 0x14UL) << 16) | 0x1C002000UL;
					init_spec_from_ps(&spec, &ps, 0, 0);
					submit_ps_with_vs(&spec, settings, glass_refl_vs, NUMBEROF(glass_refl_vs));
				}
			}
		}
	}

	/* Glass diffuse (rasterizer_xbox_transparent_geometry.c:3272-3287) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00000421;
	ps.combiner_count = 3;
	ps.alpha_inputs[0] = 0x18190000;
	ps.alpha_outputs[0] = 0x000000C0;
	ps.rgb_inputs[0] = 0x08090000;
	ps.rgb_outputs[0] = 0x000100C0;
	ps.alpha_inputs[1] = 0x1C140000;
	ps.alpha_outputs[1] = 0x000000C0;
	ps.rgb_inputs[1] = 0x0A200420;
	ps.rgb_outputs[1] = 0x00000D00;
	ps.rgb_inputs[2] = 0x0C0D0000;
	ps.rgb_outputs[2] = 0x000000C0;
	ps.final_combiner_inputs_abcd = 0x0000000C;
	ps.final_combiner_inputs_efg = 0x00001C00;
	init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, 0);
	submit_ps_with_vs(&spec, settings, glass_diff_vs, NUMBEROF(glass_diff_vs));
	}

	if (features->has_smet)
	{
	/* Transparent meter (rasterizer_xbox_transparent_geometry.c:3484-3516) */
	for (flash_neg = 0; flash_neg < 2; flash_neg++)
	{
		int max_sb = settings->is_web ? 1 : 0;

		for (sb = 0; sb <= max_sb; sb++)
		{
			csmemset(&ps, 0, sizeof(ps));
			ps.texture_modes = 1;
			ps.combiner_count = 0x00011104;
			ps.alpha_inputs[0] = 0x12081208;
			ps.alpha_outputs[0] = 0x00020C00;
			ps.rgb_inputs[0] = 0x1120E820;
			ps.rgb_outputs[0] = 0x00020C00;
			ps.alpha_inputs[1] = 0x6C200000;
			ps.alpha_outputs[1] = 0x000000C0;
			ps.rgb_inputs[1] = 0x3C011C02;
			ps.rgb_outputs[1] = 0x00000C00;
			ps.alpha_inputs[2] = 0x0820B120;
			ps.alpha_outputs[2] = 0x00000C00;
			ps.rgb_inputs[2] = ((flash_neg ? 0xE0UL : 0UL) + 2UL) | 0x0C201C00UL;
			ps.rgb_outputs[2] = 0x00000C00;
			ps.alpha_inputs[3] = 0x12201120;
			ps.alpha_outputs[3] = 0x00004C00;
			ps.rgb_inputs[3] = 0x0C200120;
			ps.rgb_outputs[3] = 0x00004C00;
			ps.final_combiner_inputs_abcd = 0x0C180000;
			ps.final_combiner_inputs_efg = 0x00001C00;
			init_spec_from_ps(&spec, &ps, 0, 0);
			spec.alpha_kill[0] = 1;
			spec.source_blend = (unsigned char)sb;
			submit_ps_with_vs(&spec, settings, meter_vs, NUMBEROF(meter_vs));
		}
	}
	}

	if (features->has_spla)
	{
	/* Transparent plasma (rasterizer_xbox_plasma_energy.c:326-347) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00000042; /* 3D, 3D */
	ps.combiner_count = 0x00000104;
	ps.alpha_inputs[0] = 0x0820A920;
	ps.alpha_outputs[0] = 0x00000C00;
	ps.rgb_inputs[0] = 0x1920B820;
	ps.rgb_outputs[0] = 0x00000C00;
	ps.alpha_inputs[1] = 0x1C1C0C0C;
	ps.alpha_outputs[1] = 0x00024C00;
	ps.alpha_inputs[2] = 0x00005C5C;
	ps.alpha_outputs[2] = 0x00004D00;
	ps.alpha_inputs[3] = 0x14150000;
	ps.alpha_outputs[3] = 0x00000040;
	ps.rgb_inputs[3] = 0x1C051DA0;
	ps.rgb_outputs[3] = 0x00000C00;
	ps.final_combiner_inputs_abcd = 0x0C0F0000;
	ps.final_combiner_inputs_efg = 0x1C1C1400;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, plasma_vs, NUMBEROF(plasma_vs));
	}

	if (!features->is_main_menu)
	{
	/* Cortana depth prepass (rasterizer_xbox_transparent_geometry.c:1342-1344) */
	csmemset(&ps, 0, sizeof(ps));
	ps.combiner_count = 1;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, cortana_vs, NUMBEROF(cortana_vs));
	}
}

static void precompile_fixed_effects_decals_shadows(
	const struct halo_precompile_settings *settings,
	const struct precompile_map_features *features)
{
	static const short effect_vs[4] = { 65, 2, 12, 66 };
	static const short decal_vs[1] = { 1 };
	static const short shadow_model_vs[1] = { 39 };
	static const short shadow_conv_vs[1] = { 38 };
	static const short shadow_proj_vs[1] = { 29 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;
	int nonlinear, sec_mode, fog_case, layer_mode, blend_case;

	if (features->has_effe)
	{
	/* Effects / particles / contrails (rasterizer_xbox_transparent_geometry.c:1772-1895) */
	for (nonlinear = 0; nonlinear < 2; nonlinear++)
	{
		for (sec_mode = 0; sec_mode < 3; sec_mode++) /* 0=none, 1=2D, 2=zsprite */
		{
			for (fog_case = 0; fog_case < 6; fog_case++) /* 0=no fog, 1..5=5 blend cases */
			{
				int ci;

				csmemset(&ps, 0, sizeof(ps));
				ps.alpha_inputs[0] = 0x18201415;
				ps.alpha_outputs[0] = 0x000000C4;
				ps.final_combiner_inputs_abcd = 0x0000000C;
				ps.final_combiner_inputs_efg = 0x00001C00;
				if (nonlinear)
				{
					ps.rgb_inputs[0] = 0x08080000;
					ps.rgb_outputs[0] = 0x000000C0;
					ps.rgb_inputs[1] = 0x0C0C0000;
					ps.rgb_outputs[1] = 0x000000C0;
					ps.rgb_inputs[2] = 0x250C0508;
					ps.rgb_outputs[2] = 0x00000C00;
					ci = 3;
				}
				else
				{
					ps.rgb_inputs[0] = 0x08050000;
					ps.rgb_outputs[0] = 0x000000C0;
					ci = 1;
				}

				if (sec_mode == 1)
				{
					ps.alpha_inputs[ci] = 0x1C190000;
					ps.alpha_outputs[ci] = 0x000000C0;
					ps.rgb_inputs[ci] = 0x0C090000;
					ps.rgb_outputs[ci] = 0x000000C0;
					ci++;
				}

				if (sec_mode == 2)
				{
					ps.texture_modes = 0x00054421; /* 2D, 2D, DOTPRODUCT, DOT_ZW */
					ps.input_texture = 0x00110000;
					ps.dot_mapping = 0;
				}
				else
				{
					ps.texture_modes = (sec_mode == 1) ? 0x00000021 : 0x00000001;
				}

				if (fog_case > 0)
				{
					switch (fog_case)
					{
					case 1: /* alpha_blend */
						ps.alpha_inputs[ci] = 0x1C140000;
						ps.alpha_outputs[ci] = 0x00000C00;
						break;
					case 2: /* multiply / min */
						ps.rgb_inputs[ci] = 0x0C142034;
						ps.rgb_outputs[ci] = 0x00000C00;
						break;
					case 3: /* double_multiply */
						ps.rgb_inputs[ci] = 0x0C14A034;
						ps.rgb_outputs[ci] = 0x00000C00;
						break;
					case 4: /* add / subtract / max */
						ps.rgb_inputs[ci] = 0x0C140000;
						ps.rgb_outputs[ci] = 0x00000C00;
						break;
					case 5: /* alpha_multiply_add */
						ps.alpha_inputs[ci] = 0x1C140000;
						ps.alpha_outputs[ci] = 0x00000C00;
						ps.rgb_inputs[ci] = 0x0C140000;
						ps.rgb_outputs[ci] = 0x00000C00;
						break;
					}
					ci++;
				}
				ps.combiner_count = (unsigned long)ci;
				init_spec_from_ps(&spec, &ps, 0, 0);
				submit_ps_with_vs(&spec, settings, effect_vs, NUMBEROF(effect_vs));
			}
		}
	}
	}

	if (features->has_deca)
	{
	/* Decals (rasterizer_xbox_decals.c:719-835, ALPHABLENDENABLE = TRUE always) */
	for (layer_mode = 0; layer_mode < 3; layer_mode++) /* 0=at, 1=normal, 2=fog_hack */
	{
		unsigned long at_func = (layer_mode == 0 || layer_mode == 2) ? PRECOMPILE_D3DCMP_GREATER : 0;
		/* add/revsub/max do not overwrite alpha_inputs[1], so cover clean (0) + inherited values */
		static const unsigned long inherited_a1[4] = { 0, 0x341C1420, 0x341C14A0, 0x34180000 };

		for (blend_case = 0; blend_case < 8; blend_case++)
		{
			csmemset(&ps, 0, sizeof(ps));
			ps.texture_modes = 1;
			ps.rgb_outputs[0] = 0x00000C00;
			ps.alpha_outputs[1] = 0x00000C00;
			ps.rgb_outputs[1] = 0x00000C00;
			if (layer_mode == 2)
			{
				ps.combiner_count = 3;
				ps.alpha_inputs[2] = 0x1C151115;
				ps.alpha_outputs[2] = 0x00000C00;
			}
			else
			{
				ps.combiner_count = 2;
			}
			ps.final_combiner_inputs_abcd = 0x0000000C;
			ps.final_combiner_inputs_efg = 0x00001C00;

			if (blend_case < 4)
			{
				/* add / reverse_subtract / max with any inherited alpha_inputs[1] */
				ps.rgb_inputs[0] = 0x08040000;
				ps.rgb_inputs[1] = 0x340C0000;
				ps.alpha_inputs[1] = inherited_a1[blend_case];
			}
			else if (blend_case == 4) /* multiply / min */
			{
				ps.rgb_inputs[0] = 0x28240820;
				ps.rgb_inputs[1] = 0x340C1420;
				ps.alpha_inputs[1] = 0x341C1420;
			}
			else if (blend_case == 5) /* double_multiply */
			{
				ps.rgb_inputs[0] = 0xA8240820;
				ps.rgb_inputs[1] = 0x340C14A0;
				ps.alpha_inputs[1] = 0x341C14A0;
			}
			else if (blend_case == 6) /* alpha_blend */
			{
				ps.rgb_inputs[0] = 0x08040000;
				ps.rgb_inputs[1] = 0x200C0000;
				ps.alpha_inputs[1] = 0x34180000;
			}
			else /* alpha_multiply_add */
			{
				ps.rgb_inputs[0] = 0x08040000;
				ps.rgb_inputs[1] = 0x340C0000;
				ps.alpha_inputs[1] = 0x34180000;
			}
			init_spec_from_ps(&spec, &ps, at_func, 0);
			submit_ps_with_vs(&spec, settings, decal_vs, NUMBEROF(decal_vs));
		}
	}
	}

	/* Shadows: model silhouette (tm=0 and tm=1; target 2 is non-MSAA -> samples=0;
	render_object_shadows runs unconditionally including on custom 3D ui.map) */
	for (layer_mode = 0; layer_mode < 2; layer_mode++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = (unsigned long)layer_mode;
		ps.combiner_count = 1;
		ps.final_combiner_inputs_abcd = 0x00000020;
		ps.final_combiner_inputs_efg = 0x00001800;
		init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, 0);
		submit_ps_with_vs(&spec, settings, shadow_model_vs, NUMBEROF(shadow_model_vs));
	}

	/* Shadows: convolve (rasterizer_xbox_shadows.c:977-985) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00008421;
	ps.combiner_count = 1;
	ps.alpha_inputs[0] = 0x08A009A0;
	ps.alpha_outputs[0] = 0x00030C00;
	ps.rgb_inputs[0] = 0x0AA00BA0;
	ps.rgb_outputs[0] = 0x00030C00;
	ps.final_combiner_inputs_abcd = 0x0C20001C;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, shadow_conv_vs, NUMBEROF(shadow_conv_vs));

	/* Shadows: projection (rasterizer_xbox_shadows.c:732-746, ALPHABLENDENABLE=TRUE) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00000021;
	ps.combiner_count = 4;
	ps.rgb_inputs[0] = 0x14200000;
	ps.rgb_outputs[0] = 0x000000C0;
	ps.rgb_inputs[1] = 0x290C0821;
	ps.rgb_outputs[1] = 0x000000CD;
	ps.rgb_inputs[2] = 0x2C200C2D;
	ps.rgb_outputs[2] = 0x00000C00;
	ps.rgb_inputs[3] = 0x2C020000;
	ps.rgb_outputs[3] = 0x000020D0;
	ps.final_combiner_inputs_abcd = 0x0000002C;
	ps.final_combiner_inputs_efg = 0x00000D00;
	init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, 0);
	submit_ps_with_vs(&spec, settings, shadow_proj_vs, NUMBEROF(shadow_proj_vs));
}

static void precompile_fixed_fog_detail_sun_camo(
	const struct halo_precompile_settings *settings,
	const struct precompile_map_features *features)
{
	static const short fog_world_vs[2] = { 8, 5 };
	static const short fog_model_vs[1] = { 5 };
	static const short fog_screen_vs[1] = { 38 };
	static const short detail_vs[2] = { 33, 11 };
	static const short sun_vs[2] = { 56, 4 };
	static const short sun_conv_vs[1] = { 38 };
	static const short camo_cache_vs[1] = { 4 };
	static const short camo_depth_vs[1] = { 13 };
	static const short camo_distort_vs[1] = { 64 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;
	int alpha_kill_on, layers, edge_tint;

	if (features->has_fog)
	{
	/* Fog screen depth write (no-tex & tex, plus alpha_kill[1] variant on models: environment_fog.c:1408-1467) */
	for (alpha_kill_on = 0; alpha_kill_on < 2; alpha_kill_on++)
	{
		const short *vs = alpha_kill_on ? fog_model_vs : fog_world_vs;
		unsigned long vs_count = alpha_kill_on ? NUMBEROF(fog_model_vs) : NUMBEROF(fog_world_vs);

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = alpha_kill_on ? 0x00000021 : 0;
		ps.combiner_count = 1;
		ps.final_combiner_inputs_efg = 0x00003300;
		init_spec_from_ps(&spec, &ps, 0, 0);
		spec.alpha_kill[1] = (unsigned char)alpha_kill_on;
		submit_ps_with_vs(&spec, settings, vs, vs_count);

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = alpha_kill_on ? 0x00000021 : 1;
		ps.combiner_count = 1;
		ps.alpha_inputs[0] = 0x28110820;
		ps.alpha_outputs[0] = 0x00000C00;
		ps.final_combiner_inputs_efg = 0x00003C00;
		init_spec_from_ps(&spec, &ps, 0, 0);
		spec.alpha_kill[1] = (unsigned char)alpha_kill_on;
		submit_ps_with_vs(&spec, settings, vs, vs_count);
	}

	/* Fog screen layers 1..4 (environment_fog.c:1689-1801) */
	for (layers = 1; layers <= 4; layers++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes =
			1UL |
			((layers > 1 ? 1UL : 0UL) << 5) |
			((layers > 2 ? 1UL : 0UL) << 10) |
			((layers > 3 ? 1UL : 0UL) << 15);
		ps.combiner_count = 0x00011004;
		ps.rgb_inputs[0] = 0x08010902;
		ps.rgb_outputs[0] = 0x00003089;
		ps.alpha_inputs[1] = (0x28UL << 24) | ((layers > 1 ? 0x29UL : 0x20UL) << 16);
		ps.alpha_outputs[1] = 0x000000C0;
		ps.rgb_inputs[1] = 0x0A010B02;
		ps.rgb_outputs[1] = 0x000030AB;
		ps.alpha_inputs[2] =
			((layers > 2 ? 0x2AUL : 0x20UL) << 24) |
			((layers > 3 ? 0x2BUL : 0x20UL) << 16);
		ps.alpha_outputs[2] = 0x000000D0;
		ps.rgb_inputs[2] =
			((layers > 2 ? 0x2AUL : 0x20UL) << 24) |
			((layers > 3 ? 0x0BUL : 0x00UL) << 16) |
			((layers > 2 ? 0x0AUL : 0x00UL) << 8) |
			0x20UL;
		ps.rgb_outputs[2] = 0x00000C00;
		ps.alpha_inputs[3] = 0x1C1D0000;
		ps.alpha_outputs[3] = 0x000000C0;
		ps.rgb_inputs[3] =
			((layers > 1 ? 0x29UL : 0x20UL) << 24) |
			(0x0CUL << 16) |
			((layers > 1 ? 0x09UL : 0x00UL) << 8) |
			0x20UL;
		ps.rgb_outputs[3] = 0x00000C00;
		ps.final_combiner_inputs_abcd = 0x08010F00;
		ps.final_combiner_inputs_efg = 0x0C011C00;
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, fog_screen_vs, NUMBEROF(fog_screen_vs));
	}

	/* Fog screen black clear quad (environment_fog.c:1829-1831) */
	csmemset(&ps, 0, sizeof(ps));
	ps.combiner_count = 1;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, fog_screen_vs, NUMBEROF(fog_screen_vs));
	}

	if (features->has_dobj)
	{
	/* Detail objects (rasterizer_xbox_detail_objects.c:436-445) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.rgb_inputs[0] = 0x08040000;
	ps.rgb_outputs[0] = 0x000000C0;
	ps.alpha_inputs[0] = 0x18140000;
	ps.alpha_outputs[0] = 0x000000C0;
	ps.final_combiner_inputs_abcd = 0x0000000C;
	ps.final_combiner_inputs_efg = 0x00001C00;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, detail_vs, NUMBEROF(detail_vs));
	}

	if (features->has_lens)
	{
	/* Sun glows (rasterizer_xbox_lights.c:296-300, 386-392, 485-496, 884-892, 1043-1054) */
	csmemset(&ps, 0, sizeof(ps));
	ps.combiner_count = 1;
	ps.final_combiner_inputs_efg = 0x00001100;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, sun_vs, NUMBEROF(sun_vs));

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.alpha_inputs[0] = 0x18200000;
	ps.alpha_outputs[0] = 0x000200C0;
	ps.final_combiner_inputs_efg = 0x00001C00;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, sun_vs, NUMBEROF(sun_vs));

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 2;
	ps.alpha_inputs[0] = 0x48200000;
	ps.alpha_outputs[0] = 0x000000C0;
	ps.rgb_inputs[1] = 0x3C011C02;
	ps.rgb_outputs[1] = 0x00000C00;
	ps.final_combiner_inputs_abcd = 0x0C080000;
	ps.final_combiner_inputs_efg = 0x00001400;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, sun_vs, NUMBEROF(sun_vs));

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00000021;
	ps.combiner_count = 1;
	ps.alpha_inputs[0] = 0x19110000;
	ps.alpha_outputs[0] = 0x000100C0;
	ps.final_combiner_inputs_abcd = 0x00000018;
	ps.final_combiner_inputs_efg = 0x00001C00;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, sun_conv_vs, NUMBEROF(sun_conv_vs));

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 0x00008421;
	ps.combiner_count = 2;
	ps.alpha_inputs[0] = 0x08A009A0;
	ps.alpha_outputs[0] = 0x00000C00;
	ps.rgb_inputs[0] = 0x0AA00BA0;
	ps.rgb_outputs[0] = 0x00000C00;
	ps.rgb_inputs[1] = 0x1C110C11;
	ps.rgb_outputs[1] = 0x00000C00;
	ps.final_combiner_inputs_abcd = 0x0000000C;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, sun_conv_vs, NUMBEROF(sun_conv_vs));
	}

	if (!features->is_main_menu)
	{
	/* Active camouflage: cache copy (active_camouflage.c:387-399) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.final_combiner_inputs_abcd = 0x00000008;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, camo_cache_vs, NUMBEROF(camo_cache_vs));

	/* Active camouflage: depth-only prepass (active_camouflage.c:575-646, opaque alpha-tested) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.final_combiner_inputs_efg = 0x00001800;
	init_spec_from_ps(&spec, &ps, PRECOMPILE_D3DCMP_GREATER, active_msaa_samples(settings));
	submit_ps_with_vs(&spec, settings, camo_depth_vs, NUMBEROF(camo_depth_vs));

	/* Active camouflage: distortion (active_camouflage.c:848-900) */
	for (edge_tint = 0; edge_tint < 2; edge_tint++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = (3UL) | (0x11UL << 5) | (0x09UL << 10); /* CUBEMAP, DOTPRODUCT, DOT_ST */
		ps.input_texture = 0;
		/* PS_DOTMAPPING(0, 1, 1, 0): stage 1 at bits 0..3, stage 2 at bits 4..7 */
		ps.dot_mapping = 0x00000011UL;
		ps.combiner_count = 2;
		ps.rgb_inputs[0] = edge_tint ? 0x38201804 : 0x04200000;
		ps.rgb_outputs[0] = 0x00000C00;
		ps.rgb_inputs[1] = 0x3420140C;
		ps.rgb_outputs[1] = 0x00000C00;
		ps.final_combiner_inputs_abcd = 0x0A0C0000;
		ps.final_combiner_inputs_efg = 0x00001100;
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, camo_distort_vs, NUMBEROF(camo_distort_vs));
	}
	}
}

static void precompile_fixed_screen_effects_hud_ui(
	const struct halo_precompile_settings *settings,
	const struct precompile_map_features *features)
{
	/* Exact vertex_shader_table indices from vertex_shader_translation_tables:
	screen effects (screen_effect.c:699) -> 38;
	screen flash (screen_effect.c:1532) & motion sensor (motion_sensor.c:197) -> (4,8,0) = 4;
	dynavobgeom HUD meters & UI/HUD quads (dynavobgeom.c:142-144) -> (4,8,1) = 3;
	text (text.c:372,430) -> (4,8,0/1) = {4, 3}. */
	static const short screen_vs[1] = { 38 };
	static const short screen_perm0_vs[1] = { 4 };
	static const short screen_perm1_vs[1] = { 3 };
	static const short text_vs[2] = { 4, 3 };
	static const short widget_vs[1] = { 56 };
	static const short ff_vs[1] = { -1 };
	struct pixel_shader_definition ps;
	struct halo_precompile_pixel_shader spec;
	int mode, base_case, le_mode, desat_mode, desat_add, flash_type;
	int flash_neg, ce_ch, hud_mode, m1, m2, aw, at;

	if (!features->is_main_menu)
	{
	/* Screen effect: video pass 0 & pass 1 (screen_effect.c:889-928) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.final_combiner_inputs_abcd = 0x00000008;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, screen_vs, NUMBEROF(screen_vs));

	for (mode = 0; mode < 3; mode++)
	{
		static const unsigned long scales[3] = { 0x00, 0x10, 0x20 };

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 0x00000421;
		ps.combiner_count = 4;
		ps.alpha_inputs[0] = 0x3120111A;
		ps.alpha_outputs[0] = 0x00000C00;
		ps.rgb_inputs[0] = 0x3120110A;
		ps.rgb_outputs[0] = 0x00000C00;
		ps.rgb_inputs[1] = 0x0C091C19;
		ps.rgb_outputs[1] = 0x000000C4;
		ps.rgb_inputs[2] = 0x08080000;
		ps.rgb_outputs[2] = 0x000000D0;
		ps.rgb_inputs[3] = 0x0D0D0820;
		ps.rgb_outputs[3] = (scales[mode] << 12) | 0x000000D8;
		ps.final_combiner_inputs_abcd = 0x2C0D0800;
		ps.final_combiner_inputs_efg = 0x00000400;
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, screen_vs, NUMBEROF(screen_vs));
	}

	/* Screen effect: non-video convolution + light enhancement + desaturation (screen_effect.c:963-1127) */
	for (base_case = 0; base_case < 5; base_case++)
	{
		/* 0=conv_none pass1, 1=conv_none pass0, 2=conv_none pass1_mask, 3=conv_mask, 4=conv_nomask */
		boolean conv_mask = (base_case == 2 || base_case == 3);

		for (le_mode = 0; le_mode < 3; le_mode++) /* 0=off, 1=nomask, 2=mask */
		{
			if (le_mode == 2 && !conv_mask)
				continue;
			for (desat_mode = 0; desat_mode < 3; desat_mode++) /* 0=off, 1=nomask, 2=mask */
			{
				if (desat_mode == 2 && !conv_mask)
					continue;
				for (desat_add = 0; desat_add < (desat_mode ? 2 : 1); desat_add++)
				{
					short cc = 0;
					unsigned long le_in = (le_mode == 2) ? 0x68UL : 0x20UL;
					unsigned long ds_in = (desat_mode == 2) ? 0x68UL : 0x20UL;

					csmemset(&ps, 0, sizeof(ps));
					if (base_case == 0)
					{
						ps.texture_modes = 1;
						ps.rgb_inputs[0] = 0x08200000;
						ps.rgb_outputs[0] = 0x000000C0;
						cc = 1;
						ps.final_combiner_inputs_efg = 0x00000800;
						ps.final_combiner_inputs_abcd = 0x0000000C;
					}
					else if (base_case == 1)
					{
						ps.texture_modes = 1;
						ps.rgb_inputs[0] = 0x08200000;
						ps.rgb_outputs[0] = 0x000000C0;
						cc = 1;
						ps.final_combiner_inputs_efg = 0;
						ps.final_combiner_inputs_abcd = 0x0000000C;
					}
					else if (base_case == 2)
					{
						ps.texture_modes = 0x00000021;
						ps.rgb_inputs[0] = 0x09200000;
						ps.rgb_outputs[0] = 0x000000C0;
						cc = 1;
						ps.final_combiner_inputs_efg = 0x00000800;
						ps.final_combiner_inputs_abcd = 0x0000000C;
					}
					else if (base_case == 3)
					{
						ps.texture_modes = 0x00008421;
						ps.rgb_inputs[0] = 0x89208A20;
						ps.rgb_outputs[0] = 0x00000C00;
						ps.rgb_inputs[1] = 0xCC118B11;
						ps.rgb_outputs[1] = 0x00000C00;
						ps.rgb_inputs[2] = 0xCC20A020;
						ps.rgb_outputs[2] = 0x00000C00;
						ps.rgb_inputs[3] = 0x3809180C;
						ps.rgb_outputs[3] = 0x00000C00;
						cc = 4;
						ps.final_combiner_inputs_efg = 0x00000800;
						ps.final_combiner_inputs_abcd = 0x0000000C;
					}
					else
					{
						ps.texture_modes = 0x00008421;
						ps.rgb_inputs[0] = 0x88208920;
						ps.rgb_outputs[0] = 0x00030C00;
						ps.rgb_inputs[1] = 0x8A208B20;
						ps.rgb_outputs[1] = 0x00030D00;
						ps.rgb_inputs[2] = 0xCC20CD20;
						ps.rgb_outputs[2] = 0x00030C00;
						ps.rgb_inputs[3] = 0xCC20A020;
						ps.rgb_outputs[3] = 0x00000C00;
						cc = 4;
						ps.final_combiner_inputs_efg = 0;
						ps.final_combiner_inputs_abcd = 0x0000000C;
					}

					ps.alpha_inputs[cc] = (le_in << 16) | ds_in | 0x11001200UL;
					ps.alpha_outputs[cc] = 0x000000CD;

					if (le_mode > 0)
					{
						ps.rgb_inputs[cc] = 0x2C2C0000;
						ps.rgb_outputs[cc] = 0x00000D00;
						cc++;
						ps.rgb_inputs[cc] = 0x0D0D0000;
						ps.rgb_outputs[cc] = 0x00000D00;
						cc++;
						ps.final_combiner_inputs_abcd = 0x3C0C2D00;
						ps.final_combiner_inputs_efg = (conv_mask ? 8UL : 0UL) << 8;
					}
					if (desat_mode > 0)
					{
						if (le_mode > 0)
						{
							ps.rgb_inputs[cc] = 0x3C0C1C2D;
							ps.rgb_outputs[cc] = 0x00000C00;
							cc++;
						}
						ps.rgb_inputs[cc] = 0x0C010000;
						ps.rgb_outputs[cc] = 0x000020D0;
						cc++;
						ps.final_combiner_inputs_abcd = desat_add ? 0x1D0F000C : 0x1D0F0C00;
						ps.final_combiner_inputs_efg = ((conv_mask ? 8UL : 0UL) | 0x00010D00UL) << 8;
					}
					if (cc <= 8)
					{
						ps.combiner_count = (unsigned long)cc | 0x00011000UL;
						init_spec_from_ps(&spec, &ps, 0, 0);
						submit_ps_with_vs(&spec, settings, screen_vs, NUMBEROF(screen_vs));
					}
				}
			}
		}
	}

	/* HUD meter (rasterizer_xbox_dynavobgeom.c:445-481) */
	for (flash_neg = 0; flash_neg < 2; flash_neg++)
	{
		for (ce_ch = 0; ce_ch < 2; ce_ch++)
		{
			/* MCC Gearbox HUD meters set hires_coverage/point_threshold regardless of display.high_res_hud */
			int hud_modes = (settings->high_res_hud || mcc_cache_tags_loaded()) ? 3 : 1;

			for (hud_mode = 0; hud_mode < hud_modes; hud_mode++)
			{
				csmemset(&ps, 0, sizeof(ps));
				ps.texture_modes = 1;
				ps.combiner_count = 0x00011104;
				ps.alpha_inputs[0] = 0x12081208;
				ps.rgb_inputs[0] = 0x1120E820;
				ps.alpha_outputs[0] = 0x00020C00;
				ps.rgb_outputs[0] = 0x00020C00;
				ps.alpha_inputs[1] = 0x6C200000;
				ps.alpha_outputs[1] = 0x000000C0;
				ps.rgb_inputs[1] = 0x3C011C02;
				ps.rgb_outputs[1] = 0x00000C00;
				ps.alpha_inputs[2] = 0x0820B220;
				ps.alpha_outputs[2] = 0x00000C00;
				ps.rgb_inputs[2] = 0x0C201C00UL | (flash_neg ? 0x000000E2UL : 0x00000002UL);
				ps.rgb_outputs[2] = 0x00000C00;
				ps.alpha_inputs[3] = 0x12201120;
				ps.alpha_outputs[3] = 0x00004C00;
				ps.rgb_inputs[3] = 0x0C200120;
				ps.rgb_outputs[3] = 0x00004C00;
				ps.final_combiner_inputs_abcd = 0x0C180000;
				ps.final_combiner_inputs_efg = 0x00001C00;
				init_spec_from_ps(&spec, &ps, 0, 0);
				spec.alpha_kill[0] = 1;
				spec.ce_meter_channels = (unsigned char)ce_ch;
				spec.coverage_alpha = (hud_mode >= 1) ? 1 : 0;
				spec.point_threshold = (hud_mode == 2) ? 1 : 0;
				submit_ps_with_vs(&spec, settings, screen_perm1_vs, NUMBEROF(screen_perm1_vs));
			}
		}
	}
	}

	/* Screen flash (rasterizer_xbox_screen_effect.c:1415-1575; runs unconditionally
	including scripted fade_in/fade_out on ui.map) */
	{
		static const unsigned long flash_rgb[5] =
			{ 0x01200000, 0x01201140, 0x01201120, 0x01411120, 0x11200000 };
		static const unsigned long flash_alpha[5] =
			{ 0x11200000, 0, 0, 0, 0 };

		for (flash_type = 0; flash_type < 5; flash_type++)
		{
			csmemset(&ps, 0, sizeof(ps));
			ps.combiner_count = 1;
			ps.alpha_inputs[0] = flash_alpha[flash_type];
			ps.alpha_outputs[0] = 0x00000C00;
			ps.rgb_inputs[0] = flash_rgb[flash_type];
			ps.rgb_outputs[0] = 0x00000C00;
			ps.final_combiner_inputs_abcd = 0x0000000C;
			ps.final_combiner_inputs_efg = 0x00001C00;
			init_spec_from_ps(&spec, &ps, 0, 0);
			submit_ps_with_vs(&spec, settings, screen_perm0_vs, NUMBEROF(screen_perm0_vs));
		}
	}

	/* HUD & menu screen geometry quads (rasterizer_xbox_dynavobgeom.c:483-640) */
	for (aw = 0; aw < 2; aw++)
	{
		/* 1-map quad */
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 1;
		ps.rgb_outputs[0] = 0x00000089;
		ps.alpha_outputs[0] = 0x00000089;
		ps.rgb_inputs[0] = 0x08010902;
		ps.alpha_inputs[0] = 0x18111912;
		ps.rgb_inputs[1] = 0x0A010804;
		ps.rgb_outputs[1] = 0x000000AC;
		ps.alpha_inputs[1] = 0x1A111814;
		ps.alpha_outputs[1] = 0x000000AC;
		ps.combiner_count = 0x00011102;
		ps.final_combiner_inputs_abcd = aw ? 0x0C1C0000 : 0x0000000C;
		ps.final_combiner_inputs_efg = 0x00001C00;
		init_spec_from_ps(&spec, &ps, 0, 0);
		submit_ps_with_vs(&spec, settings, screen_perm1_vs, NUMBEROF(screen_perm1_vs));

		/* 2-map quads (6 blend functions) and 3-map quads (gameplay HUD + main-menu plasma panel) */
		for (m1 = 0; m1 < 6; m1++)
		{
			int max_m2 = features->is_main_menu ? (m1 == 5 ? 1 : 0) : 5;

			/* 2-map (m2 == -1) and 3-map (m2 >= 0) */
			for (m2 = -1; m2 < max_m2; m2++)
			{
				int plasma_variants = (m1 == 5 && m2 == 0) ? 2 : 1;
				int pf;

				for (pf = 0; pf < plasma_variants; pf++)
				{
					int ci = 2;

					csmemset(&ps, 0, sizeof(ps));
					ps.texture_modes = (m2 >= 0) ? 0x00000421 : 0x00000021;
					ps.rgb_outputs[0] = 0x00000089;
					ps.alpha_outputs[0] = 0x00000089;
					ps.rgb_inputs[0] = 0x08010902;
					ps.alpha_inputs[0] = 0x18111912;
					ps.rgb_inputs[1] = 0x0A010804;
					ps.rgb_outputs[1] = 0x000000AC;
					ps.alpha_inputs[1] = 0x1A111814;
					ps.alpha_outputs[1] = 0x000000AC;

					switch (m1)
					{
					case 0: /* alpha_blend */
						ps.rgb_inputs[2] = 0x0C200920;
						ps.alpha_inputs[2] = 0x1C201920;
						ps.alpha_outputs[2] = 0x00000C00;
						ps.rgb_outputs[2] = 0x00000C00;
						break;
					case 1: /* multiply */
						ps.rgb_inputs[2] = 0x0C090000;
						ps.rgb_outputs[2] = 0x000000C0;
						ps.alpha_inputs[2] = 0x1C190000;
						ps.alpha_outputs[2] = 0x000000C0;
						break;
					case 2: /* double_multiply */
						ps.rgb_inputs[2] = 0x0C20E920;
						ps.alpha_inputs[2] = 0x1C20F920;
						ps.alpha_outputs[2] = 0x00000C00;
						ps.rgb_outputs[2] = 0x00000C00;
						break;
					case 3: /* add */
						ps.rgb_inputs[2] = 0x0C090000;
						ps.rgb_outputs[2] = 0x000100C0;
						ps.alpha_inputs[2] = 0x1C190000;
						ps.alpha_outputs[2] = 0x000100C0;
						break;
					case 4: /* reverse_subtract */
						ps.rgb_inputs[2] = 0x0C090000;
						ps.rgb_outputs[2] = 0x000020C0;
						ps.alpha_inputs[2] = 0x1C190000;
						ps.alpha_outputs[2] = 0x000000C0;
						break;
					case 5: /* min (plasma) */
						ps.alpha_inputs[2] = 0x0820A920;
						ps.rgb_inputs[2] = 0x1920B820;
						ps.alpha_outputs[2] = 0x00000C00;
						ps.rgb_outputs[2] = 0x00000C00;
						ps.alpha_inputs[3] = 0x1C1C0C0C;
						ps.alpha_outputs[3] = 0x00024C00;
						ps.alpha_inputs[4] = 0x00005C5C;
						ps.alpha_outputs[4] = 0x00004D00;
						ci = 5;
						ps.alpha_outputs[5] = 0x00000C00;
						ps.rgb_inputs[5] = 0x1CA01DA0;
						ps.rgb_outputs[5] = 0x00000C00;
						break;
					}
					ci++;

					if (m2 >= 0)
					{
						switch (m2)
						{
						case 0: /* alpha_blend */
							if (m1 == 5)
								ps.rgb_inputs[ci] = 0x0C010A00UL | (pf ? 0x04UL : 0x20UL);
							else
								ps.rgb_inputs[ci] = 0x0C200A20;
							ps.rgb_outputs[ci] = 0x00000C00;
							ps.alpha_inputs[ci] = 0x1C201A20;
							ps.alpha_outputs[ci] = 0x00000C00;
							break;
						case 1: /* multiply */
							ps.rgb_inputs[ci] = 0x0C0A0000;
							ps.rgb_outputs[ci] = 0x000000C0;
							ps.alpha_inputs[ci] = 0x1C1A0000;
							ps.alpha_outputs[ci] = 0x000000C0;
							break;
						case 2: /* double_multiply */
							ps.rgb_inputs[ci] = 0x0C20EA20;
							ps.rgb_outputs[ci] = 0x00000C00;
							ps.alpha_inputs[ci] = 0x1C20FA20;
							ps.alpha_outputs[ci] = 0x00000C00;
							break;
						case 3: /* add */
							ps.rgb_inputs[ci] = 0x0C0A0000;
							ps.rgb_outputs[ci] = 0x000100C0;
							ps.alpha_inputs[ci] = 0x1C1A0000;
							ps.alpha_outputs[ci] = 0x000100C0;
							break;
						case 4: /* reverse_subtract */
							ps.rgb_inputs[ci] = 0x0C0A0000;
							ps.rgb_outputs[ci] = 0x000020C0;
							ps.alpha_inputs[ci] = 0x1C1A0000;
							ps.alpha_outputs[ci] = 0x000000C0;
							break;
						}
						ci++;
					}
					ps.combiner_count = (unsigned long)ci | 0x00011100UL;
					ps.final_combiner_inputs_abcd = aw ? 0x0C1C0000 : 0x0000000C;
					ps.final_combiner_inputs_efg = 0x00001C00;
					init_spec_from_ps(&spec, &ps, 0, 0);
					submit_ps_with_vs(&spec, settings, screen_perm1_vs, NUMBEROF(screen_perm1_vs));
				}
			}
		}
	}

	if (!features->is_main_menu)
	{
	/* Motion sensor (rasterizer_xbox_motion_sensor.c:225-229, 436-445, 482-487) */
	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.final_combiner_inputs_abcd = 0x08040000;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, screen_perm0_vs, NUMBEROF(screen_perm0_vs));

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.rgb_inputs[0] = 0x08040000;
	ps.rgb_outputs[0] = 0x000000C0;
	ps.alpha_inputs[0] = 0x18140000;
	ps.alpha_outputs[0] = 0x000000C0;
	ps.final_combiner_inputs_abcd = 0x0000000C;
	ps.final_combiner_inputs_efg = 0x00001C00;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, screen_perm0_vs, NUMBEROF(screen_perm0_vs));

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 1;
	ps.final_combiner_inputs_abcd = 0x00000008;
	ps.final_combiner_inputs_efg = 0x00001800;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, screen_perm0_vs, NUMBEROF(screen_perm0_vs));
	}

	/* Text (rasterizer_xbox_text.c:379-423, covers both alpha_test=0 and inherited D3DCMP_GREATER) */
	for (at = 0; at < 2; at++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 1;
		ps.rgb_outputs[0] = 0x00000089;
		ps.alpha_outputs[0] = 0x00000089;
		ps.rgb_inputs[0] = 0x08010902;
		ps.alpha_inputs[0] = 0x18111912;
		ps.rgb_inputs[1] = 0x0A010804;
		ps.rgb_outputs[1] = 0x000000AC;
		ps.alpha_inputs[1] = 0x1A111814;
		ps.alpha_outputs[1] = 0x000000AC;
		ps.combiner_count = 0x00011102;
		ps.final_combiner_inputs_abcd = 0x0000000C;
		ps.final_combiner_inputs_efg = 0x00001C00;
		init_spec_from_ps(&spec, &ps, at ? PRECOMPILE_D3DCMP_GREATER : 0, 0);
		submit_ps_with_vs(&spec, settings, text_vs, NUMBEROF(text_vs));
	}

	/* Widgets: occlusion test & lens flare sprite (rasterizer_xbox_widgets.c:445-453, 536-584) */
	csmemset(&ps, 0, sizeof(ps));
	ps.combiner_count = 1;
	ps.final_combiner_inputs_abcd = 0x00000020;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, widget_vs, NUMBEROF(widget_vs));
	if (settings->is_gles && settings->atomic_counters)
	{
		spec.count_samples = 1;
		submit_ps_with_vs(&spec, settings, widget_vs, NUMBEROF(widget_vs));
	}

	csmemset(&ps, 0, sizeof(ps));
	ps.texture_modes = 1;
	ps.combiner_count = 3;
	ps.rgb_inputs[0] = 0x08080000;
	ps.rgb_outputs[0] = 0x000000C0;
	ps.rgb_inputs[1] = 0x0C0C0000;
	ps.rgb_outputs[1] = 0x000000D0;
	ps.rgb_inputs[2] = 0x04082415;
	ps.rgb_outputs[2] = 0x00000045;
	ps.final_combiner_inputs_abcd = 0x050F0004;
	ps.final_combiner_inputs_efg = 0x0C0D1400;
	init_spec_from_ps(&spec, &ps, 0, 0);
	submit_ps_with_vs(&spec, settings, widget_vs, NUMBEROF(widget_vs));

	/* Loading screen progress bar (progress_bar.c:2218-2241, fixed-function VS, at=0/D3DCMP_GREATER) */
	for (at = 0; at < 2; at++)
	{
		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 0x00008421;
		ps.combiner_count = 3;
		ps.rgb_inputs[0] = 0x08A009A0;
		ps.rgb_outputs[0] = 0x00000C00;
		ps.rgb_inputs[1] = 0x0AA00BA0;
		ps.rgb_outputs[1] = 0x00000D00;
		ps.rgb_inputs[2] = 0x0CA00DA0;
		ps.rgb_outputs[2] = 0x00000C00;
		ps.alpha_inputs[0] = 0x14200000;
		ps.alpha_outputs[0] = 0x000000C0;
		ps.final_combiner_inputs_abcd = 0x0000000C;
		ps.final_combiner_inputs_efg = 0x00001C00;
		init_spec_from_ps(&spec, &ps, at ? PRECOMPILE_D3DCMP_GREATER : 0, 0);
		submit_ps_with_vs(&spec, settings, ff_vs, NUMBEROF(ff_vs));

		csmemset(&ps, 0, sizeof(ps));
		ps.texture_modes = 0x00000021;
		ps.combiner_count = 1;
		ps.rgb_inputs[0] = 0x08040000;
		ps.rgb_outputs[0] = 0x000000C0;
		ps.alpha_inputs[0] = 0x14190000;
		ps.alpha_outputs[0] = 0x000000C0;
		ps.final_combiner_inputs_abcd = 0x200C0000;
		ps.final_combiner_inputs_efg = 0x00001C00;
		init_spec_from_ps(&spec, &ps, at ? PRECOMPILE_D3DCMP_GREATER : 0, 0);
		submit_ps_with_vs(&spec, settings, ff_vs, NUMBEROF(ff_vs));
	}
}

/* ---------- map shader tag walker */

static boolean map_has_tag_group(tag group_tag)
{
	struct tag_iterator iterator;

	tag_iterator_new(&iterator, group_tag);
	return tag_iterator_next(&iterator) != NONE;
}

static void precompile_map_tags(
	const struct halo_precompile_settings *settings,
	struct precompile_map_features *features)
{
	struct scenario *scenario = global_scenario_try_and_get();
	struct tag_iterator iterator;
	long tag_index;
	boolean mcc_loaded = mcc_cache_tags_loaded();
	unsigned char msaa = active_msaa_samples(settings);

	/* Compact bitmasks deduplicate tag-derived permutations before building pixel_shader_definition */
	unsigned long senv_lightmap_mask = 0;        /* bit = (illum<<2)|(at<<1)|mcc */
	unsigned long senv_diffuse_mask = 0;         /* bit = type*9 + detail*3 + micro */
	unsigned long senv_spec_light_mask = 0;      /* bit = (mask<<2)|(over<<1)|shiny */
	unsigned long senv_spec_lm_mask = 0;         /* bit = (mask<<2)|(over<<1)|shiny */
	unsigned long senv_refl_mask = 0;            /* bit = kind*4 + bump_none*2 + bump_mask */
	unsigned long senv_model_mask = 0;           /* bit = detail*4 + fog*2 + at */

	csmemset(features, 0, sizeof(*features));
	features->is_main_menu = (scenario != NULL && scenario->type == _scenario_type_main_menu);
	features->has_deca = map_has_tag_group('deca');
	features->has_dobj = map_has_tag_group('dobc');
	features->has_fog = map_has_tag_group('fog ');
	features->has_lens = map_has_tag_group('lens');
	features->has_effe =
		map_has_tag_group('part') ||
		map_has_tag_group('cont') ||
		map_has_tag_group('pctl') ||
		map_has_tag_group('effe') ||
		map_has_tag_group('rain') ||
		map_has_tag_group('elec') ||
		map_has_tag_group('ant!') ||
		map_has_tag_group('glw!');

	tag_iterator_new(&iterator, SHADER_DEFINITION_TAG);
	while ((tag_index = tag_iterator_next(&iterator)) != NONE)
	{
		struct shader *shader = shader_definition_get(tag_index);

		if (!shader)
			continue;
		switch (shader->base.type)
		{
		case PRECOMPILE_SHADER_TYPE_ENVIRONMENT:
		{
			struct precompile_senv_definition *senv = (struct precompile_senv_definition *)shader;
			boolean alpha_tested = TEST_FLAG(senv->flags, PRECOMPILE_SENV_ALPHA_TESTED_BIT);
			boolean bump_is_mask = TEST_FLAG(senv->flags, PRECOMPILE_SENV_BUMP_IS_SPECULAR_MASK_BIT);
			boolean true_fog = TEST_FLAG(senv->flags, PRECOMPILE_SENV_TRUE_ATMOSPHERIC_FOG_BIT);
			boolean has_illum = senv->self_illumination.map.index != NONE;
			boolean mcc_bump = mcc_loaded && (senv->flags & 8) && !(senv->flags & 2);
			boolean bump_none = senv->diffuse.bump_map.index == NONE;
			short env_type = senv->type;
			short detail_fn = senv->diffuse.detail_map_function;
			short micro_fn = senv->diffuse.micro_detail_map_function;

			features->has_senv = TRUE;

			senv_lightmap_mask |= 1UL << ((has_illum ? 4 : 0) | (alpha_tested ? 2 : 0) | (mcc_bump ? 1 : 0));

			if (env_type >= 0 && env_type < PRECOMPILE_NUMBER_OF_SENV_TYPES &&
				detail_fn >= 0 && detail_fn < PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS &&
				micro_fn >= 0 && micro_fn < PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS)
			{
				senv_diffuse_mask |= 1UL << (env_type * 9 + detail_fn * 3 + micro_fn);
			}

			if (detail_fn >= 0 && detail_fn < PRECOMPILE_NUMBER_OF_DETAIL_FUNCTIONS)
			{
				senv_model_mask |= 1UL << (detail_fn * 4 + (true_fog ? 2 : 0) + (alpha_tested ? 1 : 0));
			}

			if (senv->specular.brightness > 0.0f)
			{
				unsigned long bit = 1UL << (
					(bump_is_mask ? 4 : 0) |
					(TEST_FLAG(senv->specular.flags, PRECOMPILE_SENV_SPECULAR_OVERBRIGHT_BIT) ? 2 : 0) |
					(TEST_FLAG(senv->specular.flags, PRECOMPILE_SENV_SPECULAR_EXTRA_SHINY_BIT) ? 1 : 0));

				senv_spec_light_mask |= bit;
				if (TEST_FLAG(senv->specular.flags, PRECOMPILE_SENV_SPECULAR_LIGHTMAP_BIT))
					senv_spec_lm_mask |= bit;
			}

			if (senv->reflection.view_perpendicular_brightness > 0.0f ||
				senv->reflection.view_parallel_brightness > 0.0f)
			{
				if (TEST_FLAG(senv->reflection.flags, PRECOMPILE_SENV_REFLECTION_DYNAMIC_MIRROR_BIT))
				{
					senv_refl_mask |= 1UL << (2 * 4 + (bump_none ? 2 : 0) + (bump_is_mask ? 1 : 0));
				}
				if (senv->reflection.cube_map.index != NONE)
				{
					short rtype = senv->reflection.type;

					if ((rtype == PRECOMPILE_SENV_REFLECTION_BUMPED_CUBE_MAP ||
						rtype == PRECOMPILE_SENV_REFLECTION_BUMPED_RADIOSITY) &&
						(bump_is_mask || bump_none))
					{
						rtype = PRECOMPILE_SENV_REFLECTION_FLAT_CUBE_MAP;
					}
					if (rtype == PRECOMPILE_SENV_REFLECTION_BUMPED_CUBE_MAP ||
						rtype == PRECOMPILE_SENV_REFLECTION_BUMPED_RADIOSITY)
					{
						senv_refl_mask |= 1UL << (0 * 4 + 0 + (bump_is_mask ? 1 : 0));
					}
					else if (rtype == PRECOMPILE_SENV_REFLECTION_FLAT_CUBE_MAP)
					{
						senv_refl_mask |= 1UL << (1 * 4 + (bump_none ? 2 : 0) + (bump_is_mask ? 1 : 0));
					}
				}
			}
			break;
		}

		case PRECOMPILE_SHADER_TYPE_MODEL:
		{
			struct precompile_soso_definition *soso = (struct precompile_soso_definition *)shader;
			boolean alpha_blended_decal = TEST_FLAG(soso->flags, PRECOMPILE_SOSO_ALPHA_BLENDED_DECAL_BIT);
			boolean alpha_tested = !alpha_blended_decal &&
				!TEST_FLAG(soso->flags, PRECOMPILE_SOSO_NOT_ALPHA_TESTED_BIT);
			struct pixel_shader_definition ps;

			build_model_base_ps(
				&ps,
				soso->detail_function,
				soso->detail_mask,
				TEST_FLAG(soso->flags, PRECOMPILE_SOSO_DETAIL_AFTER_REFLECTION_BIT),
				TEST_FLAG(soso->flags, PRECOMPILE_SOSO_TRUE_ATMOSPHERIC_FOG_BIT));
			submit_model_variants(
				&ps,
				settings,
				alpha_tested ? PRECOMPILE_D3DCMP_GREATER : 0,
				alpha_tested ? msaa : 0);
			break;
		}

		case PRECOMPILE_SHADER_TYPE_TRANSPARENT_CHICAGO:
			emit_schi_shader(settings, shader, mcc_loaded);
			break;

		case PRECOMPILE_SHADER_TYPE_TRANSPARENT_GENERIC:
			emit_sotr_shader(settings, shader);
			break;

		case PRECOMPILE_SHADER_TYPE_TRANSPARENT_WATER:
			features->has_swat = TRUE;
			break;

		case PRECOMPILE_SHADER_TYPE_TRANSPARENT_GLASS:
			features->has_sgla = TRUE;
			break;

		case PRECOMPILE_SHADER_TYPE_TRANSPARENT_METER:
			features->has_smet = TRUE;
			break;

		case PRECOMPILE_SHADER_TYPE_TRANSPARENT_PLASMA:
			features->has_spla = TRUE;
			break;

		default:
			break;
		}
	}

	/* Emit deduplicated senv pass families discovered across the map's tags */
	{
		int bit;

		for (bit = 0; bit < 8; bit++)
		{
			if (senv_lightmap_mask & (1UL << bit))
				emit_senv_lightmap(settings, (bit & 4) != 0, (bit & 2) != 0, (bit & 1) != 0);
		}
		for (bit = 0; bit < 27; bit++)
		{
			if (senv_diffuse_mask & (1UL << bit))
				emit_senv_diffuse_texture(settings, (short)(bit / 9), (short)((bit / 3) % 3), (short)(bit % 3));
		}
		for (bit = 0; bit < 8; bit++)
		{
			if (senv_spec_light_mask & (1UL << bit))
			{
				emit_senv_specular_variant(settings, 0, (bit & 4) != 0, (bit & 2) != 0, (bit & 1) != 0);
				emit_senv_specular_variant(settings, 1, (bit & 4) != 0, (bit & 2) != 0, (bit & 1) != 0);
			}
			if (senv_spec_lm_mask & (1UL << bit))
			{
				emit_senv_specular_variant(settings, 2, (bit & 4) != 0, (bit & 2) != 0, (bit & 1) != 0);
			}
		}
		for (bit = 0; bit < 12; bit++)
		{
			if (senv_refl_mask & (1UL << bit))
				emit_senv_reflection(settings, bit / 4, (bit & 2) != 0, (bit & 1) != 0);
		}
		for (bit = 0; bit < 12; bit++)
		{
			if (senv_model_mask & (1UL << bit))
				emit_senv_on_model(settings, (short)(bit / 4), (bit & 2) != 0, (bit & 1) != 0);
		}
	}
}

/* ---------- public entry points */

void shader_precompile_vertex_shaders(void)
{
	unsigned long handles[NUMBER_OF_VERTEX_SHADERS];
	short i;

	for (i = 0; i < NUMBER_OF_VERTEX_SHADERS; i++)
		handles[i] = vertex_shader_table[i].handle;
	halo_precompile_vertex_shaders(handles, NUMBER_OF_VERTEX_SHADERS);
}

void shader_precompile_new_map(void)
{
	struct halo_precompile_settings settings;
	struct precompile_map_features features;

	halo_precompile_begin(&settings);
	if (!settings.enabled)
		return;

	precompile_map_tags(&settings, &features);
	if (features.has_senv)
		precompile_fixed_environment(&settings);
	if (features.has_swat)
		precompile_fixed_water(&settings);
	precompile_fixed_glass_meter_plasma_cortana(&settings, &features);
	precompile_fixed_effects_decals_shadows(&settings, &features);
	precompile_fixed_fog_detail_sun_camo(&settings, &features);
	precompile_fixed_screen_effects_hud_ui(&settings, &features);

	halo_precompile_end("map");
}
