/*
HEADHUNTER_HILL_MARKERS.C (test)

A missing skull or a missing sprite in one view falls back to the
crown. test_headhunter_hill_markers.py takes the name and arrow lookups
from headhunter.c and hud_nav_points.c.
*/

#include "harness.h"

#include <stdio.h>
#include <string.h>

#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#endif

enum { _game_mode_none, _game_mode_headhunter };

struct tag_block { long count; void *address; };
struct hud_waypoint_arrow { char name[32]; short sequence_indices[3]; };
struct hud_globals_definition
{
	struct { struct tag_block arrows; struct { long index; } arrow_bitmap; } waypoint;
};

struct bitmap_data { int index; };
typedef struct { real x0, y0, x1, y1; } real_rectangle2d;

static struct bitmap_data bitmaps[2];
static real_rectangle2d bounds[2];

/* as in hud_draw.c, an absent sequence leaves the bitmap untouched.
A sequence without sprites can return a bitmap without a clip. */
static void hud_retrieve_bitmap_and_bounding_rect(
	long bitmap_index,
	short sequence,
	short frame,
	struct bitmap_data const **bitmap,
	real_rectangle2d const **clip)
{
	if (sequence >= 0 && sequence < 2)
	{
		*bitmap = &bitmaps[sequence];
		*clip = &bounds[sequence];
	}
	else
	{
		if (sequence == 2)
			*bitmap = &bitmaps[1];
		*clip = NULL;
	}
}

#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&((type *)(block)->address)[index])

static struct hud_waypoint_arrow arrows[4];
static struct hud_globals_definition globals;
static struct hud_globals_definition *hud_globals;
static int mode;
static int errors;

static int game_modes_mode(void)
{
	return mode;
}

static void error(int level, char const *text)
{
	(void)level;
	(void)text;
	errors++;
}

#include "under_test.inc"

/* a HUD of the arrows named (NULL for no HUD globals), a mode */
static void world(char const *const *names, int count, int game_mode)
{
	int index;

	memset(arrows, 0, sizeof(arrows));
	for (index = 0; index < count; index++)
		snprintf(arrows[index].name, sizeof(arrows[index].name), "%s", names[index]);
	globals.waypoint.arrows.count = count;
	globals.waypoint.arrows.address = arrows;
	hud_globals = names ? &globals : NULL;
	mode = game_mode;
	errors = 0;
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	static char const *const stock[] = {"crown_blue", "flag_blue", "ball_blue", "target_blue"};
	static char const *const no_ball[] = {"crown_blue", "flag_blue", "target_blue"};

	CASE("skull")
	{
		world(stock, 4, _game_mode_headhunter);
		CHECK(!strcmp(headhunter_hill_nav_point(), "ball_blue"), "Headhunter's hills: %s", headhunter_hill_nav_point());
		CHECK(errors == 0, "errors %d", errors);
	}
	else CASE("king")
	{
		world(stock, 4, _game_mode_none);
		CHECK(!strcmp(headhunter_hill_nav_point(), "crown_blue"), "King's hills: %s", headhunter_hill_nav_point());
	}
	else CASE("no_skull")
	{
		world(no_ball, 3, _game_mode_headhunter);
		CHECK(!strcmp(headhunter_hill_nav_point(), "crown_blue"), "no ball_blue: %s", headhunter_hill_nav_point());
		CHECK(errors == 0, "the search said an error: %d", errors);
	}
	else CASE("no_hud")
	{
		world(NULL, 0, _game_mode_headhunter);
		CHECK(!strcmp(headhunter_hill_nav_point(), "crown_blue"), "no HUD: %s", headhunter_hill_nav_point());
		CHECK(errors == 0, "errors %d", errors);
	}
	else CASE("partial")
	{
		short missing, view;

		world(stock, 4, _game_mode_headhunter);
		for (missing = 0; missing < NUMBER_OF_WAYPOINT_TYPES; missing++)
		{
			for (view = 0; view < NUMBER_OF_WAYPOINT_TYPES; view++)
				arrows[2].sequence_indices[view] = view == missing ? NONE : 1;
			for (view = 0; view < NUMBER_OF_WAYPOINT_TYPES; view++)
			{
				struct bitmap_data const *bitmap = NULL;
				real_rectangle2d const *clip = NULL;
				short sprite = view == missing ? 0 : 1;
				struct hud_waypoint_arrow const *arrow = hud_nav_point_arrow(
					hud_nav_point_index(headhunter_hill_nav_point()), view, "crown_blue", &bitmap, &clip);

				CHECK(arrow == &arrows[view == missing ? 0 : 2], "wrong arrow for view %d, missing %d", view, missing);
				CHECK(bitmap == &bitmaps[sprite] && clip == &bounds[sprite], "wrong sprite for view %d", view);
			}
		}
	}
	else CASE("no_sprite")
	{
		struct bitmap_data const *bitmap = NULL;
		real_rectangle2d const *clip = NULL;

		world(stock, 4, _game_mode_headhunter);
		arrows[2].sequence_indices[_waypoint_on_screen] = 2;
		CHECK(!hud_nav_point_arrow(2, _waypoint_on_screen, NULL, &bitmap, &clip), "unrequested fallback");
		CHECK(hud_nav_point_arrow(2, _waypoint_on_screen, "crown_blue", &bitmap, &clip) == &arrows[0],
			"a bitmap without sprite bounds displaced the crown");
		arrows[0].sequence_indices[_waypoint_on_screen] = NONE;
		CHECK(!hud_nav_point_arrow(2, _waypoint_on_screen, "crown_blue", &bitmap, &clip), "neither sprite exists");
		CHECK(!hud_nav_point_arrow(2, _waypoint_on_screen, "missing", &bitmap, &clip) && !errors, "missing fallback");
	}
	else CASE("index")
	{
		world(stock, 4, _game_mode_none);
		CHECK(hud_nav_point_index("BALL_BLUE") == 2, "ball_blue at %d", hud_nav_point_index("BALL_BLUE"));
		CHECK(hud_nav_point_index("crown_blue") == 0, "crown_blue at %d", hud_nav_point_index("crown_blue"));
		CHECK(hud_nav_point_index("skull") == NONE && errors == 0, "missing: %d, errors %d",
		      hud_nav_point_index("skull"), errors);
	}
	else CASE("find")
	{
		world(stock, 4, _game_mode_none);
		CHECK(find_nav_point("target_blue") == 3 && errors == 0, "target_blue at %d, errors %d",
		      find_nav_point("target_blue"), errors);
		CHECK(find_nav_point("skull") == NONE && errors == 1, "missing: errors %d", errors);
	}
	else
	{
		fprintf(stderr, "unknown case %s\n", case_name);
		return 2;
	}
	return 0;
}
