/* Halo PC fades a transparent chicago shader drawn with framebuffer
multiply, component min or double multiply by other weights than the Xbox.
With f the fade (1 where the shader is wholly seen, falling to 0 as it fades
or is fogged) and r0 the colour of its maps:

	multiply, component min: (1 - f)*r0 + f, where the Xbox has r0*f + (1 - f)
	double multiply: f/2 + r0/2, where the Xbox has r0*f + (1 - f)/2

so on Halo PC a multiply layer shows only as it fades, and a double multiply
layer brightens what is behind it where it is wholly seen and darkens it as
it fades. Chimera draws the Xbox's weights except on the maps made around
Halo PC's (its map list, gearbox_chicago_multiply), which keep them here
too. fade is the combiner input of f, as the framebuffer blend function's
stage reads it. */

#include "cache_file_formats.h"
#include "custom_edition_cache.h"

static void custom_edition_chicago_fade(
	struct shader_transparent_chicago const *chicago,
	struct pixel_shader_definition *pixel_shader,
	short stage,
	unsigned long fade)
{
	if (!custom_edition_cache_relies_on(_custom_edition_behaviour_gearbox_chicago_multiply))
		return;

	switch (chicago->framebuffer_blend_function)
	{
		case _framebuffer_blend_function_multiply:
		case _framebuffer_blend_function_component_min:
			/* (1 - f)*r0 + f*1 */
			pixel_shader->rgb_inputs[stage] = ((fade^0x20)<<24)|0x000C0000|(fade<<8)|0x20;
			break;

		case _framebuffer_blend_function_double_multiply:
			/* f*(1/2) + r0*(1/2) */
			pixel_shader->rgb_inputs[stage] = (fade<<24)|0x00A00CA0;
			break;
	}

	return;
}
