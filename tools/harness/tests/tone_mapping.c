#include "harness.h"
#include <math.h>
/* display.hdr's "neutral" curve: the tone mapping shader's own arithmetic
(xgpu_post.c) */

#undef min
#undef max
#define min(a, b) ((float)((a) < (b) ? (a) : (b)))
#define max(a, b) ((float)((a) > (b) ? (a) : (b)))
#include "curve.inc"

int main(int argc, char **argv)
{
	static const float peaks[] = { 1.0f, 3.08f, 12.5f };
	const char *name = argc > 1 ? argv[1] : "";
	int index;

	if (!strcmp(name, "usable"))
	{
		volatile float zero = 0.0f;
		float infinite = 1.0f / zero, none = infinite - infinite;

		CHECK(usable(none) == 0.0f, "not a number gives %f", usable(none));
		CHECK(usable(infinite) == 65504.0f, "infinity gives %f", usable(infinite));
		CHECK(usable(-infinite) == 0.0f, "minus infinity gives %f", usable(-infinite));
		CHECK(usable(-0.25f) == 0.0f, "a negative gives %f", usable(-0.25f));
		CHECK(usable(0.5f) == 0.5f && usable(7.0f) == 7.0f, "light itself changed");
	}
	else if (!strcmp(name, "rolled"))
	{
		for (index = 0; index < 3; index++)
		{
			float peak = peaks[index], knee = KNEE * peak, last = knee, value;

			CHECK(fabs(neutral_rolled(knee, peak) - knee) < 1e-4 * peak, "a step at the knee");
			for (value = knee; value < 1000.0f * peak; value *= 1.01f)
			{
				float rolled = neutral_rolled(value, peak);

				CHECK(rolled >= last - 1e-4f * peak, "%f darker than what is dimmer than it", value);
				CHECK(rolled <= peak && rolled <= value * 1.0001f, "%f shown as %f of %f", value, rolled, peak);
				last = rolled;
			}
			CHECK(last == peak, "the brightest light stops at %f of %f", last, peak);
		}
	}
	else if (!strcmp(name, "fade"))
	{
		for (index = 0; index < 3; index++)
		{
			float peak = peaks[index], hot = 4.0f * peak, blinding = 100.0f * peak;

			CHECK(fabs(neutral_fade(KNEE * peak, KNEE * peak, peak)) < 1e-6, "colour lost at the knee");
			CHECK(neutral_fade(hot, neutral_rolled(hot, peak), peak) > 0.2f, "a fire's heart keeps one flat colour");
			CHECK(neutral_fade(blinding, neutral_rolled(blinding, peak), peak) > 0.9f, "the brightest light is not white");
			CHECK(neutral_fade(blinding, peak, peak) <= 1.0f, "more than white");
		}
	}
	else
		CHECK(0, "unknown case %s", name);
	return 0;
}
