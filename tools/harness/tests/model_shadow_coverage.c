#include "harness.h"

typedef unsigned long DWORD;
typedef int BOOL;
#include "under_test.inc"

int main(void)
{
	struct nv2a_pixel_shader_key key = {0};
	DWORD *state = key.combiner_state;
	int i;

	key.modern_shadow = 3;
	key.per_pixel_lighting = 1;
	key.shadow_filter = 1;
	key.alpha_test_function = D3DCMP_GREATER;
	key.alpha_test_samples = 2;
	key.texture_modes = _mode_project2d | (_mode_project2d << 5) | (_mode_project2d << 10) | (_mode_cubemap << 15);
	state[D3DRS_PSFINALCOMBINERINPUTSEFG] = 0x1800;
	state[D3DRS_PSCOMBINERCOUNT] = 8;
	CHECK(!model_texture_coverage(&key), "Fast retains the existing shader and its cache key");
	key.shadow_filter = 2;
	CHECK(model_texture_coverage(&key), "direct texture alpha on a PCSS sun receiver");
	key.modern_shadow = 5;
	key.per_pixel_lighting = 2;
	CHECK(model_texture_coverage(&key), "PCSS with point and fixture shadows");
#define CHECK_FALLBACK(field, value) do { DWORD saved = (field); (field) = (value); \
	CHECK(!model_texture_coverage(&key), #field " needs the final alpha"); (field) = saved; } while (0)
	CHECK_FALLBACK(key.modern_shadow, 2);
	CHECK_FALLBACK(key.per_pixel_lighting, 0);
	CHECK_FALLBACK(key.shadow_filter, 0);
	CHECK_FALLBACK(key.shadow_filter, 1);
	CHECK_FALLBACK(key.alpha_test_function, D3DCMP_LESS);
	CHECK_FALLBACK(key.alpha_test_samples, 0);
	CHECK_FALLBACK(key.alpha_test_samples, 4);
	CHECK_FALLBACK(key.coverage_alpha, 1);
	CHECK_FALLBACK(key.texture_modes, (key.texture_modes & ~31) | _mode_clipplane);
	CHECK_FALLBACK(state[D3DRS_PSFINALCOMBINERINPUTSEFG], 0x1a00);
	CHECK_FALLBACK(state[D3DRS_PSFINALCOMBINERINPUTSEFG], 0x0800);
	CHECK_FALLBACK(state[D3DRS_PSFINALCOMBINERINPUTSEFG], 0x3800);
	for (i = 0; i < 4; i++) CHECK_FALLBACK(key.alpha_kill[i], 1);
	for (i = 0; i < 8; i++)
	{
		CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + i], 0x008);
		CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + i], 0x080);
		CHECK_FALLBACK(state[D3DRS_PSALPHAOUTPUTS0 + i], 0x800);
		CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + i], 0x80080);
		CHECK_FALLBACK(state[D3DRS_PSRGBOUTPUTS0 + i], 0x40008);
	}
#undef CHECK_FALLBACK
	state[D3DRS_PSRGBOUTPUTS0] = 0x0088;
	CHECK(model_texture_coverage(&key), "writing RGB alone preserves the texture alpha");
	return 0;
}
