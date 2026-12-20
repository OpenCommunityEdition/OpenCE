#include "harness.h"
#include <stdint.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define ABS(a) MAX((a),-(a))
#define PIN(x,lo,hi) MIN(MAX(x,lo),hi)
typedef uint32_t pixel32;
typedef struct { real red, green, blue; } real_rgb_color;
struct shader { struct { short type; } base; };
struct tag_reference { long index; };
#include "look.inc"

static void check_arcs(void)
{
	static pixel32 sheet[SHIELD_ARC_SIZE][SHIELD_ARC_SIZE];
	static pixel32 previous[SHIELD_ARC_HEIGHT][SHIELD_ARC_WIDTH];
	int i, x, y, cores = 0, glow = 0, changed = 0, shared = 0;
	int total = SHIELD_ARC_WIDTH * SHIELD_ARC_HEIGHT * SHIELD_ARC_FRAMES;

	for (i = 0; i < SHIELD_ARC_FRAMES; i++)
	{
		int lit = 0, white = 0;
		memset(sheet, 0, sizeof(sheet));
		shield_arc_frame(&sheet[1][1], i);
		for (y = 0; y < SHIELD_ARC_SIZE; y++)
			for (x = 0; x < SHIELD_ARC_SIZE; x++)
				if (sheet[y][x])
				{
					pixel32 pixel = sheet[y][x];
					unsigned red = (pixel >> 16) & 255, green = (pixel >> 8) & 255, blue = pixel & 255;

					CHECK(x > 1 && x < SHIELD_ARC_WIDTH && y > 1 && y < SHIELD_ARC_HEIGHT,
						"frame %d bleeds into its neighbour", i);
					CHECK((pixel >> 24) == 255 && red >= green && green >= blue, "invalid spark color");
					lit++;
					if (blue > 150)
						white++;
					if (red > 64)
						glow++;
					if (i && previous[y][x])
						shared++;
					if (i && previous[y][x] != pixel)
						changed++;
				}
		CHECK(white && lit > 100 && lit < SHIELD_ARC_WIDTH * SHIELD_ARC_HEIGHT / 2,
			"frame %d missing core or halo", i);
		cores += white;
		for (y = 0; y < SHIELD_ARC_HEIGHT; y++)
			memcpy(previous[y], sheet[y], sizeof(previous[y]));
	}
	/* Across a cycle the bright cores occupy about 2.5% of the cell,
	   the brighter part of the glow about 9%. Leave room for tuning. */
	CHECK(cores > total / 60 && cores < total / 25, "white core coverage");
	CHECK(glow > total / 15 && glow < total / 8, "glow coverage");
	CHECK(shared > total / 12 && changed > total / 10, "arcs must move without jumping between frames");
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	CASE("arcs")
		check_arcs();
	else CASE("authored")
	{
		struct shield_plasma p = {
			.shader.base.type = 10, .intensity_exponent_source = 2, .intensity_exponent = 1.f,
			.offset_exponent_source = 2, .offset_amount = .03f, .offset_exponent = 2.f,
			.perpendicular_alpha = 1.f, .perpendicular_color = {1.f, .545098f, .243137f},
			.parallel_alpha = 1.f, .parallel_color = {.0666667f, .0666667f, 1.f},
			.primary_period = 2.2f, .primary_scale = 10.f, .primary_direction = {2.f, 0.f, -.3f},
			.secondary_period = 3.f, .secondary_scale = 6.f, .secondary_direction = {0.f, 2.f, .5f},
			.primary_map.index = 42, .secondary_map.index = 42
		};
		CHECK(shield_stock_plasma(&p), "stock rejected");
		p.intensity_exponent = .5f;
		CHECK(!shield_stock_plasma(&p), "custom intensity");
		p.intensity_exponent = 1.f;
		p.secondary_map.index++;
		CHECK(!shield_stock_plasma(&p), "custom noise");
		p.secondary_map.index--;
		p.parallel_color.green = .25f;
		CHECK(!shield_stock_plasma(&p), "custom color");
	}
	else CASE("recharge")
	{
		struct shield_recharge s = {0};
		CHECK(shield_recharge_fade(&s, 4, 0.f, .5f, TRUE) == 1.f, "recharging");
		CHECK(shield_recharge_fade(&s, 4, .1f, 1.f, FALSE) == 1.f, "starts retreat at full");
		CHECK(shield_recharge_fade(&s, 4, .35f, 1.f, FALSE) == .5f, "mid retreat");
		CHECK(!shield_recharge_fade(&s, 4, .61f, 1.f, FALSE), "retreat ended");
		shield_recharge_fade(&s, 4, 1.f, .5f, TRUE);
		CHECK(!shield_recharge_fade(&s, 5, 1.1f, 1.f, FALSE), "state carried to new unit");
		shield_recharge_fade(&s, 5, 2.f, .5f, TRUE);
		CHECK(!shield_recharge_fade(&s, 5, 0.f, 1.f, FALSE), "time moved backwards");
	}
	else
		return 2;
	return 0;
}
