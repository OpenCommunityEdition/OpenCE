#include "harness.h"

typedef unsigned long DWORD;
typedef int BOOL;
#include "under_test.inc"

int main(void)
{
	struct nv2a_pixel_shader_key key = {0};
	DWORD *state = key.combiner_state;

	key.modern_shadow = 1;
	key.alpha_test_function = D3DCMP_GREATER;
	state[D3DRS_PSCOMBINERCOUNT] = 6;
	state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x1d200d00;
	/* Stage 2 reads t1 for CD but writes only AB. */
	state[D3DRS_PSRGBINPUTS0 + 2] = 0xcd4b0809;
	state[D3DRS_PSRGBOUTPUTS0 + 2] = 0x20d0;
	state[D3DRS_PSRGBINPUTS0 + 4] = 0x0c091c09;
	state[D3DRS_PSRGBOUTPUTS0 + 4] = 0x110cd;
	state[D3DRS_PSALPHAINPUTS0 + 4] = 0x1d1d151c;
	state[D3DRS_PSALPHAOUTPUTS0 + 4] = 0xd5;
	state[D3DRS_PSRGBINPUTS0 + 5] = 0x0c150d1d;
	state[D3DRS_PSRGBOUTPUTS0 + 5] = 0x10cd;
	CHECK(can_defer_specular_shadow(&key), "unused CD does not need the shadow");
	state[D3DRS_PSCOMBINERCOUNT] = 8;
	state[D3DRS_PSRGBOUTPUTS0 + 4] = 0x210cd;
	state[D3DRS_PSALPHAINPUTS0 + 6] = state[D3DRS_PSALPHAINPUTS0 + 7] = 0x1d1d0000;
	state[D3DRS_PSALPHAOUTPUTS0 + 6] = state[D3DRS_PSALPHAOUTPUTS0 + 7] = 0xd0;
	CHECK(can_defer_specular_shadow(&key), "the extra squaring stages leave r1.b alone");

#define CHECK_FALLBACK(field, value) do { DWORD saved = (field); (field) = (value); \
	CHECK(!can_defer_specular_shadow(&key), #field " requires the original lookup"); (field) = saved; } while (0)
	CHECK_FALLBACK(key.modern_shadow, 2);
	CHECK_FALLBACK(key.alpha_test_samples, 2);
	CHECK_FALLBACK(key.coverage_alpha, 1);
	CHECK_FALLBACK(key.alpha_test_function, D3DCMP_GREATEREQUAL);
	CHECK_FALLBACK(state[D3DRS_PSCOMBINERCOUNT], 5);
	CHECK_FALLBACK(state[D3DRS_PSFINALCOMBINERINPUTSEFG], 0x1d201d00);
	CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + 2], 0x20dc);
	CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + 2], 0x2c00);
	CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + 2], 0x2090);
	state[D3DRS_PSALPHAINPUTS0] = 0x19000000;
	CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0], 0xd0);
	CHECK_FALLBACK(state[D3DRS_PSALPHAINPUTS0 + 4], 0x1d1c151c);
	CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + 4], 0x100d5);
	CHECK_FALLBACK(state[D3DRS_PSRGBINPUTS0 + 4], 0x0c090c09);
	CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + 5], 0x110cd);
	CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + 7], 0xd0);
	return 0;
}
