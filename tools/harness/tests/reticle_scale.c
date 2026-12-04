/* The reticle's size apart from the field of view (port/linux/game/view_fov.c,
display.reticle_scale) */
#include "harness.h"
#define MAXIMUM_LOCAL_PLAYERS 4

static double setting;
static unsigned long changes;

static double config_real(const char *name)
{
	(void)name;
	return setting;
}

static unsigned long config_changes(void)
{
	return changes;
}

#include "under_test.inc"

/* a setting changed, as "port setting save" writes it */
static void set_setting(double value)
{
	setting = value;
	changes++;
}

/* the scale the view's own projection recorded for every local player */
static void widened(real scale)
{
	short index;

	for (index = 0; index < MAXIMUM_LOCAL_PLAYERS; index++)
		reticle_scales[index] = scale;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	CASE("match")
	{
		set_setting(0.0);
		widened(0.62f);
		CHECK(render_reticle_scale(0) == 0.62f, "the view's own scale, as before");
		widened(0.0f);
		CHECK(render_reticle_scale(0) == 1.0f, "no view drawn yet, the stock reticle");
	}
	CASE("fixed")
	{
		set_setting(0.5);
		widened(0.62f);
		CHECK(render_reticle_scale(0) == 0.5f, "the setting's multiple, whatever the view's angle");
		widened(0.0f);
		CHECK(render_reticle_scale(0) == 0.5f, "and before the view is drawn");
		set_setting(2.0);
		widened(1.0f);
		CHECK(render_reticle_scale(0) == 2.0f, "at the stock view too");
	}
	CASE("range")
	{
		set_setting(0.24);
		widened(0.62f);
		CHECK(render_reticle_scale(0) == 0.62f, "below the range, the view's scale");
		set_setting(0.25);
		CHECK(render_reticle_scale(0) == 0.25f, "the smallest multiple");
		set_setting(4.0);
		CHECK(render_reticle_scale(0) == 4.0f, "the largest");
		set_setting(4.1);
		CHECK(render_reticle_scale(0) == 0.62f, "above it, the view's scale");
		set_setting(-1.0);
		CHECK(render_reticle_scale(0) == 0.62f, "a negative multiple, the view's scale");
		set_setting(100.0);
		CHECK(render_reticle_scale(0) == 0.62f, "no reticle filling the screen");
	}
	CASE("live")
	{
		set_setting(0.0);
		widened(0.62f);
		CHECK(render_reticle_scale(0) == 0.62f, "the view's scale");
		set_setting(1.5);
		CHECK(render_reticle_scale(0) == 1.5f, "the menu's change applies at once");
		set_setting(0.0);
		CHECK(render_reticle_scale(0) == 0.62f, "and back");
	}
	CASE("split")
	{
		set_setting(0.0);
		reticle_scales[0] = 0.8f;
		reticle_scales[1] = 0.5f;
		CHECK(render_reticle_scale(0) == 0.8f && render_reticle_scale(1) == 0.5f,
			"each view its own scale");
		set_setting(1.25);
		CHECK(render_reticle_scale(0) == 1.25f && render_reticle_scale(1) == 1.25f,
			"a size of its own, the same for every view");
	}
	CASE("ratio-kept")
	{
		set_setting(2.0);
		widened(0.62f);
		CHECK(render_reticle_scale(0) == 2.0f, "the reticle's size");
		CHECK(render_fov_reticle_scale(0) == 0.62f, "the view's own ratio stays the view's");
	}
	return 0;
}
