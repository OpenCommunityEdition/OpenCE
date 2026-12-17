#include "harness.h"
#include <stdarg.h>
typedef unsigned long DWORD;
typedef int BOOL;
static BOOL xgpu_reversed_depth;
#define XGPU_VERTEX_ATTRIBUTE_COUNT 16
#define XGPU_VERTEX_CONSTANT_COUNT 192
#define XGPU_VERTEX_CONSTANT_BIAS 96
struct xgpu_text;
void xgpu_text_append(struct xgpu_text *text, const char *format, ...);
#include "under_test.inc"
void xgpu_text_append(struct xgpu_text *text, const char *format, ...)
{
	char buffer[16384];
	va_list args;
	int length;
	va_start(args, format); length = vsnprintf(buffer, sizeof(buffer), format, args); va_end(args);
	CHECK(length >= 0 && length < sizeof(buffer), "bounded shader append");
	text->buffer = realloc(text->buffer, text->length + length + 1);
	memcpy(text->buffer + text->length, buffer, length + 1);
	text->length += length;
}

#ifndef HALO_GLES
static void check_point_receiver(int plasma, int mode)
{
	struct xgpu_text pixel = {0};
	const char *lookup;
	int slot;

	model_lighting(&pixel, 1, plasma, mode, FALSE);
	lookup = strstr(pixel.buffer, "modern_model(xWorldPosition,strength,cone)");
	CHECK(lookup, "the receiver uses the light's own strength and cone");
	CHECK((strstr(pixel.buffer, "beam_visibility(xWorldPosition)") != NULL) == (mode == 5),
		"only the flashlight variant samples the beam");
	for (slot = 0; slot < 2; slot++)
	{
		int first = 1 + 3 * slot;
		const char *strength, *cone;
		char term[192];

		snprintf(term, sizeof(term), "strength[%d] = %smax(1.0 - distance_squared * model_lights[%d].w, 0.0)",
			slot, plasma ? "plasma_model_falloff(" : "", first);
		strength = strstr(pixel.buffer, term);
		snprintf(term, sizeof(term), "cone[%d] = clamp(dot(l, -model_lights[%d].xyz) * model_lights[%d].w + model_lights[%d].w",
			slot, first + 1, first + 1, first + 2);
		cone = strstr(pixel.buffer, term);
		CHECK(strength && cone && strength < cone && cone < lookup, "slot %d evaluated before shadow filtering", slot);
		if (plasma)
		{
			const char *falloff;
			snprintf(term, sizeof(term), "plasma_model_slots[%d],%d,xWorldPosition) * clamp(dot(l, n)", slot, slot);
			falloff = strstr(strength, term);
			CHECK(falloff && falloff < cone, "plasma occlusion and facing use slot %d", slot);
		}
		if (mode == 5)
		{
			const char *beam;
			snprintf(term, sizeof(term), "((spot_flash_slots & %d)!=0 ? beam : 1.0)", 1 << slot);
			beam = strstr(strength, term);
			CHECK(beam && beam < cone, "beam affects the strength of slot %d", slot);
		}
		snprintf(term, sizeof(term), "light += strength[%d] * visibility[%d] * cone[%d] * model_lights[%d].xyz;",
			slot, slot, slot, first + 2);
		CHECK(strstr(lookup, term), "slot %d retains visibility, cone and colour order", slot);
	}
	free(pixel.buffer);
}
#endif

int main(int argc, char **argv)
{
	unsigned int i, recognized = 0;
	int enabled, per_pixel, packed, reversed;
#ifndef HALO_GLES
	int distant_receivers = 0;
#endif
	struct xgpu_text pixel = {0};
#ifndef HALO_GLES
	if (argc == 4 && strcmp(argv[1], "receiver") == 0)
	{
		modern_shadow_emit(&pixel, atoi(argv[2]), atoi(argv[3]), FALSE);
		fputs(pixel.buffer, stdout);
		free(pixel.buffer);
		return 0;
	}
#endif
	if (argc == 6 && strcmp(argv[1], "translated") == 0)
	{
		struct nv2a_vertex_lighting lighting;
		char *shader;
		int model;
		i = atoi(argv[3]);
		CHECK(i < sizeof(lengths)/sizeof(lengths[0]), "valid program");
#ifndef HALO_GLES
		xgpu_reversed_depth = atoi(argv[2]);
#endif
		model = nv2a_vertex_shader_lighting(programs[i], lengths[i], &lighting);
		shader = nv2a_vertex_shader_to_glsl(programs[i], lengths[i], atoi(argv[5]) ? 2 : 0,
			model ? &lighting : NULL, atoi(argv[4]));
		fputs(shader, stdout);
		free(shader);
		return 0;
	}
	if (argc == 3 && strcmp(argv[1], "fixed") == 0)
	{
		char *shader;
#ifndef HALO_GLES
		xgpu_reversed_depth = atoi(argv[2]);
#endif
		shader = nv2a_fixed_function_glsl();
		fputs(shader, stdout);
		free(shader);
		return 0;
	}
	for (reversed = 0; reversed < 2; reversed++)
	for (enabled = 0; enabled < 2; enabled++)
	for (per_pixel = 0; per_pixel < 2; per_pixel++)
	for (packed = 0; packed < 2; packed++)
	for (i = 0; i < sizeof(lengths)/sizeof(lengths[0]); i++)
	{
		struct nv2a_vertex_lighting lighting;
		int model = nv2a_vertex_shader_lighting(programs[i], lengths[i], &lighting);
		int point = model && lighting.lights == 2;
		char *shader;
#ifndef HALO_GLES
		xgpu_reversed_depth = reversed;
#endif
		shader = nv2a_vertex_shader_to_glsl(programs[i], lengths[i], packed ? 2 : 0,
			per_pixel && model ? &lighting : NULL, enabled);
		CHECK((strstr(shader, "position.z += depth_bias * position.w") != NULL) == xgpu_reversed_depth,
			"depth bias follows the desktop depth mode in program %u", i);
#ifndef HALO_GLES
		if (per_pixel && model && !point && lighting.position_instruction != ~0UL)
		{
			CHECK(strstr(shader, "xWorldPosition = r"), "distant-lit model exports its skinned world position");
			distant_receivers++;
		}
#endif
		if (point && enabled)
		{
			recognized++;
#ifndef HALO_ANDROID
			CHECK(strstr(shader, "if (plasma_model_slots[0] > 0.5)"), "first point light color reached in program %u", i);
			CHECK(strstr(shader, "if (plasma_model_slots[1] > 0.5)"), "second point light color reached in program %u", i);
			CHECK(strstr(shader, "vec3 plasma_model_position") < strstr(shader, "B.xyz *="), "position captured before color use");
#endif
		}
		else CHECK(!strstr(shader, "plasma_") && !strstr(shader, "sampler3D"), "disabled and non-point programs are stock");
#ifdef HALO_ANDROID
		CHECK(!strstr(shader, "plasma_") && !strstr(shader, "sampler3D"), "Android vertex program has no optional lighting");
#endif
		free(shader);
	}
#ifndef HALO_GLES
	CHECK(distant_receivers > 0, "stock distant-only model shadow receivers exercised");
	model_lighting(&pixel, 0, 0, 3, FALSE);
	CHECK(strstr(pixel.buffer, "in vec3 xWorldPosition") && strstr(pixel.buffer, "modern_environment_visibility(i,xWorldPosition)") &&
		strstr(pixel.buffer, "distant.x") && strstr(pixel.buffer, "distant.y") &&
		!strstr(pixel.buffer, "vec3 to_light") && !strstr(pixel.buffer, "modern_model("),
		"distant-only models receive environmental shadows independently of point lights");
	free(pixel.buffer);memset(&pixel, 0, sizeof(pixel));
	modern_shadow_emit(&pixel, 3, 2, FALSE);
	CHECK(!strstr(pixel.buffer, "model_covered"), "unaffected receivers keep their original shader cache key");
	CHECK(strstr(pixel.buffer, "modern_visibility_map(modern_depth[i],light,p-light.xyz,strength[i]!=0. && cone[i]!=0.)"),
		"test each slot's strength and cone separately for zero");
	free(pixel.buffer);memset(&pixel, 0, sizeof(pixel));
	modern_shadow_emit(&pixel, 5, 2, TRUE);
	modern_spot_emit(&pixel, TRUE);
	model_lighting(&pixel, 1, 0, 5, TRUE);
	CHECK(strstr(pixel.buffer, "if(!model_covered)return 1.") && strstr(pixel.buffer, "if(!model_covered)return 0.") &&
		strstr(pixel.buffer, "if (!model_covered) n = vec3(0.0)"), "masked fragments bypass each shadow filter");
	free(pixel.buffer);memset(&pixel, 0, sizeof(pixel));
	modern_spot_emit(&pixel, FALSE);
	model_lighting(&pixel, 1, 0, 5, FALSE);
	CHECK(!strstr(pixel.buffer, "model_covered"), "ordinary models and beams omit the coverage path");
	free(pixel.buffer);memset(&pixel, 0, sizeof(pixel));
	for (enabled = 0; enabled < 2; enabled++)
	{
		check_point_receiver(enabled, 3);
		check_point_receiver(enabled, 5);
	}
#endif
	CHECK(recognized >= 2, "real two-point-light programs tested");
	for (enabled = 0; enabled < 2; enabled++)
	{
		model_lighting(&pixel, 1, enabled, 0, FALSE);
		CHECK(!strstr(pixel.buffer, "modern_model(") && !strstr(pixel.buffer, "visibility["),
			"unshadowed lights use neither receiver nor visibility slots");
#ifdef HALO_ANDROID
		CHECK(!strstr(pixel.buffer, "plasma_") && !strstr(pixel.buffer, "sampler3D"), "Android per-pixel lighting is stock");
#else
		if (enabled)
			CHECK(strstr(pixel.buffer, "plasma_model_falloff") && strstr(pixel.buffer, "plasma_model_slots[1]"), "supported per-pixel lighting retained");
		else
			CHECK(!strstr(pixel.buffer, "plasma_") && !strstr(pixel.buffer, "sampler3D"), "disabled per-pixel lighting has no feature code");
#endif
		if (!strstr(pixel.buffer, "plasma_model_falloff"))
		{
			CHECK(strstr(pixel.buffer, "light += max(1.0 - distance_squared * model_lights[1].w, 0.0)"), "first stock point light");
			CHECK(strstr(pixel.buffer, "light += max(1.0 - distance_squared * model_lights[4].w, 0.0)"), "second stock point light");
		}
		free(pixel.buffer);
		memset(&pixel, 0, sizeof(pixel));
		model_lighting(&pixel, 0, enabled, 0, FALSE);
		CHECK(!strstr(pixel.buffer, "plasma_") && !strstr(pixel.buffer, "xWorldPosition"), "ambient-only models unchanged");
		free(pixel.buffer);
		memset(&pixel, 0, sizeof(pixel));
	}
	return 0;
}
