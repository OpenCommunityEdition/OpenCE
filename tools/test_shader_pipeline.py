"""Unit and equivalence tests for the unified shader pipeline:
  - Pillar 1: Desktop GL 4.5 Separate Shader Objects (VS/FS layout(location) and gl_PerVertex parity)
  - Pillar 2: Backward-liveness canonicalization, dead texture/fog/lighting stripping,
              zero-register folding, WebGL source_blend collapse, and live-only GLSL emission
  - Pillar 3: Cross-platform GLSL cleanliness across Desktop 450, OpenGL ES 300/310, and WebGL 2

Compiles the production port/linux/src/nv2a_psh.c and port/linux/src/nv2a_vsh.c
directly with clang in three configurations (desktop, GLES, WebGL) and runs a
C verification suite against all three.
"""

import os
from pathlib import Path
import shutil
import subprocess

import pytest

ROOT = Path(__file__).resolve().parents[1]

HARNESS_C = r'''
#include "xgpu.h"
#include "port_config.h"
#include "mcc_environment_shader.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

BOOL xgpu_reversed_depth = FALSE;
#ifdef HALO_GLES
struct xgpu_capabilities xgpu_capabilities = {
	FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, "300 es"
};
#endif

static int cfg_debug_texture0 = 0;
static const char *cfg_debug_expression = "";

int config_boolean(const char *name)
{
	if (strcmp(name, "debug.gpu_debug_texture0") == 0)
		return cfg_debug_texture0;
	return 0;
}

const char *config_string(const char *name)
{
	if (strcmp(name, "debug.gpu_debug_expression") == 0)
		return cfg_debug_expression;
	return "";
}

void xgpu_text_append(struct xgpu_text *text, const char *format, ...)
{
	va_list args;
	int needed;

	va_start(args, format);
	needed = vsnprintf(NULL, 0, format, args);
	va_end(args);
	if (needed < 0)
		return;
	if (text->length + (unsigned long)needed + 1 > text->capacity)
	{
		unsigned long cap = text->capacity ? text->capacity * 2 : 4096;
		while (cap < text->length + (unsigned long)needed + 1)
			cap *= 2;
		text->buffer = realloc(text->buffer, cap);
		text->capacity = cap;
	}
	va_start(args, format);
	vsnprintf(text->buffer + text->length, text->capacity - text->length, format, args);
	va_end(args);
	text->length += (unsigned long)needed;
}

static int failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); \
		failures++; \
	} \
} while (0)

static unsigned long lcg_state = 0x12345678UL;
static unsigned long next_rand(void)
{
	lcg_state = lcg_state * 1664525UL + 1013904223UL;
	return lcg_state;
}

static void init_empty_key(struct nv2a_pixel_shader_key *k)
{
	memset(k, 0, sizeof(*k));
	k->combiner_state[D3DRS_PSCOMBINERCOUNT] = 1;
	k->fog_enable = 1;
}

static void test_idempotency_randomized(void)
{
	int i, j;

	for (i = 0; i < 400; i++)
	{
		struct nv2a_pixel_shader_key a, b;

		memset(&a, 0, sizeof(a));
		for (j = 0; j < D3DRS_PS_MAX; j++)
			a.combiner_state[j] = next_rand();
		a.combiner_state[D3DRS_PSCOMBINERCOUNT] = (next_rand() % 8) + 1;
		if (next_rand() & 1) a.combiner_state[D3DRS_PSCOMBINERCOUNT] |= 0x00010000UL;
		if (next_rand() & 1) a.combiner_state[D3DRS_PSCOMBINERCOUNT] |= 0x00001000UL;
		if (next_rand() & 1) a.combiner_state[D3DRS_PSCOMBINERCOUNT] |= 0x00000100UL;
		a.texture_modes =
			((next_rand() % 0x13UL)) |
			((next_rand() % 0x13UL) << 5) |
			((next_rand() % 0x13UL) << 10) |
			((next_rand() % 0x13UL) << 15);
		for (j = 0; j < 4; j++)
		{
			a.sampler_type[j] = (unsigned char)(next_rand() % 4);
			a.alpha_kill[j] = (unsigned char)(next_rand() & 1);
			a.color_sign[j] = (unsigned char)(next_rand() & 0xF);
		}
		a.alpha_test_function = (next_rand() & 1) ? 516 : 0;
		a.fog_enable = (unsigned char)(next_rand() & 1);
		a.fog_table_mode = (unsigned char)(next_rand() % 4);
		a.per_pixel_lighting = (unsigned char)(next_rand() % 3);
		a.alpha_test_samples = (unsigned char)((next_rand() & 1) ? 4 : 0);
		a.source_blend = (unsigned char)(next_rand() % 5);
		a.mcc_bump_attenuation = (unsigned char)(next_rand() & 1);

		nv2a_pixel_shader_key_canonicalize(&a);
		b = a;
		nv2a_pixel_shader_key_canonicalize(&b);
		CHECK(memcmp(&a, &b, sizeof(a)) == 0, "canonicalization must be idempotent");
	}
}

static void test_zero_register_folding(void)
{
	struct nv2a_pixel_shader_key k0, k6, k7, k14;
	char *glsl;

	init_empty_key(&k0);
	/* stage 0: r0.rgb = (1 - zero) * v0 -> should fold zero/6/7/14 identically */
	k0.combiner_state[D3DRS_PSRGBINPUTS0] = 0x20040000UL; /* (1-0) * v0 */
	k0.combiner_state[D3DRS_PSRGBOUTPUTS0] = 0x000000C0UL;
	k0.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x0000000CUL;
	k0.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x00001C00UL;

	k6 = k0;
	k6.combiner_state[D3DRS_PSRGBINPUTS0] = 0x26040000UL; /* reg 6 = zero */
	k7 = k0;
	k7.combiner_state[D3DRS_PSRGBINPUTS0] = 0x27040000UL; /* reg 7 = zero */
	k14 = k0;
	k14.combiner_state[D3DRS_PSRGBINPUTS0] = 0x2E040000UL; /* reg 14 in general stage = zero */

	nv2a_pixel_shader_key_canonicalize(&k0);
	nv2a_pixel_shader_key_canonicalize(&k6);
	nv2a_pixel_shader_key_canonicalize(&k7);
	nv2a_pixel_shader_key_canonicalize(&k14);

	CHECK(memcmp(&k0, &k6, sizeof(k0)) == 0, "reg 6 should fold to reg 0");
	CHECK(memcmp(&k0, &k7, sizeof(k0)) == 0, "reg 7 should fold to reg 0");
	CHECK(memcmp(&k0, &k14, sizeof(k0)) == 0, "general-stage reg 14 should fold to reg 0");

	glsl = nv2a_pixel_shader_to_glsl(&k0);
	CHECK(glsl != NULL, "glsl generated");
	CHECK(strstr(glsl, "vec3(1.0)") != NULL, "1 - zero should emit literal vec3(1.0)");
	CHECK(strstr(glsl, "signed_byte(") == NULL, "unused signed_byte helper omitted");
	CHECK(strstr(glsl, "dot0") == NULL, "unused dot0 omitted");
	CHECK(strstr(glsl, "fog =") == NULL, "unused fog calculation omitted");
	free(glsl);
}

static void test_backward_texture_liveness(void)
{
	struct nv2a_pixel_shader_key k1, k3;
	char *glsl;

	/* Text shader with 1 map vs 3 maps where only t0 is live (Leaks #3 / #6) */
	init_empty_key(&k1);
	k1.texture_modes = 0x00000001UL;
	k1.sampler_type[0] = _xgpu_sampler_2d;
	k1.combiner_state[D3DRS_PSCOMBINERCOUNT] = 0x00011102UL;
	k1.combiner_state[D3DRS_PSRGBINPUTS0] = 0x08010902UL;
	k1.combiner_state[D3DRS_PSRGBOUTPUTS0] = 0x00000089UL;
	k1.combiner_state[D3DRS_PSALPHAINPUTS0] = 0x18111912UL;
	k1.combiner_state[D3DRS_PSALPHAOUTPUTS0] = 0x00000089UL;
	k1.combiner_state[D3DRS_PSRGBINPUTS1] = 0x0A010804UL;
	k1.combiner_state[D3DRS_PSRGBOUTPUTS1] = 0x000000ACUL;
	k1.combiner_state[D3DRS_PSALPHAINPUTS1] = 0x1A111814UL;
	k1.combiner_state[D3DRS_PSALPHAOUTPUTS1] = 0x000000ACUL;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x0000000CUL;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x00001C00UL;

	k3 = k1;
	k3.texture_modes = 0x00000421UL; /* stages 0, 1, 2 all PROJECT2D */
	k3.sampler_type[1] = _xgpu_sampler_2d;
	k3.sampler_type[2] = _xgpu_sampler_2d;
	k3.color_sign[1] = 0xF;
	k3.color_sign[2] = 0xF;

	nv2a_pixel_shader_key_canonicalize(&k1);
	nv2a_pixel_shader_key_canonicalize(&k3);

	CHECK(memcmp(&k1, &k3, sizeof(k1)) == 0, "dead texture stages 1 and 2 must be stripped");
	CHECK(k3.texture_modes == 1UL, "only stage 0 remains live");
	CHECK(k3.sampler_type[1] == 0 && k3.sampler_type[2] == 0, "dead sampler types cleared");
	CHECK(k3.color_sign[1] == 0 && k3.color_sign[2] == 0, "dead color_sign cleared");

	glsl = nv2a_pixel_shader_to_glsl(&k3);
	CHECK(strstr(glsl, "uniform sampler2D tex0;") != NULL, "live tex0 declared");
	CHECK(strstr(glsl, "tex1") == NULL, "dead tex1 omitted from GLSL");
	CHECK(strstr(glsl, "tex2") == NULL, "dead tex2 omitted from GLSL");
	free(glsl);

	/* r0.a <- t0.a hardware init must keep stage 0 live */
	init_empty_key(&k1);
	k1.texture_modes = 1UL;
	k1.sampler_type[0] = _xgpu_sampler_2d;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x00001C00UL; /* G = r0.a */
	nv2a_pixel_shader_key_canonicalize(&k1);
	CHECK(k1.texture_modes == 1UL, "r0.a reading initial t0.a must keep stage 0 live");

	/* alpha_kill on stage 1 keeps stage 1 live even if combiners ignore t1 */
	init_empty_key(&k1);
	k1.texture_modes = 0x00000021UL;
	k1.sampler_type[0] = _xgpu_sampler_2d;
	k1.sampler_type[1] = _xgpu_sampler_2d;
	k1.alpha_kill[1] = 1;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x00003300UL;
	nv2a_pixel_shader_key_canonicalize(&k1);
	CHECK(((k1.texture_modes >> 5) & 0x1F) == 1UL, "alpha_kill[1] keeps stage 1 live");
	CHECK((k1.texture_modes & 0x1F) == 0UL, "unreferenced stage 0 still stripped when only stage 1 has alpha_kill");

	/* Active camo dot chain: stage 2 DOT_ST depends on stage 1 DOTPRODUCT and stage 0 CUBEMAP */
	init_empty_key(&k1);
	k1.texture_modes = 3UL | (0x11UL << 5) | (0x09UL << 10);
	k1.sampler_type[0] = _xgpu_sampler_cube;
	k1.sampler_type[2] = _xgpu_sampler_2d;
	k1.combiner_state[D3DRS_PSDOTMAPPING] = (1UL << 4) | (1UL << 8);
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x0000000AUL; /* D = t2 */
	nv2a_pixel_shader_key_canonicalize(&k1);
	CHECK((k1.texture_modes & 0x1F) == 3UL, "DOT_ST keeps input stage 0 live");
	CHECK(((k1.texture_modes >> 5) & 0x1F) == 0x11UL, "DOT_ST keeps stage 1 DOTPRODUCT live");
	CHECK(((k1.texture_modes >> 10) & 0x1F) == 0x09UL, "stage 2 DOT_ST stays live");

	/* Water reflection chain: stage 3 DOT_RFLCT_SPEC depends on stage 2, stage 1, and stage 0 */
	init_empty_key(&k1);
	k1.texture_modes = 0x00064621UL;
	k1.sampler_type[0] = _xgpu_sampler_2d;
	k1.sampler_type[3] = _xgpu_sampler_cube;
	k1.combiner_state[D3DRS_PSDOTMAPPING] = 0x00000111UL;
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x0000000BUL; /* D = t3 */
	nv2a_pixel_shader_key_canonicalize(&k1);
	CHECK(k1.texture_modes == 0x00064621UL, "DOT_RFLCT_SPEC keeps full stage 0..3 chain live");

	/* Effect zsprite: stage 3 DOT_ZW always stays live and keeps stage 2 DOTPRODUCT and stage 1/0 input live */
	init_empty_key(&k1);
	k1.texture_modes = 0x00054421UL;
	k1.sampler_type[0] = _xgpu_sampler_2d;
	k1.sampler_type[1] = _xgpu_sampler_2d;
	k1.combiner_state[D3DRS_PSINPUTTEXTURE] = 0x00110000UL; /* stages 2 and 3 read stage 1 */
	k1.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000008UL; /* D = t0 only */
	nv2a_pixel_shader_key_canonicalize(&k1);
	CHECK(k1.texture_modes == 0x00054421UL, "DOT_ZW keeps stages 1, 2, 3 live even if combiners only read t0");
}

static void test_fog_ppl_and_web_source_blend(void)
{
	struct nv2a_pixel_shader_key k, k2;
	char *glsl;

	/* Dead fog and dead per_pixel_lighting must be stripped */
	init_empty_key(&k);
	k.fog_enable = 1;
	k.fog_table_mode = 2;
	k.per_pixel_lighting = 2;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL; /* white */
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(k.fog_enable == 0 && k.fog_table_mode == 0, "dead fog stripped");
	CHECK(k.per_pixel_lighting == 0, "dead per_pixel_lighting stripped");

	/* Live fog and live v0.rgb keep both */
	init_empty_key(&k);
	k.fog_enable = 1;
	k.fog_table_mode = 0;
	k.per_pixel_lighting = 2;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x33040300UL; /* lerp(v0, fog, fog.a) */
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(k.fog_enable == 1, "live fog kept");
	CHECK(k.per_pixel_lighting == 2, "live per_pixel_lighting kept");
	glsl = nv2a_pixel_shader_to_glsl(&k);
	CHECK(strstr(glsl, "fog =") != NULL, "live fog emitted");
	CHECK(strstr(glsl, "model_lighting") != NULL, "live model_lighting emitted");
	free(glsl);

#ifdef HALO_WEB
	/* WebGL source_blend 1..4 all collapse to 1 */
	init_empty_key(&k);
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	k.source_blend = 1;
	nv2a_pixel_shader_key_canonicalize(&k);
	for (int sb = 2; sb <= 4; sb++)
	{
		init_empty_key(&k2);
		k2.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
		k2.source_blend = (unsigned char)sb;
		nv2a_pixel_shader_key_canonicalize(&k2);
		CHECK(memcmp(&k, &k2, sizeof(k)) == 0, "HALO_WEB source_blend 1..4 must collapse to 1");
	}
	glsl = nv2a_pixel_shader_to_glsl(&k);
	CHECK(strstr(glsl, "fragment_color = clamp(result, 0.0, 1.0) * blend_constant;") != NULL,
		"HALO_WEB source_blend emits unified multiply");
	free(glsl);
#endif
}

static void test_debug_flags_preserved(void)
{
	struct nv2a_pixel_shader_key k;
	char *glsl;

	cfg_debug_texture0 = 1;
	init_empty_key(&k);
	k.texture_modes = 1UL;
	k.sampler_type[0] = _xgpu_sampler_2d;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(k.texture_modes == 1UL, "debug.gpu_debug_texture0 keeps stage 0 live");
	cfg_debug_texture0 = 0;

	cfg_debug_expression = "ef_product.rgb + v1r0_sum.rgb";
	init_empty_key(&k);
	k.texture_modes = 1UL;
	k.sampler_type[0] = _xgpu_sampler_2d;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x080400E0UL;
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(k.texture_modes == 1UL, "debug.gpu_debug_expression keeps stages live");
	CHECK((k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] & 0xFFFF00E0UL) == 0x080400E0UL,
		"debug.gpu_debug_expression preserves E/F and v1r0_sum flags");
	glsl = nv2a_pixel_shader_to_glsl(&k);
	CHECK(strstr(glsl, "signed_byte(") != NULL, "debug expression keeps helper declarations");
	CHECK(strstr(glsl, "dot0") != NULL, "debug expression keeps dot0 declaration");
	CHECK(strstr(glsl, "ef_product") != NULL && strstr(glsl, "v1r0_sum") != NULL,
		"debug expression emits ef_product and v1r0_sum");
	free(glsl);
	cfg_debug_expression = "";
}

static void test_audit_regressions(void)
{
	struct nv2a_pixel_shader_key k;
	char *glsl;

	/* Xbox D3DCMP_GREATER (516 / 0x0204) preserved; invalid PC enum 5 stripped */
	init_empty_key(&k);
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x00001800UL;
	k.alpha_test_function = 516;
	k.alpha_test_samples = 4;
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(k.alpha_test_function == 516 && k.alpha_test_samples == 4,
		"Xbox D3DCMP_GREATER (516) and MSAA alpha_test_samples must be preserved");
	k.alpha_test_function = 5;
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(k.alpha_test_function == 0 && k.alpha_test_samples == 0,
		"invalid alpha_test_function 5 must be stripped");

	/* _mode_brdf + alpha_kill must keep consistent discard semantics after canonicalize */
	init_empty_key(&k);
	k.texture_modes = 0x08UL; /* _mode_brdf on stage 0 */
	k.sampler_type[0] = _xgpu_sampler_2d;
	k.alpha_kill[0] = 1;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000020UL;
	nv2a_pixel_shader_key_canonicalize(&k);
	glsl = nv2a_pixel_shader_to_glsl(&k);
	CHECK(strstr(glsl, "discard;") != NULL, "_mode_brdf with alpha_kill keeps discard after canonicalize");
	free(glsl);

	/* _mode_dot_reflect_diffuse on stage 1 keeps stage-3 dot_mapping and declares signed_bytes */
	init_empty_key(&k);
	k.texture_modes = 1UL | (0x0BUL << 5); /* stage 0 2D, stage 1 DOT_RFLCT_DIFF */
	k.sampler_type[0] = _xgpu_sampler_2d;
	k.sampler_type[1] = _xgpu_sampler_cube;
	k.combiner_state[D3DRS_PSDOTMAPPING] = (3UL << 8); /* stage 3 mapping = 3 -> signed_bytes */
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000009UL; /* t1 */
	nv2a_pixel_shader_key_canonicalize(&k);
	CHECK(((k.combiner_state[D3DRS_PSDOTMAPPING] >> 8) & 7) == 3,
		"stage 1 DOT_RFLCT_DIFF preserves stage 3 dot_mapping");
	glsl = nv2a_pixel_shader_to_glsl(&k);
	CHECK(strstr(glsl, "vec3 signed_bytes(") != NULL,
		"stage 1 DOT_RFLCT_DIFF with stage 3 signed_bytes mapping declares signed_bytes");
	free(glsl);
}

static void test_sso_varying_interface(void)
{
	/* Minimal 1-instruction NV2A VS: MOV oPos, v0 (end bit set) */
	static const DWORD dummy_vs[4] = { 0x00000000UL, 0x00200000UL, 0x00000000UL, 0x20000001UL };
	struct nv2a_pixel_shader_key k;
	char *vs_glsl, *ff_glsl, *fs_glsl;
	static const char *const locations[11] = {
		"layout(location = 0)", "layout(location = 1)", "layout(location = 2)",
		"layout(location = 3)", "layout(location = 4)", "layout(location = 5)",
		"layout(location = 6)", "layout(location = 7)", "layout(location = 8)",
		"layout(location = 9)", "layout(location = 10)",
	};
	int i;

	init_empty_key(&k);
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000004UL;
	k.per_pixel_lighting = 2;
	nv2a_pixel_shader_key_canonicalize(&k);

	vs_glsl = nv2a_vertex_shader_to_glsl(dummy_vs, 1, 0, NULL);
	ff_glsl = nv2a_fixed_function_glsl();
	fs_glsl = nv2a_pixel_shader_to_glsl(&k);

	CHECK(vs_glsl && ff_glsl && fs_glsl, "all GLSL generators succeeded");
#ifndef HALO_GLES
	CHECK(strstr(vs_glsl, "#version 450 core") != NULL, "desktop VS uses 450 core");
	CHECK(strstr(ff_glsl, "#version 450 core") != NULL, "desktop fixed-function VS uses 450 core");
	CHECK(strstr(fs_glsl, "#version 450 core") != NULL, "desktop FS uses 450 core");
	CHECK(strstr(vs_glsl, "out gl_PerVertex") != NULL, "desktop VS redeclares gl_PerVertex");
	CHECK(strstr(ff_glsl, "out gl_PerVertex") != NULL, "desktop FF VS redeclares gl_PerVertex");
	for (i = 0; i < 9; i++)
	{
		CHECK(strstr(vs_glsl, locations[i]) != NULL, "desktop VS has layout(location = 0..8)");
		CHECK(strstr(ff_glsl, locations[i]) != NULL, "desktop FF VS has layout(location = 0..8)");
		CHECK(strstr(fs_glsl, locations[i]) != NULL, "desktop FS has layout(location = 0..8)");
	}
	CHECK(strstr(fs_glsl, locations[9]) != NULL && strstr(fs_glsl, locations[10]) != NULL,
		"desktop lit FS has layout(location = 9..10) for world normal/pos");
#else
	CHECK(strstr(vs_glsl, "out gl_PerVertex") == NULL, "GLES VS must not declare gl_PerVertex");
	CHECK(strstr(fs_glsl, "layout(location = 0) in") == NULL, "GLES FS must not put layout(location) on varyings");
#endif

	free(vs_glsl);
	free(ff_glsl);
	free(fs_glsl);
}

static void test_self_normalizing_canonicalize(void)
{
	struct nv2a_pixel_shader_key k, ref;

	memset(&k, 0, sizeof(k));
	k.texture_modes = 1;
	k.combiner_state[D3DRS_PSCOMBINERCOUNT] = 1;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x00000008;
	k.combiner_state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x00001800;
	ref = k;
	ref.fog_enable = 1;
	ref.alpha_kill[0] = 1;
	ref.color_sign[0] = 0x05;
	k.fog_enable = 7;
	k.alpha_kill[0] = 5;
	k.color_sign[0] = 0xF5;
	k.pad[0] = 0xAA;
	k.pad[1] = 0xBB;
#ifndef HALO_GLES
	k.count_samples = 1;
#endif
	nv2a_pixel_shader_key_canonicalize(&k);
	nv2a_pixel_shader_key_canonicalize(&ref);
	CHECK(memcmp(&k, &ref, sizeof(k)) == 0, "canonicalize self-normalizes booleans, padding, color_sign, count_samples");
}

int main(void)
{
	test_idempotency_randomized();
	test_zero_register_folding();
	test_backward_texture_liveness();
	test_fog_ppl_and_web_source_blend();
	test_debug_flags_preserved();
	test_audit_regressions();
	test_sso_varying_interface();
	test_self_normalizing_canonicalize();
	if (failures)
		return 1;
	printf("ALL OK\n");
	return 0;
}
'''


GLES3_SHIM = r'''
#include <SDL3/SDL_opengl.h>
#ifndef GL_APIENTRY
#define GL_APIENTRY APIENTRY
#endif
#undef GLAPIENTRY
#undef GL_BGRA
GLAPI void GL_APIENTRY glDrawElementsBaseVertexEXT(GLenum mode, GLsizei count, GLenum type, const void *indices, GLint basevertex);
GLAPI void GL_APIENTRY glDrawElementsBaseVertexOES(GLenum mode, GLsizei count, GLenum type, const void *indices, GLint basevertex);
#ifndef GL_COMPRESSED_RGBA_ASTC_4x4_KHR
#define GL_COMPRESSED_RGBA_ASTC_4x4_KHR 0x93B0
#endif
#ifndef GL_COMPRESSED_RGB_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT 0x83F0
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif
#ifndef GL_CLAMP_TO_BORDER_EXT
#define GL_CLAMP_TO_BORDER_EXT 0x812D
#define GL_TEXTURE_BORDER_COLOR_EXT 0x1004
#endif
#ifndef GL_BGRA_EXT
#define GL_BGRA_EXT 0x80E1
#endif
'''


def linux_sdl3_include_flags():
    for candidate in (ROOT / "build/linux/third_party/SDL3/include", Path("/usr/include")):
        if (candidate / "SDL3/SDL_opengl.h").is_file():
            return ["-isystem", str(candidate)]
    pkg_config = shutil.which("pkg-config")
    if pkg_config:
        res = subprocess.run([pkg_config, "--cflags-only-I", "sdl3"], capture_output=True, text=True)
        if res.returncode == 0 and res.stdout.strip():
            return res.stdout.strip().split()
    pytest.skip("SDL3 headers not found in build/linux/third_party/SDL3/include or system")


def common_include_flags(work, defines):
    flags = [
        "-D_CRT_SECURE_NO_WARNINGS", "-DHALO_LINUX_PLATFORM_LAYER",
        "-include", str(ROOT / ("port/windows/include/halo_windows_prefix.h" if os.name == "nt"
                                else "port/linux/include/halo_linux_prefix.h")),
    ]
    if os.name == "nt":
        sdl_dirs = sorted((ROOT / "build/windows/third_party").glob("SDL3-*/include"))
        if not sdl_dirs:
            pytest.skip("SDL3 headers not fetched in build/windows/third_party")
        flags += [
            "-I", str(ROOT / "port/windows/include/posix"),
            "-I", str(ROOT / "port/windows/include/crt"),
            "-I", str(ROOT / "port/linux/src"),
            "-I", str(ROOT / "port/windows/include"),
            "-iquote", str(ROOT / "port/linux/include"),
            "-I", str(sdl_dirs[0]),
        ]
    else:
        plat_sem = ROOT / "build/linux/platform_msvc_semantics.h"
        if plat_sem.is_file():
            flags += ["-include", str(plat_sem)]
        flags += [
            "-I", str(ROOT / "port/linux/src"),
            "-I", str(ROOT / "port/linux/include"),
            *linux_sdl3_include_flags(),
        ]
    flags += [
        "-I", str(ROOT / "port/third_party/tomlc17"),
        "-I", str(ROOT / "port/third_party/expat"),
        "-I", str(ROOT / "port/third_party/kcp"),
        "-I", str(ROOT / "port/third_party/monocypher"),
        "-I", str(ROOT / "port/third_party/zlib"),
        "-I", str(ROOT / "source"),
        "-I", str(ROOT / "source/cseries"),
        "-I", str(ROOT / "port/include/xdk"),
    ]
    if any("HALO_GLES" in d for d in defines):
        (work / "GLES3").mkdir(exist_ok=True)
        (work / "GLES2").mkdir(exist_ok=True)
        (work / "GLES3/gl32.h").write_text(GLES3_SHIM)
        (work / "GLES2/gl2ext.h").write_text("/* shim */\n")
        flags += ["-I", str(work)]
    return flags


def build_and_run(tmp_path, name, defines):
    compiler = shutil.which(os.environ.get("CC", "clang"))
    if not compiler:
        pytest.skip("clang required")
    work = tmp_path / name
    work.mkdir()
    driver = work / "driver.c"
    driver.write_text(HARNESS_C)
    exe = work / ("shader_test.exe" if os.name == "nt" else "shader_test")
    target = ["--target=i686-pc-windows-msvc", "-fuse-ld=lld"] if os.name == "nt" else ["-m32"]
    cmd = [
        compiler, *target, *defines,
        "-std=gnu11", "-O2", "-Wall", "-Wno-unused-function", "-Wno-unused-variable",
        "-Wno-unknown-pragmas", "-Wno-microsoft-anon-tag", "-Wno-pragma-pack",
        "-Wno-ignored-attributes", "-Wno-duplicate-decl-specifier",
        "-Wno-missing-braces", "-Wno-ignored-pragmas",
        "-Wno-microsoft-enum-forward-reference", "-Wno-language-extension-token",
        *common_include_flags(work, defines),
        str(driver),
        str(ROOT / "port/linux/src/nv2a_psh.c"),
        str(ROOT / "port/linux/src/nv2a_vsh.c"),
        str(ROOT / "port/linux/src/mcc_environment_shader_gl.c"),
        "-o", str(exe),
        *([] if os.name == "nt" else ["-lm"]),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    assert res.returncode == 0, res.stdout + res.stderr
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
    assert run.returncode == 0, run.stdout + run.stderr
    assert "ALL OK" in run.stdout


@pytest.mark.parametrize("name,defines", [
    ("desktop_sso", []),
    ("gles300", ["-DHALO_GLES=1"]),
    ("webgl2", ["-DHALO_GLES=1", "-DHALO_WEB=1"]),
])
def test_shader_pipeline_variants(tmp_path, name, defines):
    build_and_run(tmp_path, name, defines)


@pytest.mark.parametrize("name,defines", [
    ("desktop_sso_syntax", []),
    ("gles300_syntax", ["-DHALO_GLES=1"]),
    ("android_gles300_syntax", ["-DHALO_GLES=1", "-DHALO_ANDROID=1"]),
    ("webgl2_syntax", ["-DHALO_GLES=1", "-DHALO_WEB=1"]),
])
def test_d3d8_gl_cross_platform_syntax(tmp_path, name, defines):
    compiler = shutil.which(os.environ.get("CC", "clang"))
    if not compiler:
        pytest.skip("clang required")
    work = tmp_path / name
    work.mkdir()
    target = ["--target=i686-pc-windows-msvc"] if os.name == "nt" else ["-m32"]
    cmd = [
        compiler, *target, *defines, "-fsyntax-only",
        "-std=gnu11", "-Wall", "-Werror", "-Wno-unused-function", "-Wno-unused-variable",
        "-Wno-unknown-pragmas", "-Wno-microsoft-anon-tag", "-Wno-pragma-pack",
        "-Wno-ignored-attributes", "-Wno-duplicate-decl-specifier",
        "-Wno-missing-braces", "-Wno-ignored-pragmas",
        "-Wno-microsoft-enum-forward-reference", "-Wno-language-extension-token",
        "-Wno-nonportable-include-path",
        *common_include_flags(work, defines),
        str(ROOT / "port/linux/src/d3d8_gl.c"),
        str(ROOT / "port/linux/src/nv2a_psh.c"),
        str(ROOT / "port/linux/src/nv2a_vsh.c"),
        str(ROOT / "port/linux/src/xgpu_post.c"),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    assert res.returncode == 0, res.stdout + res.stderr


def test_shader_precompile_syntax():
    compiler = shutil.which(os.environ.get("CC", "clang"))
    if not compiler:
        pytest.skip("clang required")
    if os.name == "nt":
        target = ["--target=i686-pc-windows-msvc"]
        platform_flags = [
            "-D_USE_32BIT_TIME_T", "-D_CRT_SECURE_NO_WARNINGS",
            "-include", str(ROOT / "port/windows/include/halo_windows_prefix.h"),
            "-I", str(ROOT / "port/windows/include/crt"),
            "-I", str(ROOT / "port/windows/include"),
        ]
    else:
        target = ["-m32"]
        platform_flags = [
            "-include", str(ROOT / "port/linux/include/halo_linux_prefix.h"),
            "-I", str(ROOT / "port/linux/include"),
        ]
        game_sem = ROOT / "build/linux/halo_msvc_semantics.h"
        if game_sem.is_file():
            platform_flags += ["-include", str(game_sem)]
    cmd = [
        compiler, *target, "-fsyntax-only", "-std=gnu89", "-fms-extensions",
        "-Wall", "-Werror", "-Wno-unused-function", "-Wno-unused-variable",
        "-Wno-unknown-pragmas", "-Wno-microsoft-anon-tag", "-Wno-pragma-pack",
        "-Wno-ignored-attributes", "-Wno-duplicate-decl-specifier",
        "-Wno-missing-braces", "-Wno-ignored-pragmas", "-Wno-visibility", "-Wno-c99-compat",
        "-Wno-microsoft-enum-forward-reference", "-Wno-language-extension-token",
        "-Wno-nonportable-include-path",
        "-Dxbox",
        *platform_flags,
        "-iquote", str(ROOT / "port/linux/include"),
        "-iquote", str(ROOT / "port/linux/game"),
        "-I", str(ROOT / "source"),
        "-I", str(ROOT / "source/cseries"),
        "-I", str(ROOT / "source/cache"),
        "-I", str(ROOT / "source/math"),
        "-I", str(ROOT / "source/memory"),
        "-I", str(ROOT / "source/shaders"),
        "-I", str(ROOT / "source/tag_files"),
        "-I", str(ROOT / "source/rasterizer"),
        "-I", str(ROOT / "source/bitmaps"),
        "-I", str(ROOT / "source/interface"),
        "-I", str(ROOT / "port/include/xdk"),
        str(ROOT / "port/linux/game/shader_precompile.c"),
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)
    assert res.returncode == 0, res.stdout + res.stderr
