#include "harness.h"
#include <math.h>
/* gearbox_chicago_multiply: the fade stage custom_edition_chicago_fade
(custom_edition_chicago.inl) writes for a transparent chicago shader, worked
out by the register combiner's arithmetic over fades and colours */

typedef int boolean;
#include "enums.inc"

struct shader_transparent_chicago { short framebuffer_blend_function; };
struct pixel_shader_definition { unsigned long rgb_inputs[8]; };

static boolean listed;
#define custom_edition_cache_relies_on(behaviour) \
	(listed && (behaviour) == _custom_edition_behaviour_gearbox_chicago_multiply)

#include "fade.inc"
#include "xbox.inc"

/* the combiner's registers: [register][0 colour, 1 alpha] */
static double registers[16][2];

static double input_value(unsigned long input)
{
	double x = registers[input & 15][(input & 0x10) ? 1 : 0];

	switch (input & 0xE0)
	{
		case 0x00: return x > 0.0 ? x : 0.0;
		case 0x20: return 1.0 - (x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x);
		case 0x80: return (x > 0.0 ? x : 0.0) - 0.5;
		case 0xA0: return 0.5 - (x > 0.0 ? x : 0.0);
		case 0xC0: return x;
	}
	CHECK(0, "input 0x%02lx has a mapping this test does not know", input);
	return 0.0;
}

/* A*B + C*D */
static double combined(unsigned long inputs)
{
	return input_value(inputs >> 24 & 255)*input_value(inputs >> 16 & 255) +
		input_value(inputs >> 8 & 255)*input_value(inputs & 255);
}

/* the fade registers a shader's fade mode selects (none, perpendicular,
parallel) */
static unsigned long const fades[] = { 0x14, 0x15, 0x05 };

/* r0 is c; the fade register f, the other vertex colours something else */
static void set_registers(unsigned long fade, double f, double c)
{
	registers[4][0] = 0.3; registers[4][1] = 0.6;
	registers[5][0] = 0.8; registers[5][1] = 0.1;
	registers[fade & 15][(fade & 0x10) ? 1 : 0] = f;
	registers[12][0] = c;
	return;
}

/* each blend function's fade stage for each fade and colour; expected is
-1 for a stage left as the Xbox wrote it */
static void check_stage(short blend, double (*expected)(double f, double c))
{
	struct shader_transparent_chicago chicago;
	struct pixel_shader_definition pixel_shader;
	int fade_index, i, j, stage;

	chicago.framebuffer_blend_function = blend;
	for (fade_index = 0; fade_index < 3; fade_index++)
	{
		unsigned long fade = fades[fade_index];

		for (stage = 0; stage < 5; stage++)
		{
			for (i = 0; i < 8; i++)
				pixel_shader.rgb_inputs[i] = 0x11111111UL*(i + 1);
			pixel_shader.rgb_inputs[stage] = XBOX_MULTIPLY(fade);
			custom_edition_chicago_fade(&chicago, &pixel_shader, (short)stage, fade);
			for (i = 0; i < 8; i++)
			{
				if (i != stage)
					CHECK(pixel_shader.rgb_inputs[i] == 0x11111111UL*(i + 1),
						"blend %d changed stage %d, not %d", blend, i, stage);
			}
			if (!expected)
			{
				CHECK(pixel_shader.rgb_inputs[stage] == XBOX_MULTIPLY(fade),
					"blend %d's fade stage changed to 0x%08lx", blend, pixel_shader.rgb_inputs[stage]);
				continue;
			}
			for (i = 0; i <= 4; i++)
			{
				for (j = 0; j <= 4; j++)
				{
					double f = i/4.0, c = j/4.0;

					set_registers(fade, f, c);
					CHECK(fabs(combined(pixel_shader.rgb_inputs[stage]) - expected(f, c)) < 1e-9,
						"blend %d, fade 0x%02lx, f %g, c %g: %g, not %g", blend, fade, f, c,
						combined(pixel_shader.rgb_inputs[stage]), expected(f, c));
				}
			}
		}
	}
	return;
}

static double halo_pc_multiply(double f, double c) { return (1.0 - f)*c + f; }
static double halo_pc_double_multiply(double f, double c) { return f/2.0 + c/2.0; }
static double xbox_multiply(double f, double c) { return c*f + (1.0 - f); }
static double xbox_double_multiply(double f, double c) { return c*f + (1.0 - f)/2.0; }

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";
	short blend;
	int fade_index, i, j;

	if (!strcmp(name, "multiply"))
	{
		listed = 1;
		check_stage(_framebuffer_blend_function_multiply, halo_pc_multiply);
		check_stage(_framebuffer_blend_function_component_min, halo_pc_multiply);
	}
	else if (!strcmp(name, "double-multiply"))
	{
		listed = 1;
		check_stage(_framebuffer_blend_function_double_multiply, halo_pc_double_multiply);
	}
	else if (!strcmp(name, "other-blends"))
	{
		listed = 1;
		for (blend = 0; blend < NUMBER_OF_FRAMEBUFFER_BLEND_FUNCTIONS; blend++)
		{
			if (blend != _framebuffer_blend_function_multiply &&
				blend != _framebuffer_blend_function_component_min &&
				blend != _framebuffer_blend_function_double_multiply)
				check_stage(blend, NULL);
		}
	}
	else if (!strcmp(name, "unlisted"))
	{
		listed = 0;
		for (blend = 0; blend < NUMBER_OF_FRAMEBUFFER_BLEND_FUNCTIONS; blend++)
			check_stage(blend, NULL);
	}
	else if (!strcmp(name, "xbox"))
	{
		/* (the weights the Xbox's own stage has, as the notes say) */
		for (fade_index = 0; fade_index < 3; fade_index++)
		{
			for (i = 0; i <= 4; i++)
			{
				for (j = 0; j <= 4; j++)
				{
					double f = i/4.0, c = j/4.0;

					set_registers(fades[fade_index], f, c);
					CHECK(fabs(combined(XBOX_MULTIPLY(fades[fade_index])) - xbox_multiply(f, c)) < 1e-9,
						"Xbox multiply, f %g, c %g", f, c);
					CHECK(fabs(combined(XBOX_DOUBLE_MULTIPLY(fades[fade_index])) - xbox_double_multiply(f, c)) < 1e-9,
						"Xbox double multiply, f %g, c %g", f, c);
				}
			}
		}
	}
	else
		CHECK(0, "unknown case %s", name);
	return 0;
}
