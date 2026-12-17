#include "harness.h"

typedef unsigned long DWORD;
typedef int BOOL;
#include "under_test.inc"

int main(void)
{
	/* set_environment_shader_pixel_shader selects the detail mask and
	   whether the product precedes or follows diffuse lighting. */
	static const DWORD masks[] = {0, 0x20, 0x2d, 0x0d, 0x3c, 0x1c, 0x39, 0x19, 0x3a, 0x1a};
	struct nv2a_pixel_shader_key key = {0};
	DWORD *state = key.combiner_state, *rgb = state + D3DRS_PSRGBINPUTS0;
	DWORD *out = state + D3DRS_PSRGBOUTPUTS0;
	unsigned i;
	int after, doubled, half_base;

	state[D3DRS_PSCOMBINERCOUNT] = 0x11008;
	out[3] = 0x900;
	out[7] = 0xc00;
	for (after = 0; after <= 1; after++)
	for (doubled = 0; doubled <= 1; doubled++)
	for (half_base = 0; half_base <= 1; half_base++)
	for (i = 0; i < sizeof(masks) / sizeof(masks[0]); i++)
	{
		DWORD a = masks[i] ^ 0x20;
		int expected = (int)a | (half_base ? 0x100 : 0) | (after ? 0x200 : 0) | (doubled ? 0x400 : 0);
		rgb[3] = (a << 24) | (half_base ? 0xa00000 : 0x200000) | (masks[i] << 8) | 9;
		out[6] = after ? 0xc00 : 0x800;
		rgb[6] = after ? 0x08040b1d : doubled ? 0x08090809 : 0x08090000;
		rgb[7] = after ? (doubled ? 0x0c090c09 : 0x0c090000) : 0x08040b1d;
		key.modern_shadow = 3;
		key.per_pixel_lighting = 1;
		CHECK(model_detail_supported(&key) && nv2a_model_detail_blend(&key) == expected,
			"directional detail mask, product and order");
		key.modern_shadow = 5;
		key.per_pixel_lighting = 2;
		CHECK(model_detail_supported(&key) && nv2a_model_detail_blend(&key) == expected,
			"point and projector shadows retain the same detail");
	}
#define CHECK_FALLBACK(field, value) do { DWORD saved = (field); (field) = (value); \
	CHECK(!model_detail_supported(&key), #field " requires the original combiner"); (field) = saved; } while (0)
	CHECK_FALLBACK(key.modern_shadow, 4);
	CHECK_FALLBACK(key.per_pixel_lighting, 0);
	CHECK_FALLBACK(state[D3DRS_PSCOMBINERCOUNT], 7);
	CHECK_FALLBACK(rgb[3], 0x08a02809);
	CHECK_FALLBACK(rgb[3], 0x3aa03a09);
	CHECK_FALLBACK(rgb[3], 0x3a001a09);
	CHECK_FALLBACK(rgb[3], 0x3aa01a08);
	CHECK_FALLBACK(rgb[6], 0x08040b1c);
	CHECK_FALLBACK(rgb[7], 0x0c204920);
	CHECK_FALLBACK(out[3], 0x800);
	CHECK_FALLBACK(out[6], 0x800);
	CHECK_FALLBACK(out[7], 0x10c00);
	CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + 3], 0xc0);
	CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + 6], 0xd0);
	CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + 7], 0x800);
#undef CHECK_FALLBACK
	/* An inherited stage writes r0.a on the first live draw. An explicit
	   final combiner decides whether that write can be discarded. */
	state[D3DRS_PSALPHAINPUTS0 + 3] = 0x12201120;
	state[D3DRS_PSALPHAOUTPUTS0 + 3] = 0x4c00;
	state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x1c200000;
	discard_dead_r0_alpha(state);
	CHECK(!model_detail_supported(&key), "keep a final read of the inherited alpha");
	state[D3DRS_PSFINALCOMBINERINPUTSABCD] = 0x0c200000;
	{
		struct nv2a_pixel_shader_key normalized = key;
		discard_dead_r0_alpha(normalized.combiner_state);
		CHECK(model_detail_supported(&normalized), "draw with a dead alpha write can use the prepared program");
		CHECK(nv2a_model_detail_blend(&normalized) == nv2a_model_detail_blend(&key),
			"raw draw and prepared material select the same RGB blend");
	}
	return 0;
}
