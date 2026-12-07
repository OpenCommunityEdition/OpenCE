/* Render-time emission from the common radiosity fields of a shader tag. */
#ifndef SHADER_EMISSION_H
#define SHADER_EMISSION_H

#include "shaders/shader_definitions.h"

static int shader_emission(const struct shader_radiosity_properties *r, real_rgb_color *emission)
{
	int i;
	if (!(r->power > 0.f && r->power <= REAL_MAX)) return FALSE;
	for (i = 0; i < 3; i++)
	{
		real channel = r->color_of_emitted_light.n[i];
		if (!(channel >= 0.f && channel <= REAL_MAX)) return FALSE;
		emission->n[i] = MIN(channel, 1.f) * r->power;
	}
	return emission->red > 0.f || emission->green > 0.f || emission->blue > 0.f;
}
#endif
