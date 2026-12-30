/*
NV2A_PSH.C

Translation of Xbox pixel shaders - the NV2A texture shader stages and
register combiners, as held in the pixel shader render states - into GLSL.

A pixel shader runs in three parts:
- texture stages 0-3 (PSTextureModes) fetch t0-t3, some of them using the
  result of an earlier stage (dot product and bump environment modes);
- up to eight general combiner stages (PSRGBInputs/Outputs and
  PSAlphaInputs/Outputs) that each compute A*B, C*D and their sum or mux
  on the registers and write them back;
- the final combiner (PSFinalCombinerInputsABCD/EFG):
  rgb = A*B + (1-A)*C + D, alpha = G.
Register values are clamped to [-1, 1] between stages, as on the hardware.
*/

#include "xgpu.h"
#include "plasma_model_shader.h"
#include "modern_shadows.h"
#include "port_config.h"
#include "mcc_environment_shader.h"

#include <stdio.h>
#include <stdlib.h>

enum
{
	_register_zero = 0,
	_register_c0 = 1,
	_register_c1 = 2,
	_register_fog = 3,
	_register_v0 = 4,
	_register_v1 = 5,
	_register_t0 = 8,
	_register_t1 = 9,
	_register_t2 = 10,
	_register_t3 = 11,
	_register_r0 = 12,
	_register_r1 = 13,
	_register_v1r0_sum = 14,
	_register_ef_product = 15,
};

enum
{
	_mode_none = 0x00,
	_mode_project2d = 0x01,
	_mode_project3d = 0x02,
	_mode_cubemap = 0x03,
	_mode_passthru = 0x04,
	_mode_clipplane = 0x05,
	_mode_bumpenvmap = 0x06,
	_mode_bumpenvmap_luminance = 0x07,
	_mode_brdf = 0x08,
	_mode_dot_st = 0x09,
	_mode_dot_zw = 0x0a,
	_mode_dot_reflect_diffuse = 0x0b,
	_mode_dot_reflect_specular = 0x0c,
	_mode_dot_str_3d = 0x0d,
	_mode_dot_str_cube = 0x0e,
	_mode_dependent_ar = 0x0f,
	_mode_dependent_gb = 0x10,
	_mode_dot_product = 0x11,
	_mode_dot_reflect_specular_constant = 0x12,
};

/* ---------- combiner inputs */

static const char *register_expression(unsigned long reg, int stage, BOOL unique_c0, BOOL unique_c1)
{
	static char buffer[4][32];
	static int next = 0;
	char *result = buffer[next++ & 3];

	switch (reg)
	{
	case _register_c0:
		if (stage < 0)
			return "ps_final_c0";
		snprintf(result, sizeof(buffer[0]), "ps_c0[%d]", unique_c0 ? stage : 0);
		return result;
	case _register_c1:
		if (stage < 0)
			return "ps_final_c1";
		snprintf(result, sizeof(buffer[0]), "ps_c1[%d]", unique_c1 ? stage : 0);
		return result;
	case _register_fog: return "fog";
	case _register_v0: return "v0";
	case _register_v1: return "v1";
	case _register_t0: return "t0";
	case _register_t1: return "t1";
	case _register_t2: return "t2";
	case _register_t3: return "t3";
	case _register_r0: return "r0";
	case _register_r1: return "r1";
	case _register_v1r0_sum: return stage < 0 ? "v1r0_sum" : "vec4(0.0)";
	case _register_ef_product: return stage < 0 ? "ef_product" : "vec4(0.0)";
	default: return "vec4(0.0)";
	}
}

/* one combiner input byte as a vec3 (rgb) or float (alpha) expression */
static void combiner_input(struct xgpu_text *text, unsigned long input, BOOL alpha_portion, int stage,
	BOOL unique_c0, BOOL unique_c1)
{
	unsigned long reg = input & 0x0f;
	BOOL alpha_channel = (input & 0x10) != 0;
	unsigned long mapping = input & 0xe0;
	const char *source = register_expression(reg, stage, unique_c0, unique_c1);
	char value[64];

	if (alpha_portion)
		snprintf(value, sizeof(value), "%s.%s", source, alpha_channel ? "a" : "b");
	else if (alpha_channel)
		snprintf(value, sizeof(value), "vec3(%s.a)", source);
	else
		snprintf(value, sizeof(value), "%s.rgb", source);

	switch (mapping)
	{
	case 0x00: xgpu_text_append(text, "max(%s, 0.0)", value); break;
	case 0x20: xgpu_text_append(text, "(1.0 - clamp(%s, 0.0, 1.0))", value); break;
	case 0x40: xgpu_text_append(text, "(2.0 * max(%s, 0.0) - 1.0)", value); break;
	case 0x60: xgpu_text_append(text, "(1.0 - 2.0 * max(%s, 0.0))", value); break;
	case 0x80: xgpu_text_append(text, "(max(%s, 0.0) - 0.5)", value); break;
	case 0xa0: xgpu_text_append(text, "(0.5 - max(%s, 0.0))", value); break;
	case 0xc0: xgpu_text_append(text, "(%s)", value); break;
	default: xgpu_text_append(text, "(-%s)", value); break;
	}
}

/* final combiner inputs only have the unsigned identity and invert mappings */
static void final_input(struct xgpu_text *text, unsigned long input, BOOL alpha_portion)
{
	unsigned long reg = input & 0x0f;
	BOOL alpha_channel = (input & 0x10) != 0;
	const char *source = register_expression(reg, -1, FALSE, FALSE);
	char value[64];

	if (alpha_portion)
		snprintf(value, sizeof(value), "%s.%s", source, alpha_channel ? "a" : "b");
	else if (alpha_channel)
		snprintf(value, sizeof(value), "vec3(%s.a)", source);
	else
		snprintf(value, sizeof(value), "%s.rgb", source);
	if (input & 0x20)
		xgpu_text_append(text, "(1.0 - clamp(%s, 0.0, 1.0))", value);
	else
		xgpu_text_append(text, "clamp(%s, 0.0, 1.0)", value);
}

static const char *destination_name(unsigned long reg)
{
	switch (reg)
	{
	case _register_v0: return "v0";
	case _register_v1: return "v1";
	case _register_t0: return "t0";
	case _register_t1: return "t1";
	case _register_t2: return "t2";
	case _register_t3: return "t3";
	case _register_r0: return "r0";
	case _register_r1: return "r1";
	default: return NULL;
	}
}

static const char *output_mapping(unsigned long flags)
{
	switch (flags & 0x38)
	{
	case 0x08: return "(%s - 0.5)";
	case 0x10: return "(%s * 2.0)";
	case 0x18: return "((%s - 0.5) * 2.0)";
	case 0x20: return "(%s * 4.0)";
	case 0x30: return "(%s * 0.5)";
	default: return "(%s)";
	}
}

/* ---------- one general combiner stage */

static void combiner_stage(struct xgpu_text *text, const DWORD *state, int stage, BOOL mcc_bump)
{
	DWORD combiner_count = state[D3DRS_PSCOMBINERCOUNT];
	BOOL unique_c0 = (combiner_count & 0x1000) != 0;
	BOOL unique_c1 = (combiner_count & 0x10000) != 0;
	BOOL mux_msb = (combiner_count & 0x100) != 0;
	int portion;

	xgpu_text_append(text, "\t/* combiner stage %d */\n\t{\n", stage);
	for (portion = 0; portion < 2; portion++)
	{
		BOOL alpha = portion == 1;
		DWORD inputs = alpha ? state[D3DRS_PSALPHAINPUTS0 + stage] : state[D3DRS_PSRGBINPUTS0 + stage];
		DWORD outputs = alpha ? state[D3DRS_PSALPHAOUTPUTS0 + stage] : state[D3DRS_PSRGBOUTPUTS0 + stage];
		unsigned long flags = outputs >> 12;
		const char *type = alpha ? "float" : "vec3";
		const char *prefix = alpha ? "a" : "c";
		const char *mapping = output_mapping(flags);
		char mapped[64];

		xgpu_text_append(text, "\t\t%s %sA = ", type, prefix);
		combiner_input(text, (inputs >> 24) & 0xff, alpha, stage, unique_c0, unique_c1);
		xgpu_text_append(text, ";\n\t\t%s %sB = ", type, prefix);
		combiner_input(text, (inputs >> 16) & 0xff, alpha, stage, unique_c0, unique_c1);
		xgpu_text_append(text, ";\n\t\t%s %sC = ", type, prefix);
		combiner_input(text, (inputs >> 8) & 0xff, alpha, stage, unique_c0, unique_c1);
		xgpu_text_append(text, ";\n\t\t%s %sD = ", type, prefix);
		combiner_input(text, inputs & 0xff, alpha, stage, unique_c0, unique_c1);
		xgpu_text_append(text, ";\n");

		if (mcc_bump && !alpha && inputs == 0x484B0A01 && (flags & 0x02))
			mcc_environment_shader_emit(text);
		else if (!alpha && (flags & 0x02))
			xgpu_text_append(text, "\t\tvec3 cAB = vec3(dot(cA, cB));\n");
		else
			xgpu_text_append(text, "\t\t%s %sAB = %sA * %sB;\n", type, prefix, prefix, prefix);
		if (!alpha && (flags & 0x01))
			xgpu_text_append(text, "\t\tvec3 cCD = vec3(dot(cC, cD));\n");
		else
			xgpu_text_append(text, "\t\t%s %sCD = %sC * %sD;\n", type, prefix, prefix, prefix);
		if (flags & 0x04)
		{
			if (mux_msb)
				xgpu_text_append(text, "\t\t%s %sSUM = r0.a >= 0.5 ? %sCD : %sAB;\n", type, prefix, prefix, prefix);
			else
				xgpu_text_append(text, "\t\t%s %sSUM = (int(r0.a * 255.0 + 0.5) & 1) != 0 ? %sCD : %sAB;\n",
					type, prefix, prefix, prefix);
		}
		else
		{
			xgpu_text_append(text, "\t\t%s %sSUM = %sAB + %sCD;\n", type, prefix, prefix, prefix);
		}
		snprintf(mapped, sizeof(mapped), mapping, "%sAB");
		xgpu_text_append(text, "\t\t%sAB = clamp(", prefix);
		xgpu_text_append(text, mapped, prefix);
		xgpu_text_append(text, ", -1.0, 1.0);\n");
		snprintf(mapped, sizeof(mapped), mapping, "%sCD");
		xgpu_text_append(text, "\t\t%sCD = clamp(", prefix);
		xgpu_text_append(text, mapped, prefix);
		xgpu_text_append(text, ", -1.0, 1.0);\n");
		snprintf(mapped, sizeof(mapped), mapping, "%sSUM");
		xgpu_text_append(text, "\t\t%sSUM = clamp(", prefix);
		xgpu_text_append(text, mapped, prefix);
		xgpu_text_append(text, ", -1.0, 1.0);\n");
	}

	/* write back only after both portions have read their inputs */
	for (portion = 0; portion < 2; portion++)
	{
		BOOL alpha = portion == 1;
		DWORD outputs = alpha ? state[D3DRS_PSALPHAOUTPUTS0 + stage] : state[D3DRS_PSRGBOUTPUTS0 + stage];
		unsigned long flags = outputs >> 12;
		const char *prefix = alpha ? "a" : "c";
		const char *component = alpha ? "a" : "rgb";
		const char *ab = destination_name((outputs >> 4) & 0x0f);
		const char *cd = destination_name(outputs & 0x0f);
		const char *sum = destination_name((outputs >> 8) & 0x0f);

		if (ab)
		{
			xgpu_text_append(text, "\t\t%s.%s = %sAB;\n", ab, component, prefix);
			if (!alpha && (flags & 0x80))
				xgpu_text_append(text, "\t\t%s.a = cAB.b;\n", ab);
		}
		if (cd)
		{
			xgpu_text_append(text, "\t\t%s.%s = %sCD;\n", cd, component, prefix);
			if (!alpha && (flags & 0x40))
				xgpu_text_append(text, "\t\t%s.a = cCD.b;\n", cd);
		}
		if (sum)
			xgpu_text_append(text, "\t\t%s.%s = %sSUM;\n", sum, component, prefix);
	}
	xgpu_text_append(text, "\t}\n");
}

/* ---------- texture stages */

static const char *sampler_declaration(unsigned char type)
{
	switch (type)
	{
	case _xgpu_sampler_3d: return "sampler3D";
	case _xgpu_sampler_cube: return "samplerCube";
	default: return "sampler2D";
	}
}

static unsigned long stage_mode(const struct nv2a_pixel_shader_key *key, int stage)
{
	return (key->texture_modes >> (5 * stage)) & 0x1f;
}

/* whether a stage replaces the fragment's depth (DOT_ZW) */
static BOOL replaces_depth(const struct nv2a_pixel_shader_key *key)
{
	int stage;

	for (stage = 1; stage < 4; stage++)
	{
		if (stage_mode(key, stage) == _mode_dot_zw)
			return TRUE;
	}
	return FALSE;
}

static int stage_input(const DWORD *state, int stage)
{
	switch (stage)
	{
	case 2: return (state[D3DRS_PSINPUTTEXTURE] >> 16) & 1;
	case 3: return (state[D3DRS_PSINPUTTEXTURE] >> 20) & 3;
	default: return 0;
	}
}

/* the input texel of a dot product stage, mapped per PSDotMapping */
static void dot_input(struct xgpu_text *text, const DWORD *state, int stage)
{
	unsigned long mapping = (state[D3DRS_PSDOTMAPPING] >> ((stage - 1) * 4)) & 7;
	int input = stage_input(state, stage);

	switch (mapping)
	{
	case 0: xgpu_text_append(text, "t%d.rgb", input); break;
	case 1: xgpu_text_append(text, "((t%d.rgb * 255.0 - 128.0) / 127.0)", input); break;
	case 3: xgpu_text_append(text, "signed_bytes(t%d.rgb)", input); break;
	default: xgpu_text_append(text, "(t%d.rgb * 2.0 - 1.0)", input); break;
	}
}

#ifdef HALO_GLES
/* ES samplers have no LOD bias: pass D3DTSS_MIPMAPLODBIAS to the lookup */
#define SAMPLE_BIAS ", texture_lod_bias[%d]"
#define SHADER_VERSION \
	"precision highp float;\n" \
	"precision highp int;\n" \
	"precision highp sampler2D;\n" \
	"precision highp sampler3D;\n" \
	"precision highp samplerCube;\n"
#else
#define SAMPLE_BIAS ""
#define SHADER_VERSION "#version 450 core\n"
#endif

static void sample(struct xgpu_text *text, const struct nv2a_pixel_shader_key *key, int stage, const char *coordinates)
{
	switch (key->sampler_type[stage])
	{
	case _xgpu_sampler_3d:
		xgpu_text_append(text, "texture(tex%d, (%s).xyz" SAMPLE_BIAS ")", stage, coordinates
#ifdef HALO_GLES
			, stage
#endif
			);
		break;
	case _xgpu_sampler_cube:
		xgpu_text_append(text, "texture(tex%d, (%s).xyz" SAMPLE_BIAS ")", stage, coordinates
#ifdef HALO_GLES
			, stage
#endif
			);
		break;
	default:
		xgpu_text_append(text, "texture(tex%d, (%s).xy * texture_scale[%d].xy" SAMPLE_BIAS ")", stage, coordinates, stage
#ifdef HALO_GLES
			, stage
#endif
			);
		break;
	}
}

/* The effect's ordinary tint multiplies t0.rgb by v1.rgb, then optionally
	by the fog factor. Its final combiner copies that product. Other combiners
	can add colour even in black parts of the primary map. */
static BOOL black_zsprite_adds_nothing(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *state = key->combiner_state;
	int count = state[D3DRS_PSCOMBINERCOUNT] & 0xff;

	return key->additive_zsprite && key->sampler_type[1] == _xgpu_sampler_2d &&
		!key->modern_shadow && !key->alpha_kill[0] && !key->alpha_test_samples &&
		state[D3DRS_PSFINALCOMBINERINPUTSABCD] == 0x0000000c &&
		state[D3DRS_PSRGBINPUTS0] == 0x08050000 && state[D3DRS_PSRGBOUTPUTS0] == 0xc0 &&
		(count == 1 || (count == 2 && state[D3DRS_PSRGBINPUTS0 + 1] == 0x0c140000 &&
			state[D3DRS_PSRGBOUTPUTS0 + 1] == 0xc00)) &&
		!*config_string("debug.gpu_debug_expression") && !config_boolean("debug.gpu_debug_flat");
}

static void texture_stage(struct xgpu_text *text, const struct nv2a_pixel_shader_key *key, int stage)
{
	const DWORD *state = key->combiner_state;
	unsigned long mode = stage_mode(key, stage);
	char coordinates[96];

	xgpu_text_append(text, "\t/* texture stage %d, mode %lu */\n", stage, mode);
	if (key->sampler_type[stage] == _xgpu_sampler_none &&
		mode != _mode_passthru && mode != _mode_clipplane && mode != _mode_dot_product && mode != _mode_dot_zw)
	{
		mode = _mode_none;
	}
	switch (mode)
	{
	case _mode_project2d:
	case _mode_project3d:
		if (stage == 1 && black_zsprite_adds_nothing(key))
		{
			/* The neighbouring fragments may discard. Take the gradients
			before that decision so the depth map retains its mip level. */
			xgpu_text_append(text,
				"\tvec2 depth_uv = (xT1.xy / (xT1.w != 0.0 ? xT1.w : 1.0)) * texture_scale[1].xy;\n"
				"\tvec2 dx = dFdx(depth_uv), dy = dFdy(depth_uv);\n"
				"\tif (all(equal(t0.rgb, vec3(0.0)))) discard;\n"
				"\tt1 = textureGrad(tex1, depth_uv, dx, dy);\n");
			break;
		}
		snprintf(coordinates, sizeof(coordinates), "vec4(xT%d.xyz / (xT%d.w != 0.0 ? xT%d.w : 1.0), 1.0)", stage, stage, stage);
		xgpu_text_append(text, "\tt%d = ", stage);
		sample(text, key, stage, coordinates);
		xgpu_text_append(text, ";\n");
		if (stage == 0 && key->ce_meter_channels)
			xgpu_text_append(text, "\tt0 = t0.aaar;\n");
		if (stage == 0 && key->point_threshold && key->sampler_type[stage] == _xgpu_sampler_2d)
		{
			/* IDs must not be averaged with another segment or corrupted by
			low-alpha artwork. Zero marks the atlas's continuous meters. */
			xgpu_text_append(text,
				"\t{\n\t\tvec2 uv = (%s).xy * texture_scale[0].xy;\n"
				"\t\tivec2 size = textureSize(tex0, 0);\n"
				"\t\tivec2 pixel = clamp(ivec2(floor(uv * vec2(size))), ivec2(0), size - 1);\n"
				"\t\tfloat threshold = texelFetch(tex0, pixel, 0).r;\n"
				"\t\tif (threshold > 0.0) t0.rb = vec2(threshold);\n\t}\n", coordinates);
		}
		break;
	case _mode_cubemap:
		snprintf(coordinates, sizeof(coordinates), "xT%d", stage);
		xgpu_text_append(text, "\tt%d = ", stage);
		sample(text, key, stage, coordinates);
		xgpu_text_append(text, ";\n");
		break;
	case _mode_passthru:
		xgpu_text_append(text, "\tt%d = clamp(xT%d, 0.0, 1.0);\n", stage, stage);
		break;
	case _mode_clipplane:
	{
		unsigned long compare = (state[D3DRS_PSCOMPAREMODE] >> (4 * stage)) & 0xf;
		static const char components[] = "xyzw";
		int component;

		for (component = 0; component < 4; component++)
		{
			xgpu_text_append(text, "\tif (xT%d.%c %s 0.0) discard;\n", stage, components[component],
				(compare & (1 << component)) ? ">=" : "<");
		}
		xgpu_text_append(text, "\tt%d = vec4(0.0);\n", stage);
		break;
	}
	case _mode_bumpenvmap:
	case _mode_bumpenvmap_luminance:
	{
		int input = stage - 1;

		xgpu_text_append(text, "\t{\n\t\tvec2 d = signed_bytes(t%d.rgb).rg;\n", input);
		xgpu_text_append(text, "\t\tvec2 coordinates = xT%d.xy + vec2(bump_matrix[%d].x * d.x + bump_matrix[%d].z * d.y,"
			" bump_matrix[%d].y * d.x + bump_matrix[%d].w * d.y);\n", stage, stage, stage, stage, stage);
		xgpu_text_append(text, "\t\tt%d = ", stage);
		sample(text, key, stage, "vec4(coordinates, 0.0, 1.0)");
		xgpu_text_append(text, ";\n");
		if (mode == _mode_bumpenvmap_luminance)
		{
			xgpu_text_append(text, "\t\tt%d.rgb *= clamp(bump_luminance[%d].x * t%d.b + bump_luminance[%d].y, 0.0, 1.0);\n",
				stage, stage, input, stage);
		}
		xgpu_text_append(text, "\t}\n");
		break;
	}
	case _mode_dot_product:
		xgpu_text_append(text, "\tdot%d = dot(xT%d.xyz, ", stage, stage);
		dot_input(text, state, stage);
		xgpu_text_append(text, ");\n\tt%d = vec4(0.0);\n", stage);
		break;
	case _mode_dot_st:
		xgpu_text_append(text, "\tdot%d = dot(xT%d.xyz, ", stage, stage);
		dot_input(text, state, stage);
		xgpu_text_append(text, ");\n\tt%d = ", stage);
		snprintf(coordinates, sizeof(coordinates), "vec4(dot%d, dot%d, 0.0, 1.0)", stage - 1, stage);
		sample(text, key, stage, coordinates);
		xgpu_text_append(text, ";\n");
		break;
	case _mode_dot_zw:
		xgpu_text_append(text, "\tdot%d = dot(xT%d.xyz, ", stage, stage);
		dot_input(text, state, stage);
		xgpu_text_append(text, ");\n\tt%d = vec4(0.0);\n", stage);
		/* the stage replaces the fragment's depth with the previous stage's
		dot product over its own, in the depth buffer's units (the game's
		z-sprites: a particle's card tested as the rounded puff its second
		map describes, up to its radius nearer than the card, so that the
		surface it stands on doesn't cut it in half). The game's depth
		buffer is 24 bits and its viewport's depth range 0 to 1
		(rasterizer_xbox.c), so the units are 1 / 16777215 of the window's
		depth. A divisor that is not positive (a fragment behind the eye)
		gives the far plane */
		if (stage >= 1)
		{
			xgpu_text_append(text, "\treplaced_depth = dot%d > 0.0 ? clamp(dot%d / dot%d / 16777215.0, 0.0, 1.0) : 1.0;\n",
				stage, stage - 1, stage);
		}
		break;
	case _mode_dot_reflect_diffuse:
		/* the normal takes its third component from stage 3's dot product */
		xgpu_text_append(text, "\tdot%d = dot(xT%d.xyz, ", stage, stage);
		dot_input(text, state, stage);
		xgpu_text_append(text, ");\n\tdot3 = dot(xT3.xyz, ");
		dot_input(text, state, 3);
		xgpu_text_append(text, ");\n\tt%d = ", stage);
		sample(text, key, stage, "vec4(dot1, dot2, dot3, 1.0)");
		xgpu_text_append(text, ";\n");
		break;
	case _mode_dot_reflect_specular:
	case _mode_dot_reflect_specular_constant:
		xgpu_text_append(text, "\tdot%d = dot(xT%d.xyz, ", stage, stage);
		dot_input(text, state, stage);
		xgpu_text_append(text, ");\n\t{\n\t\tvec3 n = vec3(dot1, dot2, dot3);\n");
		if (mode == _mode_dot_reflect_specular)
			xgpu_text_append(text, "\t\tvec3 e = vec3(xT1.w, xT2.w, xT3.w);\n");
		else
			xgpu_text_append(text, "\t\tvec3 e = ps_c0[0].xyz;\n");
		xgpu_text_append(text, "\t\tvec3 r = 2.0 * n * dot(n, e) / max(dot(n, n), 1.0e-20) - e;\n\t\tt%d = ", stage);
		sample(text, key, stage, "vec4(r, 1.0)");
		xgpu_text_append(text, ";\n\t}\n");
		break;
	case _mode_dot_str_3d:
	case _mode_dot_str_cube:
		xgpu_text_append(text, "\tdot%d = dot(xT%d.xyz, ", stage, stage);
		dot_input(text, state, stage);
		xgpu_text_append(text, ");\n\tt%d = ", stage);
		sample(text, key, stage, "vec4(dot1, dot2, dot3, 1.0)");
		xgpu_text_append(text, ";\n");
		break;
	case _mode_dependent_ar:
		snprintf(coordinates, sizeof(coordinates), "vec4(t%d.a, t%d.r, 0.0, 1.0)", stage_input(state, stage), stage_input(state, stage));
		xgpu_text_append(text, "\tt%d = ", stage);
		sample(text, key, stage, coordinates);
		xgpu_text_append(text, ";\n");
		break;
	case _mode_dependent_gb:
		snprintf(coordinates, sizeof(coordinates), "vec4(t%d.g, t%d.b, 0.0, 1.0)", stage_input(state, stage), stage_input(state, stage));
		xgpu_text_append(text, "\tt%d = ", stage);
		sample(text, key, stage, coordinates);
		xgpu_text_append(text, ";\n");
		break;
	default:
		xgpu_text_append(text, "\tt%d = vec4(0.0);\n", stage);
		break;
	}

	/* channels the application marked signed (D3DTSS_COLORSIGN) */
	if (key->color_sign[stage] && mode != _mode_none)
	{
		static const char channels[] = "argb";
		int bit;

		for (bit = 0; bit < 4; bit++)
		{
			if (key->color_sign[stage] & (1 << bit))
				xgpu_text_append(text, "\tt%d.%c = signed_byte(t%d.%c);\n", stage, channels[bit], stage, channels[bit]);
		}
	}
	if (key->alpha_kill[stage] && mode != _mode_none)
		xgpu_text_append(text, "\tif (t%d.a == 0.0) discard;\n", stage);
}

/* ---------- the whole shader */

static const char *comparison_operator(unsigned long function)
{
	switch (function)
	{
	case D3DCMP_NEVER: return NULL;
	case D3DCMP_LESS: return "<";
	case D3DCMP_EQUAL: return "==";
	case D3DCMP_LESSEQUAL: return "<=";
	case D3DCMP_GREATER: return ">";
	case D3DCMP_NOTEQUAL: return "!=";
	case D3DCMP_GREATEREQUAL: return ">=";
	default: return "";
	}
}

/* ---------- per-pixel model lighting

The game lights its models for each vertex: its model lighting programs
(nv2a_vsh.c nv2a_vertex_shader_lighting) sum the ambient light, two distant
lights and two point lights into the diffuse color v0. Halo's models have
few vertices, so the light across a curved surface comes out in facets, and
a point light that passes close lights only the vertices it reaches.
model_lighting computes the same sum for each pixel, from the normal and
world position the vertex program hands on and the same constants
(XGPU_MODEL_LIGHT_COUNT): the same falloff, facing, cone and translucency
terms, clamped where the programs clamp them. The diffuse alpha, which the
programs write apart (0, or planar fog's), is kept. */

static void model_lighting(struct xgpu_text *text, BOOL point_lights, BOOL plasma_model, int modern_shadow, BOOL early_coverage)
{
	int light;
#ifdef HALO_GLES
	modern_shadow = FALSE;
#endif

#ifndef HALO_ANDROID
	if (point_lights && plasma_model)
		plasma_model_emit_pixel(text);
#else
	(void)plasma_model;
#endif

	xgpu_text_append(text,
		"uniform vec4 model_lights[%d];\n"
		"in vec4 xWorldNormal;\n"
		"%s"
		"vec3 model_lighting()\n"
		"{\n"
		/* the normal's direction between the vertices, at the length the
		vertices' normals have, as the programs light by it unnormalized
		(shorter than 1 on some models: the first-person weapons) */
		"\tvec3 n = xWorldNormal.xyz * (xWorldNormal.w * inversesqrt(max(dot(xWorldNormal.xyz, xWorldNormal.xyz), 1.0e-24)));\n"
		"%s%s"
		/* the ambient light, the first distant light, which also lights the
		back by the translucency, and the second */
		"\tfloat facing = dot(n, -model_lights[7].xyz);\n"
		"\tvec3 light = model_lights[11].xyz + max(max(facing, -facing * model_lights[0].z), 0.0) * model_lights[8].xyz%s +\n"
		"\t\tmax(dot(n, -model_lights[9].xyz), 0.0) * model_lights[10].xyz%s;\n",
		XGPU_MODEL_LIGHT_COUNT, (point_lights || modern_shadow) ? "in vec3 xWorldPosition;\n" : "",
		early_coverage ? "\tif (!model_covered) n = vec3(0.0);\n" : "",
		modern_shadow ? "\tvec4 sunlight = sun_light(xWorldPosition,n,false,0.);\n"
			"\tvec2 distant = vec2(1.);\n"
			"\tint count = (modern_environment_mask & 2) != 0 ? 2 : 1;\n"
			"\tfor (int i=0; i<count; i++) distant[i] = modern_environment_visibility(i,xWorldPosition);\n" : "",
		modern_shadow ? " * distant.x * (1.-sunlight.a)" : "",
		modern_shadow ? " * distant.y * (1.-sunlight.a)" : "");
	if (modern_shadow == 5) xgpu_text_append(text,"\tlight *= fixture_visibility(xWorldPosition,n,false);\n");
	if (modern_shadow) xgpu_text_append(text,"\tlight += sunlight.rgb;\n");
	/* A shadow map can cover more of the model than the light reaches.
	   Use the same falloff and cone for the visibility test and the sum. */
	if (point_lights && modern_shadow)
		xgpu_text_append(text, "\tvec2 strength, cone;\n");
	if (point_lights && modern_shadow == 5)
		xgpu_text_append(text, "\tfloat beam = (spot_flash_slots & 3)!=0 ? beam_visibility(xWorldPosition) : 1.0;\n");
	/* each point light: its position and 1 / radius squared, its cone's axis
	and falloff scale, its color and falloff offset */
	for (light = 0; point_lights && light < 2; light++)
	{
		int first = 1 + light * 3;

		xgpu_text_append(text,
			"\t{\n"
			"\t\tvec3 to_light = model_lights[%d].xyz - xWorldPosition;\n"
			"\t\tfloat distance_squared = dot(to_light, to_light);\n"
			"\t\tvec3 l = to_light * inversesqrt(max(distance_squared, 1.0e-12));\n", first);
		if (modern_shadow)
			xgpu_text_append(text, "\t\tstrength[%d] = ", light);
		else
			xgpu_text_append(text, "\t\tlight += ");
#ifndef HALO_ANDROID
		if (plasma_model)
			xgpu_text_append(text,
				"plasma_model_falloff(max(1.0 - distance_squared * model_lights[%d].w, 0.0), plasma_model_slots[%d],%d,xWorldPosition)",
				first, light, light);
		else
#endif
			xgpu_text_append(text, "max(1.0 - distance_squared * model_lights[%d].w, 0.0)", first);
		xgpu_text_append(text, " * clamp(dot(l, n), 0.0, 1.0)");
		if (modern_shadow == 5) xgpu_text_append(text," *\n\t\t\t((spot_flash_slots & %d)!=0 ? beam : 1.0)",1<<light);
		if (modern_shadow)
			xgpu_text_append(text, ";\n\t\tcone[%d] = ", light);
		else
			xgpu_text_append(text, " *\n\t\t\t");
		xgpu_text_append(text,
			"clamp(dot(l, -model_lights[%d].xyz) * model_lights[%d].w + model_lights[%d].w, 0.0, 1.0)",
			first + 1, first + 1, first + 2);
		if (!modern_shadow) xgpu_text_append(text, " *\n\t\t\tmodel_lights[%d].xyz", first + 2);
		xgpu_text_append(text, ";\n\t}\n");
	}
	if (point_lights && modern_shadow)
		xgpu_text_append(text,
			"\tvec2 visibility = modern_model(xWorldPosition,strength,cone);\n"
			"\tlight += strength[0] * visibility[0] * cone[0] * model_lights[3].xyz;\n"
			"\tlight += strength[1] * visibility[1] * cone[1] * model_lights[6].xyz;\n");
	xgpu_text_append(text, "\treturn clamp(light, 0.0, 1.0);\n}\n");
}

#ifndef HALO_GLES
static BOOL inputs_read_r0_alpha(DWORD inputs)
{
	int input;
	for (input = 0; input < 4; input++, inputs >>= 8)
		if ((inputs & 0x1f) == (_register_r0 | 0x10)) return TRUE;
	return FALSE;
}

/* Model draws can inherit an unused alpha combiner from preceding materials.
 * Its source still costs a new driver link. Remove only alpha portions whose
 * destinations are discard or r0.a, with no later read of r0.a. RGB writes,
 * all other destinations, mux selectors and the implicit final r0 are retained.
 * This is deliberately conservative; no general liveness analysis is needed. */
static void discard_dead_r0_alpha(DWORD *state)
{
	unsigned count = state[D3DRS_PSCOMBINERCOUNT] & 0xff;
	unsigned stage, later, destination;
	DWORD final_abcd = state[D3DRS_PSFINALCOMBINERINPUTSABCD];
	DWORD final_efg = state[D3DRS_PSFINALCOMBINERINPUTSEFG];
	if (count > 8) count = 8;
	for (stage = 0; stage < count; stage++)
	{
		DWORD outputs = state[D3DRS_PSALPHAOUTPUTS0 + stage];
		BOOL writes_r0 = FALSE, live = FALSE;
		for (destination = 0; destination < 3; destination++)
		{
			unsigned reg = (outputs >> (destination * 4)) & 0xf;
			if (reg == _register_r0) writes_r0 = TRUE;
			else if (reg) live = TRUE;
		}
		if (writes_r0)
		{
			if ((!final_abcd && !final_efg) || inputs_read_r0_alpha(final_abcd) ||
				inputs_read_r0_alpha(final_efg & 0xffffff00UL)) live = TRUE;
			for (later = stage + 1; later < count && !live; later++)
				if (inputs_read_r0_alpha(state[D3DRS_PSRGBINPUTS0 + later]) ||
					inputs_read_r0_alpha(state[D3DRS_PSALPHAINPUTS0 + later]) ||
					((state[D3DRS_PSRGBOUTPUTS0 + later] | state[D3DRS_PSALPHAOUTPUTS0 + later]) & 0x4000)) live = TRUE;
		}
		if (!live)
		{
			state[D3DRS_PSALPHAINPUTS0 + stage] = 0;
			state[D3DRS_PSALPHAOUTPUTS0 + stage] = 0;
		}
	}
}

/* A combiner can name t1 in a product it throws away. Only a product
   written out or used in the sum or mux consumes the attenuation. */
static BOOL combiner_uses_t1(DWORD inputs, DWORD outputs)
{
	int i;
	for (i = 0; i < 3; i++)
		if (((outputs >> (4 * i)) & 15) == _register_t1) return TRUE;
	for (i = 0; i < 4; i++, inputs >>= 8)
		if ((inputs & 15) == _register_t1 && (outputs & (i < 2 ? 0xf0f : 0xff0))) return TRUE;
	return FALSE;
}

/* The world diffuse pass forms r0.rgb from t1 * t2. Its next two
   stages multiply by the normal term and then by max(r0.a, 0).
   Stage 0 builds that alpha from the signed blue channel of t3,
   so t3.b <= 0.5 leaves no diffuse light for t2 to attenuate.
   Check the whole chain, including that no later output reads t2. */
static BOOL can_skip_unlit_diffuse_shadow(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *state = key->combiner_state;
	return key->modern_shadow == 2 && (state[D3DRS_PSCOMBINERCOUNT] & 0xff) == 4 &&
		state[D3DRS_PSRGBINPUTS0] == 0x090a484b && state[D3DRS_PSRGBOUTPUTS0] == 0x10cd &&
		state[D3DRS_PSALPHAINPUTS0] == 0x4b204b20 && state[D3DRS_PSALPHAOUTPUTS0] == 0x20c00 &&
		state[D3DRS_PSRGBINPUTS0 + 1] == 0x0c0d0000 && state[D3DRS_PSRGBOUTPUTS0 + 1] == 0xc0 &&
		state[D3DRS_PSRGBINPUTS0 + 2] == 0x0c1c0000 && state[D3DRS_PSRGBOUTPUTS0 + 2] == 0xc0 &&
		state[D3DRS_PSRGBINPUTS0 + 3] == 0x0c010c01 && state[D3DRS_PSRGBOUTPUTS0 + 3] == 0x10cd &&
		!state[D3DRS_PSALPHAOUTPUTS0 + 1] && !state[D3DRS_PSALPHAOUTPUTS0 + 2] &&
		!state[D3DRS_PSALPHAOUTPUTS0 + 3] &&
		state[D3DRS_PSFINALCOMBINERINPUTSABCD] == 0x0c010000 && state[D3DRS_PSFINALCOMBINERINPUTSEFG] == 0x0d00;
}

/* The world specular pass computes the highlight before it needs t1.
   Stage 4 squares r1.a and writes the scaled dot of r0.a and t1 to
   r1.rgb. Stage 5 dots that clamped colour with the squared highlight.
   The alpha test uses the blue channel of this dot, even when further
   stages raise the highlight to a higher power for the output colour. */
static BOOL can_defer_specular_shadow(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *state = key->combiner_state;
	unsigned count = state[D3DRS_PSCOMBINERCOUNT] & 0xff;
	unsigned i;
	if (key->modern_shadow != 1 || key->alpha_test_function != D3DCMP_GREATER ||
		key->alpha_test_samples || key->coverage_alpha || key->mcc_bump_attenuation ||
		count < 6 || count > 8 || (state[D3DRS_PSFINALCOMBINERINPUTSEFG] & 0xff00) != 0x0d00)
		return FALSE;
	if ((state[D3DRS_PSALPHAINPUTS0 + 4] >> 16) != 0x1d1d || state[D3DRS_PSALPHAOUTPUTS0 + 4] != 0xd5 ||
		(state[D3DRS_PSRGBINPUTS0 + 4] & 0xffff) != 0x1c09 ||
		(state[D3DRS_PSRGBOUTPUTS0 + 4] != 0x110cd && state[D3DRS_PSRGBOUTPUTS0 + 4] != 0x210cd) ||
		(state[D3DRS_PSRGBINPUTS0 + 5] & 0xffff) != 0x0d1d || state[D3DRS_PSRGBOUTPUTS0 + 5] != 0x10cd)
		return FALSE;
	for (i = 0; i < 4; i++)
		if (combiner_uses_t1(state[D3DRS_PSRGBINPUTS0 + i], state[D3DRS_PSRGBOUTPUTS0 + i]) ||
			combiner_uses_t1(state[D3DRS_PSALPHAINPUTS0 + i], state[D3DRS_PSALPHAOUTPUTS0 + i])) return FALSE;
	for (i = 6; i < count; i++)
		if (state[D3DRS_PSRGBOUTPUTS0 + i]) return FALSE;
	return TRUE;
}

/* set_environment_shader_pixel_shader varies the mask at stage 3 and
   applies detail either before or after diffuse lighting at stages 6–7.
   Share the expensive shadow code only for these exact RGB operations. */
static BOOL model_detail_supported(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *state = key->combiner_state;
	const DWORD *rgb = state + D3DRS_PSRGBINPUTS0;
	const DWORD *outputs = state + D3DRS_PSRGBOUTPUTS0;
	const DWORD *alpha = state + D3DRS_PSALPHAOUTPUTS0;
	DWORD mask = rgb[3] >> 24, neutral = (rgb[3] >> 16) & 255;

	if ((key->modern_shadow != 3 && key->modern_shadow != 5) || !key->per_pixel_lighting ||
		(state[D3DRS_PSCOMBINERCOUNT] & 255) != 8 || alpha[3] || alpha[6] || alpha[7] ||
		outputs[3] != (_register_t1 << 8) || outputs[7] != (_register_r0 << 8))
		return FALSE;
	if ((rgb[3] & 0xffff) != (((mask ^ 0x20) << 8) | _register_t1) ||
		(neutral != 0xa0 && neutral != 0x20))
		return FALSE;
	switch (mask & ~0x20UL)
	{
	case _register_zero:
	case _register_r1:
	case _register_r0 | 0x10:
	case _register_t1 | 0x10:
	case _register_t2 | 0x10:
		break;
	default:
		return FALSE;
	}
	/* t0 * v0 + t3 * r1.a is the diffuse stage. The other stage
	   multiplies by t1 once or sums two copies of that product. */
	if (outputs[6] == (_register_t0 << 8) && rgb[7] == 0x08040b1d)
		return rgb[6] == 0x08090000 || rgb[6] == 0x08090809;
	if (outputs[6] == (_register_r0 << 8) && rgb[6] == 0x08040b1d)
		return rgb[7] == 0x0c090000 || rgb[7] == 0x0c090c09;
	return FALSE;
}

/* Only programs accepted above have this uniform. Its low byte selects
   the mask, including the unsigned invert bit. All inputs are RGB. */
int nv2a_model_detail_blend(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *rgb = key->combiner_state + D3DRS_PSRGBINPUTS0;
	BOOL after = key->combiner_state[D3DRS_PSRGBOUTPUTS0 + 6] == (_register_r0 << 8);
	DWORD product = rgb[after ? 7 : 6];
	return (int)(rgb[3] >> 24) | ((rgb[3] & 0x800000) ? 0x100 : 0) |
		(after ? 0x200 : 0) | ((product & 0xffff) ? 0x400 : 0);
}

static void model_detail_mask(struct xgpu_text *text)
{
	static const int masks[] = {
		_register_zero, _register_r1, _register_r0 | 0x10, _register_t1 | 0x10, _register_t2 | 0x10
	};
	unsigned i;
	int flags;

	/* Keep each combiner input in its original product. Selecting the
	   mask beforehand changes rounding on texture alpha inputs. */
	xgpu_text_append(text, "\tswitch (model_detail_blend & 0x1ff) {\n");
	for (i = 0; i < sizeof(masks) / sizeof(masks[0]); i++)
	for (flags = 0; flags < 4; flags++)
	{
		int mask = masks[i] | ((flags & 1) ? 0x20 : 0);
		int half_base = (flags & 2) != 0;
		xgpu_text_append(text, "\tcase %d: t1.rgb = clamp(", mask | (half_base ? 0x100 : 0));
		combiner_input(text, mask, FALSE, 3, FALSE, FALSE);
		xgpu_text_append(text, " * %s + ", half_base ? "0.5" : "1.0");
		combiner_input(text, mask ^ 0x20, FALSE, 3, FALSE, FALSE);
		xgpu_text_append(text, " * max(t1.rgb, 0.0), -1.0, 1.0); break;\n");
	}
	xgpu_text_append(text, "\t}\n");
}

static void model_detail_product(struct xgpu_text *text)
{
	/* (the stage boundary clamps before the next unsigned read) */
	xgpu_text_append(text,
		"\tbool after_diffuse = (model_detail_blend & 0x200) != 0;\n"
		"\tbool doubled = (model_detail_blend & 0x400) != 0;\n"
		"\tvec3 product;\n"
		"\tif (!after_diffuse) {\n"
		"\t\tproduct = max(t0.rgb, 0.0) * max(t1.rgb, 0.0);\n"
		"\t\tt0.rgb = clamp(product + (doubled ? product : vec3(0.0)), -1.0, 1.0);\n"
		"\t}\n"
		"\tr0.rgb = clamp(max(t0.rgb, 0.0) * max(v0.rgb, 0.0) +\n"
		"\t\tmax(t3.rgb, 0.0) * max(r1.a, 0.0), -1.0, 1.0);\n"
		"\tif (after_diffuse) {\n"
		"\t\tproduct = max(r0.rgb, 0.0) * max(t1.rgb, 0.0);\n"
		"\t\tr0.rgb = clamp(product + (doubled ? product : vec3(0.0)), -1.0, 1.0);\n"
		"\t}\n");
}

/* Only PCSS saves enough filtering to justify a separate shader. Test a
   direct read of the first texture's alpha before lighting unless a
   combiner replaces it with an alpha or a blue output. */
static BOOL model_texture_coverage(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *state = key->combiner_state;
	unsigned count = state[D3DRS_PSCOMBINERCOUNT] & 0xff;
	unsigned i;

	if (!key->per_pixel_lighting || (key->modern_shadow != 3 && key->modern_shadow != 5) ||
		key->shadow_filter != 2 || key->alpha_test_function != D3DCMP_GREATER || key->alpha_test_samples != 2 ||
		key->coverage_alpha || count > 8 || ((state[D3DRS_PSFINALCOMBINERINPUTSEFG] >> 8) & 0xff) != (0x10 | _register_t0))
		return FALSE;
	for (i = 0; i < 4; i++)
		if (key->alpha_kill[i] || stage_mode(key, i) != (i == 3 ? _mode_cubemap : _mode_project2d))
			return FALSE;
	for (i = 0; i < count; i++)
	{
		DWORD alpha = state[D3DRS_PSALPHAOUTPUTS0 + i];
		DWORD rgb = state[D3DRS_PSRGBOUTPUTS0 + i];
		DWORD flags = rgb >> 12;
		if ((alpha & 15) == _register_t0 || ((alpha >> 4) & 15) == _register_t0 || ((alpha >> 8) & 15) == _register_t0 ||
			((flags & 0x80) && ((rgb >> 4) & 15) == _register_t0) || ((flags & 0x40) && (rgb & 15) == _register_t0))
			return FALSE;
	}
	return TRUE;
}

#endif

/* Keep alpha itself for destination alpha. The reference crossing
   over the pixel determines how many multisamples to write. */
static void alpha_coverage(struct xgpu_text *text, const char *alpha, const char *comparison, int samples)
{
	xgpu_text_append(text,
		"\tfloat test_alpha = clamp(%s, 0.0, 1.0) * 255.0;\n"
		"\tfloat test_coverage = clamp(%s(test_alpha - alpha_reference) / max(fwidth(test_alpha), 1.0) + 0.5, 0.0, 1.0);\n"
		"\tint test_samples = int(test_coverage * %d.0 + 0.5);\n",
		alpha, comparison[0] == '<' ? "-" : "", samples);
}

char *nv2a_pixel_shader_to_glsl(const struct nv2a_pixel_shader_key *key)
{
#ifndef HALO_GLES
	struct nv2a_pixel_shader_key normalized;
	BOOL defer_specular_shadow = FALSE;
	BOOL share_detail = FALSE;
	int probe_filter;
#endif
	const DWORD *state = key->combiner_state;
	struct xgpu_text text = { 0 };
	BOOL early_coverage = FALSE;
	unsigned long combiner_count = state[D3DRS_PSCOMBINERCOUNT] & 0xff;
	DWORD final_abcd = state[D3DRS_PSFINALCOMBINERINPUTSABCD];
	DWORD final_efg = state[D3DRS_PSFINALCOMBINERINPUTSEFG];
	int stage;

#ifndef HALO_GLES
	if (key->count_samples)
	{
		/* Two triangles per rectangle. Sample-frequency shading keeps an
		   MSAA pixel with only some samples passing from being counted whole. */
		xgpu_text_append(&text,
			SHADER_VERSION
			"layout(early_fragment_tests) in;\n"
			"layout(std430, binding=0) buffer FlareVisibility { uint counts[]; };\n"
			"void main() {\n");
		if (key->count_samples == 2)
			xgpu_text_append(&text, "  if ((gl_SampleMaskIn[0] & (1 << gl_SampleID)) != 0)\n");
		xgpu_text_append(&text, "    atomicAdd(counts[gl_PrimitiveID / 2], 1u);\n}\n");
		return text.buffer;
	}
	normalized = *key;
	/* A diagnostic expression may explicitly inspect an otherwise dead register. */
	if (!*config_string("debug.gpu_debug_expression"))
	{
		discard_dead_r0_alpha(normalized.combiner_state);
		/* Ignore inherited dead alpha writes just as map preparation does. */
		share_detail = model_detail_supported(&normalized);
		defer_specular_shadow = can_defer_specular_shadow(&normalized);
		early_coverage = model_texture_coverage(&normalized);
	}
	key = &normalized;
	state = key->combiner_state;
#endif

	if (combiner_count > 8)
		combiner_count = 8;

#ifdef HALO_GLES
	xgpu_text_append(&text, "#version %s\n", xgpu_capabilities.shading_language);
	if (key->count_samples)
	{
		/* samples that pass the depth and stencil tests, as the NV2A's
		occlusion counter */
		xgpu_text_append(&text,
			"layout(early_fragment_tests) in;\n"
			"layout(binding = 0, offset = 0) uniform atomic_uint visible_samples;\n");
	}
#endif
	xgpu_text_append(&text,
		SHADER_VERSION
		"in vec4 xD0;\n"
		"in vec4 xD1;\n"
		"in vec4 xB0;\n"
		"in vec4 xB1;\n"
		"in vec4 xT0;\n"
		"in vec4 xT1;\n"
		"in vec4 xT2;\n"
		"in vec4 xT3;\n"
		"in float xFog;\n"
		"layout(location = 0) out vec4 fragment_color;\n"
		XGPU_PIXEL_UNIFORMS);
	if (key->surface_bloom)
		xgpu_text_append(&text, "layout(location = 1) out float surface_light;\n");
	for (stage = 0; stage < 4; stage++)
		xgpu_text_append(&text, "uniform %s tex%d;\n", sampler_declaration(key->sampler_type[stage]), stage);
	if (key->source_blend)
		xgpu_text_append(&text, "uniform vec4 blend_constant;\n");
#ifndef HALO_GLES
	if (key->modern_shadow == 1 || key->modern_shadow == 2)
		xgpu_text_append(&text, "#define WORLD_SHADOW_FILTER %d\n", key->shadow_filter);
	else if (key->modern_shadow == 3 || key->modern_shadow == 5)
	{
		xgpu_text_append(&text, "#define SUN_FILTER %d\n", key->shadow_filter);
		if (!key->shadow_filter) xgpu_text_append(&text, "#define HARD_MODEL_SHADOWS\n");
	}
	/* The program cache keys on the entire source, even unused GLSL
	   directives. Keep the other receivers' sources unchanged. */
	if (early_coverage) xgpu_text_append(&text, "bool model_covered;\n");
	if (share_detail) xgpu_text_append(&text, "uniform int model_detail_blend;\n");
	/* Keep the clamped sun search on cutout models. */
	probe_filter = key->shadow_filter;
	if ((key->modern_shadow == 3 || key->modern_shadow == 5) && key->alpha_test_function != D3DCMP_GREATER)
		probe_filter = 0;
	if (key->modern_shadow) modern_shadow_emit(&text, key->modern_shadow, probe_filter, early_coverage);
	if (key->modern_shadow == 4 || key->modern_shadow == 5) modern_spot_emit(&text, early_coverage);
	if (key->modern_shadow == 4) xgpu_text_append(&text,"in vec3 beamWorldPosition;\n");
#endif
	if (key->hdr_alpha_clamp)
		xgpu_text_append(&text, "uniform bool alpha_clamp_pass;\n");
	if (key->per_pixel_lighting)
		model_lighting(&text, key->per_pixel_lighting == 2, key->plasma_model,
			(key->modern_shadow == 3 || key->modern_shadow == 5) ? key->modern_shadow : 0, early_coverage);
	xgpu_text_append(&text,
		"float signed_byte(float x)\n"
		"{\n"
		"	float b = floor(x * 255.0 + 0.5);\n"
		"	return (b >= 128.0 ? b - 256.0 : b) / 127.0;\n"
		"}\n"
		"vec3 signed_bytes(vec3 x)\n"
		"{\n"
		"	return vec3(signed_byte(x.r), signed_byte(x.g), signed_byte(x.b));\n"
		"}\n"
		"void main()\n"
		"{\n"
		"\tvec4 v0 = xD0;\n"
		"\tvec4 v1 = xD1;\n"
		"\tvec4 t0 = vec4(0.0), t1 = vec4(0.0), t2 = vec4(0.0), t3 = vec4(0.0);\n"
		"\tfloat dot0 = 0.0, dot1 = 0.0, dot2 = 0.0, dot3 = 0.0;\n");
	/* Keep the discard after all texture derivatives. For an uncovered
	   pixel the zero normal bypasses the sun and point shadow filters. */
	if (early_coverage)
	{
		texture_stage(&text, key, 0);
		alpha_coverage(&text, "t0.a", ">", key->alpha_test_samples);
		xgpu_text_append(&text, "\tmodel_covered = test_samples != 0;\n");
	}
	if (key->per_pixel_lighting)
		xgpu_text_append(&text, "\tv0.rgb = model_lighting();\n");
	if (replaces_depth(key))
		xgpu_text_append(&text, "\tfloat replaced_depth = 1.0;\n");

	for (stage = early_coverage ? 1 : 0; stage < 4; stage++)
		texture_stage(&text, key, stage);
	/* Only this light's attenuation is shadowed, preserving baked light. */
#ifndef HALO_GLES
	if (can_skip_unlit_diffuse_shadow(key))
		xgpu_text_append(&text,
			"\tbool diffuse_lit = t3.b > 0.5 && any(greaterThan(t1.rgb, vec3(0.0)));\n"
			"\tt2 *= modern_world((xT2.xyz-vec3(0.5))*modern_extent,diffuse_lit ? t2 : vec4(0.0));\n");
	else if (!defer_specular_shadow && (key->modern_shadow == 1 || key->modern_shadow == 2))
		xgpu_text_append(&text, "\tt%d *= modern_world((xT%d.xyz-vec3(0.5))*modern_extent,t%d);\n",
			key->modern_shadow, key->modern_shadow, key->modern_shadow);
#endif

	/* the fog register: rgb is the fog color, alpha the fog factor */
	if (key->fog_enable)
	{
		switch (key->fog_table_mode)
		{
		case D3DFOG_EXP:
			xgpu_text_append(&text, "\tfloat fog_factor = exp(-fog_parameters.z * xFog);\n");
			break;
		case D3DFOG_EXP2:
			xgpu_text_append(&text, "\tfloat fog_factor = exp(-(fog_parameters.z * xFog) * (fog_parameters.z * xFog));\n");
			break;
		case D3DFOG_LINEAR:
			xgpu_text_append(&text, "\tfloat fog_factor = (fog_parameters.y - xFog) / max(fog_parameters.y - fog_parameters.x, 1.0e-6);\n");
			break;
		default:
			xgpu_text_append(&text, "\tfloat fog_factor = xFog;\n");
			break;
		}
	}
	else
	{
		xgpu_text_append(&text, "\tfloat fog_factor = 1.0;\n");
	}
	xgpu_text_append(&text,
		"\tvec4 fog = vec4(fog_color.rgb, clamp(fog_factor, 0.0, 1.0));\n"
		"\tvec4 r0 = vec4(0.0, 0.0, 0.0, t0.a);\n"
		"\tvec4 r1 = vec4(0.0);\n");

	for (stage = 0; stage < (int)combiner_count; stage++)
	{
#ifndef HALO_GLES
		if (share_detail && stage == 3)
		{
			model_detail_mask(&text);
			continue;
		}
		if (share_detail && stage == 6)
		{
			model_detail_product(&text);
			break;
		}
		if (defer_specular_shadow && stage == 4)
		{
			/* (stage 5 sums three copies of the product. Allow for rounding
			   in the unshadowed bound and keep the final alpha test. The
			   shadow lookup needs both derivatives before any discard.) */
			xgpu_text_append(&text,
				"\tfloat highlight = max(r1.a, 0.0);\n"
				"\tfloat unshadowed = min(1.0, dot(vec3(max(r0.a, 0.0)), max(t1.rgb, vec3(0.0))) * %d.0);\n"
				"\tbool skip_shadow = 3.001 * unshadowed * highlight * highlight * 255.0 < alpha_reference + 0.5;\n"
				"\tt1 *= modern_visibility_map(modern_depth[0],modern_light,(xT1.xyz-vec3(0.5))*modern_extent,!skip_shadow);\n"
				"\tif (skip_shadow) discard;\n",
				state[D3DRS_PSRGBOUTPUTS0 + 4] == 0x210cd ? 4 : 2);
		}
#endif
		combiner_stage(&text, state, stage, key->mcc_bump_attenuation);
	}

	if (final_abcd == 0 && final_efg == 0)
	{
		xgpu_text_append(&text, "\tvec4 result = r0;\n");
	}
	else
	{
		unsigned long settings = final_efg & 0xff;

		xgpu_text_append(&text, "\tvec4 ef_product = vec4(");
		final_input(&text, (final_efg >> 24) & 0xff, FALSE);
		xgpu_text_append(&text, " * ");
		final_input(&text, (final_efg >> 16) & 0xff, FALSE);
		xgpu_text_append(&text, ", 0.0);\n");
		xgpu_text_append(&text, "\tvec4 v1r0_sum = vec4(%s + %s, 0.0);\n",
			(settings & 0x40) ? "(1.0 - clamp(v1.rgb, 0.0, 1.0))" : "clamp(v1.rgb, 0.0, 1.0)",
			(settings & 0x20) ? "(1.0 - clamp(r0.rgb, 0.0, 1.0))" : "clamp(r0.rgb, 0.0, 1.0)");
		if (settings & 0x80)
			xgpu_text_append(&text, "\tv1r0_sum = clamp(v1r0_sum, 0.0, 1.0);\n");
		xgpu_text_append(&text, "\tvec3 fA = ");
		final_input(&text, (final_abcd >> 24) & 0xff, FALSE);
		xgpu_text_append(&text, ";\n\tvec3 fB = ");
		final_input(&text, (final_abcd >> 16) & 0xff, FALSE);
		xgpu_text_append(&text, ";\n\tvec3 fC = ");
		final_input(&text, (final_abcd >> 8) & 0xff, FALSE);
		xgpu_text_append(&text, ";\n\tvec3 fD = ");
		final_input(&text, final_abcd & 0xff, FALSE);
		xgpu_text_append(&text, ";\n\tfloat fG = ");
		final_input(&text, (final_efg >> 8) & 0xff, TRUE);
		xgpu_text_append(&text, ";\n\tvec4 result = vec4(fA * fB + (1.0 - fA) * fC + fD, fG);\n");
	}

	if (key->modern_shadow == 4) xgpu_text_append(&text,"\tresult.rgb *= beam_visibility(beamWorldPosition);\n");
	if (key->coverage_alpha)
		xgpu_text_append(&text, "\tresult.a = mix(1.0, result.a, t0.g);\n");
	if (key->alpha_test_function)
	{
		const char *comparison = comparison_operator(key->alpha_test_function);

		if (!comparison)
		{
			xgpu_text_append(&text, "\tdiscard;\n");
		}
		else if (*comparison && key->alpha_test_samples && comparison[0] != '=' && comparison[0] != '!')
		{
			if (!early_coverage)
				alpha_coverage(&text, "result.a", comparison, key->alpha_test_samples);
			xgpu_text_append(&text,
				"\tif (test_samples == 0) discard;\n"
				"\tgl_SampleMask[0] = (1 << test_samples) - 1;\n");
		}
		else if (*comparison)
		{
			xgpu_text_append(&text, "\tif (!(floor(clamp(result.a, 0.0, 1.0) * 255.0 + 0.5) %s alpha_reference)) discard;\n", comparison);
		}
	}
	if (*config_string("debug.gpu_debug_expression"))
		xgpu_text_append(&text, "\tresult = vec4(vec3(%s), 1.0);\n", config_string("debug.gpu_debug_expression"));
	if (config_boolean("debug.gpu_debug_texture0"))
		xgpu_text_append(&text, "\tresult = vec4(t0.rgb, 1.0);\n");
	if (config_boolean("debug.gpu_debug_flat"))
		xgpu_text_append(&text, "\tresult = xD0.a > 0.0 ? vec4(xD0.rgb, 1.0) : vec4(1.0, 0.0, 1.0, 1.0);\n");
#ifdef HALO_GLES
	if (key->count_samples)
		xgpu_text_append(&text, "\tatomicCounterIncrement(visible_samples);\n");
#endif
	if (key->surface_bloom)
	{
		/* A nearer surface replaces both the colour and the light behind it. */
		xgpu_text_append(&text, "\tsurface_light = %s;\n", key->surface_bloom == _surface_bloom_sand ?
			"dot(clamp(result.rgb, 0.0, 1.0), vec3(0.2126, 0.7152, 0.0722))" : "0.0");
	}
	/* (display.reversed_depth: turned around, as the device's depth is) */
	if (replaces_depth(key))
		xgpu_text_append(&text, "\tgl_FragDepth = %sreplaced_depth;\n", xgpu_reversed_depth ? "1.0 - " : "");
	if (key->source_blend)
	{
		static const char *const factors[] =
		{
			"blend_constant", "(1.0 - blend_constant)", "vec4(blend_constant.a)", "vec4(1.0 - blend_constant.a)"
		};

		xgpu_text_append(&text, "\tfragment_color = clamp(result, 0.0, 1.0) * %s;\n}\n",
			factors[(key->source_blend - 1) & 3]);
		return text.buffer;
	}
	xgpu_text_append(&text, "\tfragment_color = clamp(result, 0.0, 1.0);\n");
	/* (the pass that stops alpha at one in the half-float back buffer: the
	key's hdr_alpha_clamp) */
	if (key->hdr_alpha_clamp)
		xgpu_text_append(&text, "\tif (alpha_clamp_pass)\n\t\tfragment_color = vec4(1.0);\n");
	xgpu_text_append(&text, "}\n");
	return text.buffer;
}
