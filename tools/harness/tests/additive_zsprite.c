#include "harness.h"
#include <stdarg.h>

typedef unsigned long DWORD;
typedef int BOOL;
enum { GL_ONE = 1, GL_FUNC_ADD = 0x8006 };
static struct { int blend, blend_equation, blend_source, blend_destination, color_mask,
	depth_mask, stencil_test, stencil_write_mask; } gl_state;
static struct { int visibility_test_active; } device;
static DWORD D3D__TextureState[4][32];
static const char *expression = "";
static int flat;
#define config_string(name) expression
#define config_boolean(name) flat
#include "under_test.inc"

static void check_translation(struct nv2a_pixel_shader_key key, BOOL early_out)
{
	struct xgpu_text text = {0};
	const char *grad, *discard, *lookup;
	int stage;

	key.additive_zsprite = additive_zsprite_draw(&key);
	for (stage = 0; stage < 4; stage++)
		texture_stage(&text, &key, stage);
	grad = strstr(text.buffer, "dFdy(depth_uv)");
	discard = strstr(text.buffer, "if (all(equal(t0.rgb, vec3(0.0)))) discard;");
	lookup = strstr(text.buffer, "textureGrad(tex1,");
	if (early_out)
		CHECK(grad && discard && lookup && grad < discard && discard < lookup,
			"every lane supplies derivatives before black fragments skip the depth lookup");
	else
		CHECK(!discard && !lookup && strstr(text.buffer, "t1 = texture(tex1"),
			"draws with other outputs or texture requirements retain their ordinary lookup");
	CHECK(strstr(text.buffer, "clamp(dot2 / dot3 / 16777215.0"), "keep the particle's depth");
	free(text.buffer);
}

int main(void)
{
	struct nv2a_pixel_shader_key key = {0};
	DWORD *state = key.combiner_state;

	key.texture_modes = 0x54421;
	key.sampler_type[0] = key.sampler_type[1] = _xgpu_sampler_2d;
	state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x0c;
	state[D3DRS_PSRGBINPUTS0] = 0x08050000;
	state[D3DRS_PSRGBOUTPUTS0] = 0xc0;
	state[D3DRS_PSCOMBINERCOUNT] = 1;
	gl_state.blend = TRUE;
	gl_state.blend_source = gl_state.blend_destination = GL_ONE;
	gl_state.blend_equation = GL_FUNC_ADD;
	gl_state.color_mask = 7;
	gl_state.stencil_test = TRUE;
	check_translation(key, TRUE);
	state[D3DRS_PSCOMBINERCOUNT] = 2;
	state[D3DRS_PSRGBINPUTS0 + 1] = 0x0c140000;
	state[D3DRS_PSRGBOUTPUTS0 + 1] = 0xc00;
	check_translation(key, TRUE);

#define CHECK_FALLBACK(field, value) do { DWORD saved = (field); (field) = (value); \
	check_translation(key, FALSE); (field) = saved; } while (0)
	CHECK_FALLBACK(gl_state.color_mask, 15);
	CHECK_FALLBACK(gl_state.depth_mask, TRUE);
	CHECK_FALLBACK(gl_state.stencil_write_mask, 1);
	CHECK_FALLBACK(device.visibility_test_active, TRUE);
	CHECK_FALLBACK(gl_state.blend, FALSE);
	CHECK_FALLBACK(gl_state.blend_source, 0);
	CHECK_FALLBACK(gl_state.blend_destination, 0);
	CHECK_FALLBACK(gl_state.blend_equation, 0x800a);
	CHECK_FALLBACK(key.source_blend, 1);
	CHECK_FALLBACK(D3D__TextureState[1][D3DTSS_MIPMAPLODBIAS], 0x3f800000);
	CHECK_FALLBACK(key.alpha_kill[0], TRUE);
	CHECK_FALLBACK(key.alpha_test_samples, 4);
	CHECK_FALLBACK(key.sampler_type[1], _xgpu_sampler_cube);
	CHECK_FALLBACK(state[D3DRS_PSFINALCOMBINERINPUTSABCD], 0x01);
	CHECK_FALLBACK(state[D3DRS_PSRGBINPUTS0 + 1], 0x0c142034);
	CHECK_FALLBACK(state[D3DRS_PSRGBINPUTS0], 0x08080000);
	CHECK_FALLBACK(flat, TRUE);
	expression = "t1.b";
	check_translation(key, FALSE);
	return 0;
}
