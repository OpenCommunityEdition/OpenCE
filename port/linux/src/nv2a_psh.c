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

static BOOL is_zero_register(unsigned long reg, int stage)
{
	return reg == _register_zero || reg == 6 || reg == 7 ||
		(stage >= 0 && (reg == _register_v1r0_sum || reg == _register_ef_product));
}

/* one combiner input byte as a vec3 (rgb) or float (alpha) expression */
static void combiner_input(struct xgpu_text *text, unsigned long input, BOOL alpha_portion, int stage,
	BOOL unique_c0, BOOL unique_c1)
{
	unsigned long reg = input & 0x0f;
	BOOL alpha_channel = (input & 0x10) != 0;
	unsigned long mapping = input & 0xe0;
	const char *source;
	char value[64];

	if (is_zero_register(reg, stage))
	{
		const char *constant;

		switch (mapping)
		{
		case 0x20:
		case 0x60: constant = "1.0"; break;
		case 0x40: constant = "-1.0"; break;
		case 0x80: constant = "-0.5"; break;
		case 0xa0: constant = "0.5"; break;
		default: constant = "0.0"; break;
		}
		if (alpha_portion)
			xgpu_text_append(text, "%s", constant);
		else
			xgpu_text_append(text, "vec3(%s)", constant);
		return;
	}

	source = register_expression(reg, stage, unique_c0, unique_c1);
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
	const char *source;
	char value[64];

	if (is_zero_register(reg, -1))
	{
		const char *constant = (input & 0x20) ? "1.0" : "0.0";

		if (alpha_portion)
			xgpu_text_append(text, "%s", constant);
		else
			xgpu_text_append(text, "vec3(%s)", constant);
		return;
	}

	source = register_expression(reg, -1, FALSE, FALSE);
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

static BOOL portion_has_output(DWORD outputs)
{
	return destination_name((outputs >> 4) & 0x0f) != NULL ||
		destination_name(outputs & 0x0f) != NULL ||
		destination_name((outputs >> 8) & 0x0f) != NULL;
}

static void combiner_stage(struct xgpu_text *text, const DWORD *state, int stage, BOOL mcc_bump)
{
	DWORD combiner_count = state[D3DRS_PSCOMBINERCOUNT];
	BOOL unique_c0 = (combiner_count & 0x1000) != 0;
	BOOL unique_c1 = (combiner_count & 0x10000) != 0;
	BOOL mux_msb = (combiner_count & 0x100) != 0;
	int portion;

	if (!portion_has_output(state[D3DRS_PSRGBOUTPUTS0 + stage]) &&
		!portion_has_output(state[D3DRS_PSALPHAOUTPUTS0 + stage]))
	{
		return;
	}
	xgpu_text_append(text, "\t/* combiner stage %d */\n\t{\n", stage);
	for (portion = 0; portion < 2; portion++)
	{
		BOOL alpha = portion == 1;
		DWORD inputs = alpha ? state[D3DRS_PSALPHAINPUTS0 + stage] : state[D3DRS_PSRGBINPUTS0 + stage];
		DWORD outputs = alpha ? state[D3DRS_PSALPHAOUTPUTS0 + stage] : state[D3DRS_PSRGBOUTPUTS0 + stage];
		const char *ab = destination_name((outputs >> 4) & 0x0f);
		const char *cd = destination_name(outputs & 0x0f);
		const char *sum = destination_name((outputs >> 8) & 0x0f);
		unsigned long flags = outputs >> 12;
		const char *type = alpha ? "float" : "vec3";
		const char *prefix = alpha ? "a" : "c";
		const char *mapping = output_mapping(flags);
		char mapped[64];

		if (!ab && !cd && !sum)
			continue;
		if (ab || sum)
		{
			xgpu_text_append(text, "\t\t%s %sA = ", type, prefix);
			combiner_input(text, (inputs >> 24) & 0xff, alpha, stage, unique_c0, unique_c1);
			xgpu_text_append(text, ";\n\t\t%s %sB = ", type, prefix);
			combiner_input(text, (inputs >> 16) & 0xff, alpha, stage, unique_c0, unique_c1);
			xgpu_text_append(text, ";\n");
			if (mcc_bump && !alpha && inputs == 0x484B0A01 && (flags & 0x02))
				mcc_environment_shader_emit(text);
			else if (!alpha && (flags & 0x02))
				xgpu_text_append(text, "\t\tvec3 cAB = vec3(dot(cA, cB));\n");
			else
				xgpu_text_append(text, "\t\t%s %sAB = %sA * %sB;\n", type, prefix, prefix, prefix);
		}
		if (cd || sum)
		{
			xgpu_text_append(text, "\t\t%s %sC = ", type, prefix);
			combiner_input(text, (inputs >> 8) & 0xff, alpha, stage, unique_c0, unique_c1);
			xgpu_text_append(text, ";\n\t\t%s %sD = ", type, prefix);
			combiner_input(text, inputs & 0xff, alpha, stage, unique_c0, unique_c1);
			xgpu_text_append(text, ";\n");
			if (!alpha && (flags & 0x01))
				xgpu_text_append(text, "\t\tvec3 cCD = vec3(dot(cC, cD));\n");
			else
				xgpu_text_append(text, "\t\t%s %sCD = %sC * %sD;\n", type, prefix, prefix, prefix);
		}
		if (sum)
		{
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
			snprintf(mapped, sizeof(mapped), mapping, "%sSUM");
			xgpu_text_append(text, "\t\t%sSUM = clamp(", prefix);
			xgpu_text_append(text, mapped, prefix);
			xgpu_text_append(text, ", -1.0, 1.0);\n");
		}
		if (ab)
		{
			snprintf(mapped, sizeof(mapped), mapping, "%sAB");
			xgpu_text_append(text, "\t\t%sAB = clamp(", prefix);
			xgpu_text_append(text, mapped, prefix);
			xgpu_text_append(text, ", -1.0, 1.0);\n");
		}
		if (cd)
		{
			snprintf(mapped, sizeof(mapped), mapping, "%sCD");
			xgpu_text_append(text, "\t\t%sCD = clamp(", prefix);
			xgpu_text_append(text, mapped, prefix);
			xgpu_text_append(text, ", -1.0, 1.0);\n");
		}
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

static BOOL samples_texture(unsigned long mode)
{
	return mode != _mode_none && mode != _mode_passthru && mode != _mode_clipplane &&
		mode != _mode_dot_product && mode != _mode_dot_zw &&
		mode != _mode_brdf && mode <= _mode_dot_reflect_specular_constant;
}

static void texture_stage(struct xgpu_text *text, const struct nv2a_pixel_shader_key *key, int stage)
{
	const DWORD *state = key->combiner_state;
	unsigned long mode = stage_mode(key, stage);
	char coordinates[96];

	if (key->sampler_type[stage] == _xgpu_sampler_none && samples_texture(mode))
	{
		mode = _mode_none;
	}
	if (mode == _mode_none)
		return;
	xgpu_text_append(text, "\t/* texture stage %d, mode %lu */\n", stage, mode);
	switch (mode)
	{
	case _mode_project2d:
	case _mode_project3d:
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

/* ---------- the canonical key */

/* A pixel shader's render states hold more than its GLSL depends on: a
combiner write nothing reads afterward (a stage the game's partial updates
leave as an earlier draw set it), the comparisons of a stage that is no clip
plane, the dot mapping of a stage that takes no dot product. Those are
cleared here, so that pixel shaders that compute the same thing have the
same key, and the programs the game can use are as few as the shaders it
writes. */

/* the register halves a live set holds: bit (register * 2) its rgb, bit
(register * 2 + 1) its alpha */
#define LIVE_RGB(r) (1UL << ((r) * 2))
#define LIVE_ALPHA(r) (1UL << ((r) * 2 + 1))

static BOOL tracked_register(unsigned long reg)
{
	return reg == _register_fog || reg == _register_v0 || reg == _register_v1 ||
		(reg >= _register_t0 && reg <= _register_r1);
}

static unsigned long canonical_combiner_input(unsigned long input)
{
	unsigned long reg = input & 0x0f;

	if (is_zero_register(reg, 0))
	{
		unsigned long mapping = input & 0xe0;

		if (mapping == 0xc0 || mapping == 0xe0)
			mapping = 0x00;
		else if (mapping == 0x60)
			mapping = 0x20;
		return mapping;
	}
	return input;
}

static unsigned long canonical_final_input(unsigned long input)
{
	unsigned long reg = input & 0x0f;

	if (is_zero_register(reg, -1))
		return input & 0x20;
	return input & 0x3f;
}

/* what a combiner input byte reads (the alpha portion reads blue as rgb) */
static unsigned long input_reads(unsigned long input)
{
	unsigned long reg = input & 0x0f;

	if (!tracked_register(reg))
		return 0;
	return (input & 0x10) ? LIVE_ALPHA(reg) : LIVE_RGB(reg);
}

/* the same for a final combiner input, whose v1r0_sum and ef_product read
registers of their own */
static unsigned long final_input_reads(unsigned long input, DWORD final_efg)
{
	switch (input & 0x0f)
	{
	case _register_v1r0_sum:
		return LIVE_RGB(_register_v1) | LIVE_RGB(_register_r0);
	case _register_ef_product:
		return input_reads((final_efg >> 24) & 0xff) | input_reads((final_efg >> 16) & 0xff);
	default:
		return input_reads(input);
	}
}

static BOOL takes_dot_product(unsigned long mode)
{
	return mode == _mode_dot_product || mode == _mode_dot_st || mode == _mode_dot_zw ||
		mode == _mode_dot_reflect_diffuse || mode == _mode_dot_reflect_specular ||
		mode == _mode_dot_reflect_specular_constant || mode == _mode_dot_str_3d || mode == _mode_dot_str_cube;
}

void nv2a_pixel_shader_key_canonicalize(struct nv2a_pixel_shader_key *key)
{
	DWORD *state = key->combiner_state;
	DWORD final_abcd = state[D3DRS_PSFINALCOMBINERINPUTSABCD];
	DWORD final_efg = state[D3DRS_PSFINALCOMBINERINPUTSEFG];
	DWORD count_word = state[D3DRS_PSCOMBINERCOUNT];
	unsigned long combiner_count = count_word & 0xff;
	unsigned long live = 0, compare = 0, dot_mapping = 0, input_texture = 0;
	unsigned long modes[4];
	BOOL tex_live[4], dot_live[4] = { FALSE, FALSE, FALSE, FALSE };
	BOOL reads_c0_late = FALSE, reads_c1_late = FALSE, mux = FALSE, uses_mcc = FALSE;
	BOOL debug_expression = *config_string("debug.gpu_debug_expression") != 0;
	int stage;

	/* ---- normalize caller-supplied non-combiner fields */
	key->fog_enable = key->fog_enable != 0;
	key->mcc_bump_attenuation = key->mcc_bump_attenuation != 0;
	key->coverage_alpha = key->coverage_alpha != 0;
	key->point_threshold = key->point_threshold != 0;
	key->ce_meter_channels = key->ce_meter_channels != 0;
#ifdef HALO_GLES
	key->count_samples = key->count_samples != 0;
#else
	key->count_samples = 0;
#endif
	key->pad[0] = 0;
	key->pad[1] = 0;
	for (stage = 0; stage < 4; stage++)
	{
		key->alpha_kill[stage] = key->alpha_kill[stage] != 0;
		key->color_sign[stage] &= 0x0f;
	}

	/* ---- the final combiner: what it reads */
	if (combiner_count > 8)
		combiner_count = 8;
	if (final_abcd == 0 && final_efg == 0)
	{
		live = LIVE_RGB(_register_r0) | LIVE_ALPHA(_register_r0);
	}
	else
	{
		unsigned long used[5];
		BOOL sum_used = FALSE, product_used = FALSE;
		int i;

		final_abcd &= 0x3f3f3f3fUL;
		final_efg &= 0x3f3f3fe0UL;
		used[0] = canonical_final_input((final_abcd >> 24) & 0xff);
		used[1] = canonical_final_input((final_abcd >> 16) & 0xff);
		used[2] = canonical_final_input((final_abcd >> 8) & 0xff);
		used[3] = canonical_final_input(final_abcd & 0xff);
		used[4] = canonical_final_input((final_efg >> 8) & 0xff);
		final_abcd = (used[0] << 24) | (used[1] << 16) | (used[2] << 8) | used[3];
		final_efg = (final_efg & 0xffff00ffUL) | (used[4] << 8);
		for (i = 0; i < 5; i++)
		{
			live |= final_input_reads(used[i], final_efg);
			sum_used = sum_used || (used[i] & 0x0f) == _register_v1r0_sum;
			product_used = product_used || (used[i] & 0x0f) == _register_ef_product;
		}
		if (product_used || debug_expression)
		{
			unsigned long in_e = canonical_final_input((final_efg >> 24) & 0xff);
			unsigned long in_f = canonical_final_input((final_efg >> 16) & 0xff);

			final_efg = (final_efg & 0x0000ffffUL) | (in_e << 24) | (in_f << 16);
		}
		else
		{
			final_efg &= 0x0000ffffUL;
		}
		if (!sum_used && !debug_expression)
			final_efg &= ~0xe0UL;
		/* (never collapse an enabled final combiner to all zeroes, which
		means no final combiner) */
		if (final_abcd == 0 && final_efg == 0)
			final_efg = 1;
		state[D3DRS_PSFINALCOMBINERINPUTSABCD] = final_abcd;
		state[D3DRS_PSFINALCOMBINERINPUTSEFG] = final_efg;
	}
	/* coverage_alpha mixes result.a with t0.g after all general combiners */
	if (key->coverage_alpha || config_boolean("debug.gpu_debug_texture0"))
		live |= LIVE_RGB(_register_t0);
	if (debug_expression)
		live = ~0UL;

	/* ---- the general combiners, last to first */
	for (stage = 7; stage >= (int)combiner_count; stage--)
	{
		state[D3DRS_PSRGBINPUTS0 + stage] = state[D3DRS_PSRGBOUTPUTS0 + stage] = 0;
		state[D3DRS_PSALPHAINPUTS0 + stage] = state[D3DRS_PSALPHAOUTPUTS0 + stage] = 0;
	}
	for (stage = (int)combiner_count - 1; stage >= 0; stage--)
	{
		DWORD *inputs[2], *outputs[2];
		/* the halves a later write of this stage overwrites, those a kept
		write writes, and those the kept writes' inputs read */
		unsigned long written = 0, killed = 0, reads = 0;
		int portion, write;

		inputs[0] = &state[D3DRS_PSRGBINPUTS0 + stage];
		outputs[0] = &state[D3DRS_PSRGBOUTPUTS0 + stage];
		inputs[1] = &state[D3DRS_PSALPHAINPUTS0 + stage];
		outputs[1] = &state[D3DRS_PSALPHAOUTPUTS0 + stage];
		/* the writes in the order combiner_stage makes them, last first:
		alpha sum, cd, ab; then rgb sum, cd (its alpha after it), ab (the
		same). Both portions read their inputs before any is written. */
		for (portion = 1; portion >= 0; portion--)
		{
			DWORD out = *outputs[portion] & 0x000fffffUL;
			unsigned long flags = out >> 12;
			BOOL kept[3] = { FALSE, FALSE, FALSE };
			BOOL keep_alpha[2] = { FALSE, FALSE };
			BOOL mcc = !portion && key->mcc_bump_attenuation && *inputs[0] == 0x484B0A01 && (flags & 0x02);

			if ((flags & 0x38) == 0x28 || (flags & 0x38) == 0x38)
				out &= ~(0x38UL << 12);
			if (portion)
				out &= ~(0x03UL << 12);
			for (write = 2; write >= 0; write--)
			{
				/* 0 ab, 1 cd, 2 sum */
				unsigned long shift = write == 0 ? 4 : write == 1 ? 0 : 8;
				unsigned long reg = (out >> shift) & 0x0f;
				unsigned long components, extra = 0;

				if (!destination_name(reg))
					continue;
				components = portion ? LIVE_ALPHA(reg) : LIVE_RGB(reg);
				if (!portion && write == 0 && (flags & 0x80))
					extra = LIVE_ALPHA(reg);
				if (!portion && write == 1 && (flags & 0x40))
					extra = LIVE_ALPHA(reg);
				if (extra)
				{
					if (extra & live & ~written)
					{
						keep_alpha[write] = TRUE;
						killed |= extra;
					}
					written |= extra;
				}
				if ((components & live & ~written) || (write < 2 && keep_alpha[write]))
				{
					kept[write] = TRUE;
					killed |= components & ~written;
				}
				written |= components;
			}
			if (!kept[0] && !kept[1] && !kept[2])
			{
				*inputs[portion] = 0;
				*outputs[portion] = 0;
				continue;
			}
			if (!kept[0])
				out &= ~0xf0UL;
			if (!kept[1])
				out &= ~0x0fUL;
			if (!kept[2])
				out &= ~(0xf00UL | (0x04UL << 12));
			if (!keep_alpha[0])
				out &= ~(0x80UL << 12);
			if (!keep_alpha[1])
				out &= ~(0x40UL << 12);
			if (!mcc || (!kept[0] && !kept[2]))
			{
				if (!kept[0] && !kept[2])
				{
					*inputs[portion] &= 0x0000ffffUL;
					out &= ~(0x02UL << 12);
				}
				if (!kept[1] && !kept[2])
				{
					*inputs[portion] &= 0xffff0000UL;
					out &= ~(0x01UL << 12);
				}
			}
			else
			{
				uses_mcc = TRUE;
				if (!kept[1] && !kept[2])
					out &= ~(0x01UL << 12);
			}
			*outputs[portion] = out;
			{
				DWORD in = *inputs[portion], clean = 0;
				int byte;

				for (byte = 0; byte < 4; byte++)
				{
					unsigned long input = canonical_combiner_input((in >> (8 * byte)) & 0xff);

					clean |= input << (8 * byte);
					reads |= input_reads(input);
					if (stage > 0)
					{
						reads_c0_late = reads_c0_late || (input & 0x0f) == _register_c0;
						reads_c1_late = reads_c1_late || (input & 0x0f) == _register_c1;
					}
				}
				*inputs[portion] = clean;
			}
			if (kept[2] && ((out >> 12) & 0x04))
			{
				reads |= LIVE_ALPHA(_register_r0);
				mux = TRUE;
			}
		}
		live = debug_expression ? ~0UL : ((live & ~killed) | reads);
	}
	/* trailing stages left empty: fewer stages */
	while (combiner_count > 0 && !state[D3DRS_PSRGBINPUTS0 + combiner_count - 1] &&
		!state[D3DRS_PSRGBOUTPUTS0 + combiner_count - 1] && !state[D3DRS_PSALPHAINPUTS0 + combiner_count - 1] &&
		!state[D3DRS_PSALPHAOUTPUTS0 + combiner_count - 1])
	{
		combiner_count--;
	}
	if (!uses_mcc)
		key->mcc_bump_attenuation = 0;
	count_word = (count_word & 0x00011100UL) | combiner_count;
	if (!reads_c0_late)
		count_word &= ~0x1000UL;
	if (!reads_c1_late)
		count_word &= ~0x10000UL;
	if (!mux)
		count_word &= ~0x100UL;
	state[D3DRS_PSCOMBINERCOUNT] = count_word;

	/* ---- what enters stage 0: r0.a starts from t0.a; strip dead per-pixel
	lighting, fog and texture stages */
	if (live & LIVE_ALPHA(_register_r0))
		live |= LIVE_ALPHA(_register_t0);
	if (!(live & LIVE_RGB(_register_v0)))
		key->per_pixel_lighting = 0;
	if (!(live & LIVE_ALPHA(_register_fog)))
	{
		key->fog_enable = 0;
		key->fog_table_mode = 0;
	}
	else if (!key->fog_enable)
	{
		key->fog_table_mode = 0;
	}
	else if (key->fog_table_mode != D3DFOG_EXP && key->fog_table_mode != D3DFOG_EXP2 &&
		key->fog_table_mode != D3DFOG_LINEAR)
	{
		key->fog_table_mode = 0;
	}

	/* ---- the texture stages, last to first: strip stages nothing reads and
	that have no side effect (clip plane, depth replace, alpha kill) */
	key->texture_modes &= 0xfffffUL;
	for (stage = 0; stage < 4; stage++)
	{
		modes[stage] = stage_mode(key, stage);
		/* (as texture_stage: a stage that would sample nothing is none) */
		if (key->sampler_type[stage] == _xgpu_sampler_none && samples_texture(modes[stage]))
			modes[stage] = _mode_none;
		if ((modes[stage] == _mode_brdf || modes[stage] > _mode_dot_reflect_specular_constant) &&
			!key->alpha_kill[stage])
		{
			modes[stage] = _mode_none;
		}
		tex_live[stage] = (live & (LIVE_RGB(_register_t0 + stage) | LIVE_ALPHA(_register_t0 + stage))) != 0;
	}
	for (stage = 3; stage >= 0; stage--)
	{
		unsigned long mode = modes[stage];
		BOOL side_effect = mode == _mode_clipplane || (mode == _mode_dot_zw && stage >= 1) ||
			(key->alpha_kill[stage] && mode != _mode_none);
		BOOL writes_t = mode != _mode_none && mode != _mode_clipplane &&
			mode != _mode_dot_product && mode != _mode_dot_zw &&
			mode != _mode_brdf && mode <= _mode_dot_reflect_specular_constant;
		BOOL writes_dot = takes_dot_product(mode);
		BOOL needed = side_effect || (writes_t && tex_live[stage]) ||
			(writes_dot && dot_live[stage]) ||
			(mode == _mode_dot_reflect_diffuse && stage < 3 && dot_live[3]);

		if (!needed)
		{
			modes[stage] = _mode_none;
			continue;
		}
		switch (mode)
		{
		case _mode_bumpenvmap:
		case _mode_bumpenvmap_luminance:
			if (stage >= 1)
				tex_live[stage - 1] = TRUE;
			break;
		case _mode_dot_product:
			if (stage >= 1)
			{
				int in = stage_input(state, stage);

				if (in < stage)
					tex_live[in] = TRUE;
			}
			break;
		case _mode_dot_st:
		case _mode_dot_zw:
			if (stage >= 1)
			{
				int in = stage_input(state, stage);

				if (in < stage)
					tex_live[in] = TRUE;
				dot_live[stage - 1] = TRUE;
			}
			break;
		case _mode_dot_reflect_diffuse:
			if (stage >= 1)
			{
				int in = stage_input(state, stage);

				if (in < stage)
					tex_live[in] = TRUE;
			}
			{
				int in3 = stage_input(state, 3);

				if (in3 < stage)
					tex_live[in3] = TRUE;
			}
			if (stage > 1)
				dot_live[1] = TRUE;
			if (stage > 2)
				dot_live[2] = TRUE;
			break;
		case _mode_dot_reflect_specular:
		case _mode_dot_reflect_specular_constant:
		case _mode_dot_str_3d:
		case _mode_dot_str_cube:
			if (stage >= 1)
			{
				int in = stage_input(state, stage);

				if (in < stage)
					tex_live[in] = TRUE;
			}
			if (stage > 1)
				dot_live[1] = TRUE;
			if (stage > 2)
				dot_live[2] = TRUE;
			break;
		case _mode_dependent_ar:
		case _mode_dependent_gb:
			if (stage >= 1)
			{
				int in = stage_input(state, stage);

				if (in < stage)
					tex_live[in] = TRUE;
			}
			break;
		default:
			break;
		}
	}
	for (stage = 0; stage < 4; stage++)
	{
		unsigned long mode = modes[stage];
		/* (dot_reflect_diffuse takes stage 3's dot product too) */
		BOOL dot = takes_dot_product(mode) || (stage == 3 &&
			(modes[0] == _mode_dot_reflect_diffuse ||
			modes[1] == _mode_dot_reflect_diffuse ||
			modes[2] == _mode_dot_reflect_diffuse));
		BOOL writes_t = mode != _mode_none && mode != _mode_clipplane &&
			mode != _mode_dot_product && mode != _mode_dot_zw &&
			mode != _mode_brdf && mode <= _mode_dot_reflect_specular_constant;

		key->texture_modes = (key->texture_modes & ~(0x1fUL << (5 * stage))) | (mode << (5 * stage));
		if (!samples_texture(mode))
			key->sampler_type[stage] = _xgpu_sampler_none;
		if (!writes_t)
			key->color_sign[stage] = 0;
		if (mode == _mode_none)
			key->alpha_kill[stage] = 0;
		if (mode == _mode_clipplane)
			compare |= state[D3DRS_PSCOMPAREMODE] & (0xfUL << (4 * stage));
		if (stage >= 1 && dot)
		{
			unsigned long mapping = (state[D3DRS_PSDOTMAPPING] >> ((stage - 1) * 4)) & 7;

			if (mapping != 0 && mapping != 1 && mapping != 3)
				mapping = 2;
			dot_mapping |= mapping << ((stage - 1) * 4);
		}
		if ((stage == 2 || stage == 3) && (dot || mode == _mode_dependent_ar || mode == _mode_dependent_gb))
			input_texture |= state[D3DRS_PSINPUTTEXTURE] & (stage == 2 ? 0x10000UL : 0x300000UL);
	}
	if (modes[0] != _mode_project2d && modes[0] != _mode_project3d)
	{
		key->ce_meter_channels = 0;
		key->point_threshold = 0;
	}
	else if (key->sampler_type[0] != _xgpu_sampler_2d)
	{
		key->point_threshold = 0;
	}
	if (key->alpha_test_function)
	{
		unsigned long fn = key->alpha_test_function;

		if (fn != D3DCMP_NEVER && fn != D3DCMP_LESS && fn != D3DCMP_EQUAL && fn != D3DCMP_LESSEQUAL &&
			fn != D3DCMP_GREATER && fn != D3DCMP_NOTEQUAL && fn != D3DCMP_GREATEREQUAL)
		{
			key->alpha_test_function = 0;
			key->alpha_test_samples = 0;
		}
		else if (fn == D3DCMP_NEVER || fn == D3DCMP_EQUAL || fn == D3DCMP_NOTEQUAL)
		{
			key->alpha_test_samples = 0;
		}
	}
	else
	{
		key->alpha_test_samples = 0;
	}
	/* (WebGL source_blend 1..4 are evaluated on the CPU into blend_constant) */
	if (key->source_blend)
		key->source_blend = 1;
	state[D3DRS_PSCOMPAREMODE] = compare;
	state[D3DRS_PSDOTMAPPING] = dot_mapping;
	state[D3DRS_PSINPUTTEXTURE] = input_texture;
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

#ifdef HALO_GLES
#define VARYING_IN(loc) "in "
#else
#define VARYING_IN(loc) "layout(location = " #loc ") in "
#endif

static void model_lighting(struct xgpu_text *text, BOOL point_lights)
{
	int light;

	xgpu_text_append(text,
		"uniform vec4 model_lights[%d];\n"
		VARYING_IN(9) "vec4 xWorldNormal;\n"
		"%s"
		"vec3 model_lighting()\n"
		"{\n"
		/* the normal's direction between the vertices, at the length the
		vertices' normals have, as the programs light by it unnormalized
		(shorter than 1 on some models: the first-person weapons) */
		"\tvec3 n = xWorldNormal.xyz * (xWorldNormal.w * inversesqrt(max(dot(xWorldNormal.xyz, xWorldNormal.xyz), 1.0e-24)));\n"
		/* the ambient light, the first distant light, which also lights the
		back by the translucency, and the second */
		"\tfloat facing = dot(n, -model_lights[7].xyz);\n"
		"\tvec3 light = model_lights[11].xyz + max(max(facing, -facing * model_lights[0].z), 0.0) * model_lights[8].xyz +\n"
		"\t\tmax(dot(n, -model_lights[9].xyz), 0.0) * model_lights[10].xyz;\n",
		XGPU_MODEL_LIGHT_COUNT, point_lights ? VARYING_IN(10) "vec3 xWorldPosition;\n" : "");
	/* each point light: its position and 1 / radius squared, its cone's axis
	and falloff scale, its color and falloff offset */
	for (light = 0; point_lights && light < 2; light++)
	{
		int first = 1 + light * 3;

		xgpu_text_append(text,
			"\t{\n"
			"\t\tvec3 to_light = model_lights[%d].xyz - xWorldPosition;\n"
			"\t\tfloat distance_squared = dot(to_light, to_light);\n"
			"\t\tvec3 l = to_light * inversesqrt(max(distance_squared, 1.0e-12));\n"
			"\t\tlight += max(1.0 - distance_squared * model_lights[%d].w, 0.0) * clamp(dot(l, n), 0.0, 1.0) *\n"
			"\t\t\tclamp(dot(l, -model_lights[%d].xyz) * model_lights[%d].w + model_lights[%d].w, 0.0, 1.0) *\n"
			"\t\t\tmodel_lights[%d].xyz;\n"
			"\t}\n",
			first, first, first + 1, first + 1, first + 2, first + 2);
	}
	xgpu_text_append(text, "\treturn clamp(light, 0.0, 1.0);\n}\n");
}

static unsigned long combiner_fog_reads(const DWORD *state, unsigned long combiner_count,
	DWORD final_abcd, DWORD final_efg)
{
	unsigned long reads = 0;
	unsigned long stage;

	for (stage = 0; stage < combiner_count; stage++)
	{
		int portion, byte;

		for (portion = 0; portion < 2; portion++)
		{
			DWORD outputs = portion ? state[D3DRS_PSALPHAOUTPUTS0 + stage] : state[D3DRS_PSRGBOUTPUTS0 + stage];
			DWORD inputs = portion ? state[D3DRS_PSALPHAINPUTS0 + stage] : state[D3DRS_PSRGBINPUTS0 + stage];
			BOOL ab = destination_name((outputs >> 4) & 0x0f) != NULL;
			BOOL cd = destination_name(outputs & 0x0f) != NULL;
			BOOL sum = destination_name((outputs >> 8) & 0x0f) != NULL;

			if (!ab && !cd && !sum)
				continue;
			for (byte = 0; byte < 4; byte++)
			{
				unsigned long input;

				if ((byte >= 2 && !ab && !sum) || (byte < 2 && !cd && !sum))
					continue;
				input = (inputs >> (8 * byte)) & 0xff;
				if ((input & 0x0f) == _register_fog)
					reads |= (input & 0x10) ? LIVE_ALPHA(_register_fog) : LIVE_RGB(_register_fog);
			}
		}
	}
	if (final_abcd != 0 || final_efg != 0)
	{
		unsigned long used[5];
		int i;

		used[0] = (final_abcd >> 24) & 0xff;
		used[1] = (final_abcd >> 16) & 0xff;
		used[2] = (final_abcd >> 8) & 0xff;
		used[3] = final_abcd & 0xff;
		used[4] = (final_efg >> 8) & 0xff;
		for (i = 0; i < 5; i++)
			reads |= final_input_reads(used[i], final_efg) & (LIVE_RGB(_register_fog) | LIVE_ALPHA(_register_fog));
	}
	return reads;
}

char *nv2a_pixel_shader_to_glsl(const struct nv2a_pixel_shader_key *key)
{
	const DWORD *state = key->combiner_state;
	struct xgpu_text text = { 0 };
	unsigned long combiner_count = state[D3DRS_PSCOMBINERCOUNT] & 0xff;
	DWORD final_abcd = state[D3DRS_PSFINALCOMBINERINPUTSABCD];
	DWORD final_efg = state[D3DRS_PSFINALCOMBINERINPUTSEFG];
	BOOL debug_expression = *config_string("debug.gpu_debug_expression") != 0;
	BOOL uses_dots = debug_expression, uses_signed = debug_expression;
	unsigned long fog_reads;
	int stage;

	if (combiner_count > 8)
		combiner_count = 8;
	for (stage = 0; stage < 4; stage++)
	{
		unsigned long mode = stage_mode(key, stage);

		if (key->sampler_type[stage] == _xgpu_sampler_none && samples_texture(mode))
			mode = _mode_none;
		if (takes_dot_product(mode))
		{
			uses_dots = TRUE;
			if (stage >= 1 && (((state[D3DRS_PSDOTMAPPING] >> ((stage - 1) * 4)) & 7) == 3))
				uses_signed = TRUE;
		}
		if (mode == _mode_dot_reflect_diffuse &&
			(((state[D3DRS_PSDOTMAPPING] >> 8) & 7) == 3))
		{
			uses_signed = TRUE;
		}
		if (mode == _mode_bumpenvmap || mode == _mode_bumpenvmap_luminance)
			uses_signed = TRUE;
		if (key->color_sign[stage] && mode != _mode_none)
			uses_signed = TRUE;
	}
	fog_reads = debug_expression ? (LIVE_RGB(_register_fog) | LIVE_ALPHA(_register_fog)) :
		combiner_fog_reads(state, combiner_count, final_abcd, final_efg);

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
		VARYING_IN(0) "vec4 xD0;\n"
		VARYING_IN(1) "vec4 xD1;\n"
		VARYING_IN(2) "vec4 xB0;\n"
		VARYING_IN(3) "vec4 xB1;\n"
		VARYING_IN(4) "vec4 xT0;\n"
		VARYING_IN(5) "vec4 xT1;\n"
		VARYING_IN(6) "vec4 xT2;\n"
		VARYING_IN(7) "vec4 xT3;\n"
		VARYING_IN(8) "float xFog;\n"
		"layout(location = 0) out vec4 fragment_color;\n"
		XGPU_PIXEL_UNIFORMS);
	for (stage = 0; stage < 4; stage++)
	{
		unsigned long mode = stage_mode(key, stage);

		if (key->sampler_type[stage] != _xgpu_sampler_none && samples_texture(mode))
			xgpu_text_append(&text, "uniform %s tex%d;\n", sampler_declaration(key->sampler_type[stage]), stage);
	}
	if (key->source_blend)
		xgpu_text_append(&text, "uniform vec4 blend_constant;\n");
	if (key->per_pixel_lighting)
		model_lighting(&text, key->per_pixel_lighting == 2);
	if (uses_signed)
	{
		xgpu_text_append(&text,
			"float signed_byte(float x)\n"
			"{\n"
			"	float b = floor(x * 255.0 + 0.5);\n"
			"	return (b >= 128.0 ? b - 256.0 : b) / 127.0;\n"
			"}\n"
			"vec3 signed_bytes(vec3 x)\n"
			"{\n"
			"	return vec3(signed_byte(x.r), signed_byte(x.g), signed_byte(x.b));\n"
			"}\n");
	}
	xgpu_text_append(&text,
		"void main()\n"
		"{\n"
		"\tvec4 v0 = xD0;\n"
		"\tvec4 v1 = xD1;\n"
		"\tvec4 t0 = vec4(0.0), t1 = vec4(0.0), t2 = vec4(0.0), t3 = vec4(0.0);\n");
	if (uses_dots)
		xgpu_text_append(&text, "\tfloat dot0 = 0.0, dot1 = 0.0, dot2 = 0.0, dot3 = 0.0;\n");
	if (key->per_pixel_lighting)
		xgpu_text_append(&text, "\tv0.rgb = model_lighting();\n");
	if (replaces_depth(key))
		xgpu_text_append(&text, "\tfloat replaced_depth = 1.0;\n");

	for (stage = 0; stage < 4; stage++)
		texture_stage(&text, key, stage);

	/* the fog register: rgb is the fog color, alpha the fog factor */
	if (fog_reads & LIVE_ALPHA(_register_fog))
	{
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
		xgpu_text_append(&text, "\tvec4 fog = vec4(fog_color.rgb, clamp(fog_factor, 0.0, 1.0));\n");
	}
	else if (fog_reads & LIVE_RGB(_register_fog))
	{
		xgpu_text_append(&text, "\tvec4 fog = vec4(fog_color.rgb, 1.0);\n");
	}
	xgpu_text_append(&text,
		"\tvec4 r0 = vec4(0.0, 0.0, 0.0, t0.a);\n"
		"\tvec4 r1 = vec4(0.0);\n");

	for (stage = 0; stage < (int)combiner_count; stage++)
		combiner_stage(&text, state, stage, key->mcc_bump_attenuation);

	if (final_abcd == 0 && final_efg == 0)
	{
		xgpu_text_append(&text, "\tvec4 result = r0;\n");
	}
	else
	{
		unsigned long settings = final_efg & 0xff;
		unsigned long used[5];
		BOOL need_ef = debug_expression, need_sum = debug_expression;
		int i;

		used[0] = (final_abcd >> 24) & 0xff;
		used[1] = (final_abcd >> 16) & 0xff;
		used[2] = (final_abcd >> 8) & 0xff;
		used[3] = final_abcd & 0xff;
		used[4] = (final_efg >> 8) & 0xff;
		for (i = 0; i < 5; i++)
		{
			if ((used[i] & 0x0f) == _register_ef_product)
				need_ef = TRUE;
			if ((used[i] & 0x0f) == _register_v1r0_sum)
				need_sum = TRUE;
		}
		if (need_ef)
		{
			xgpu_text_append(&text, "\tvec4 ef_product = vec4(");
			final_input(&text, (final_efg >> 24) & 0xff, FALSE);
			xgpu_text_append(&text, " * ");
			final_input(&text, (final_efg >> 16) & 0xff, FALSE);
			xgpu_text_append(&text, ", 0.0);\n");
		}
		if (need_sum)
		{
			xgpu_text_append(&text, "\tvec4 v1r0_sum = vec4(%s + %s, 0.0);\n",
				(settings & 0x40) ? "(1.0 - clamp(v1.rgb, 0.0, 1.0))" : "clamp(v1.rgb, 0.0, 1.0)",
				(settings & 0x20) ? "(1.0 - clamp(r0.rgb, 0.0, 1.0))" : "clamp(r0.rgb, 0.0, 1.0)");
			if (settings & 0x80)
				xgpu_text_append(&text, "\tv1r0_sum = clamp(v1r0_sum, 0.0, 1.0);\n");
		}
		xgpu_text_append(&text, "\tvec3 fA = ");
		final_input(&text, used[0], FALSE);
		xgpu_text_append(&text, ";\n\tvec3 fB = ");
		final_input(&text, used[1], FALSE);
		xgpu_text_append(&text, ";\n\tvec3 fC = ");
		final_input(&text, used[2], FALSE);
		xgpu_text_append(&text, ";\n\tvec3 fD = ");
		final_input(&text, used[3], FALSE);
		xgpu_text_append(&text, ";\n\tfloat fG = ");
		final_input(&text, used[4], TRUE);
		xgpu_text_append(&text, ";\n\tvec4 result = vec4(fA * fB + (1.0 - fA) * fC + fD, fG);\n");
	}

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
			/* multisampled: the samples covered as alpha passes the reference
			over the pixel (its change across the pixel from fwidth), the rest
			left as they are; alpha itself is kept, the game keeping values of
			its own in destination alpha */
			xgpu_text_append(&text,
				"\tfloat test_alpha = clamp(result.a, 0.0, 1.0) * 255.0;\n"
				"\tfloat test_coverage = clamp(%s(test_alpha - alpha_reference) / max(fwidth(test_alpha), 1.0) + 0.5, 0.0, 1.0);\n"
				"\tint test_samples = int(test_coverage * %d.0 + 0.5);\n"
				"\tif (test_samples == 0) discard;\n"
				"\tgl_SampleMask[0] = (1 << test_samples) - 1;\n",
				comparison[0] == '<' ? "-" : "", (int)key->alpha_test_samples);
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
	/* (display.reversed_depth: turned around, as the device's depth is) */
	if (replaces_depth(key))
		xgpu_text_append(&text, "\tgl_FragDepth = %sreplaced_depth;\n", xgpu_reversed_depth ? "1.0 - " : "");
	if (key->source_blend)
	{
		xgpu_text_append(&text, "\tfragment_color = clamp(result, 0.0, 1.0) * blend_constant;\n}\n");
		return text.buffer;
	}
	xgpu_text_append(&text, "\tfragment_color = clamp(result, 0.0, 1.0);\n}\n");
	return text.buffer;
}
