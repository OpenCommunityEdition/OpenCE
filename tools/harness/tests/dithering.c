#include "harness.h"
#include "steps.inc"
#include <math.h>
/* display.dithering: the presentation shader's own arithmetic (xgpu_post.c),
over a window's worth of pixels */

static float steps = WINDOW_STEPS;
#define fract(value) ((float)((value) - floor(value)))
#include "dithered.inc"

/* a value as the GL_RGBA16 back buffer holds it */
static float held(double value) { return (float)(floor(value * 65535.0 + 0.5) / 65535.0); }

int main(int argc, char **argv)
{
	const char *name = argc > 1 ? argv[1] : "";
	int step, x, y, sixteenth;

	if (!strcmp(name, "exact"))
	{
		/* (the HUD, text, black and white: no grain) */
		for (step = 0; step <= (int)steps; step++)
		{
			for (y = 0; y < 48; y++)
			{
				for (x = 0; x < 64; x++)
				{
					float shown = dithered(held(step / (double)steps), x + 3800.5f, y + 2100.5f) * steps;

					CHECK(fabs(shown - step) < 0.01, "step %d shown as %f", step, shown);
				}
			}
		}
	}
	else if (!strcmp(name, "between"))
	{
		for (sixteenth = 1; sixteenth < 16; sixteenth++)
		{
			double value = 20.0 + sixteenth / 16.0, sum = 0.0;

			for (y = 0; y < 64; y++)
			{
				for (x = 0; x < 64; x++)
				{
					float shown = dithered(held(value / steps), x + 0.5f, y + 0.5f) * steps;

					CHECK(fabs(shown - 20.0) < 0.01 || fabs(shown - 21.0) < 0.01, "%f shown as %f", value, shown);
					sum += shown;
				}
			}
			CHECK(fabs(sum / 4096.0 - value) < 0.05, "%f has a mean of %f", value, sum / 4096.0);
		}
	}
	else
		CHECK(0, "unknown case %s", name);
	return 0;
}
