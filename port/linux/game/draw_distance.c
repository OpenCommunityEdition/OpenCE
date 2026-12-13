/*
DRAW_DISTANCE.C

How far the camera draws (display.draw_distance): the camera's far clip
distance, rasterizer_globals.far_clip_distance, in world units (one is ten
feet). The game's own is 1024 (rasterizer.c's rasterizer_global_defaults).
The camera's far plane cuts off the level, objects and effects beyond it,
and where no sky is in view the level's portals beyond it are not followed
(structure_visibility.c); a map's fog that turns opaque nearer still ends
the view there (render.c).

The console's and a map's scripts' rasterizer_far_clip_distance set the same
value. The setting is put in place as each map loads, before the map's
scripts run, and when it is changed; a value the console or a script set
lasts until then.
*/

#include "cseries.h"
#include "draw_distance.h"
#include "rasterizer/rasterizer.h"

long config_integer(const char *name);
unsigned long config_changes(void);

/* the setting's range, in world units (the menu's High, 4096, the farthest) */
#define DRAW_DISTANCE_MINIMUM 256
#define DRAW_DISTANCE_MAXIMUM 4096

static boolean draw_distance_read;
static unsigned long draw_distance_read_at;
/* the setting's value last put in place */
static long draw_distance_applied;

static long draw_distance_setting(void)
{
	long distance = config_integer("display.draw_distance");

	return PIN(distance, DRAW_DISTANCE_MINIMUM, DRAW_DISTANCE_MAXIMUM);
}

static void draw_distance_apply(long distance)
{
	draw_distance_applied = distance;
	rasterizer_globals.far_clip_distance = (real)distance;
}

void draw_distance_map_start(void)
{
	draw_distance_read = TRUE;
	draw_distance_read_at = config_changes();
	draw_distance_apply(draw_distance_setting());
}

void draw_distance_update(void)
{
	long distance;

	if (draw_distance_read && draw_distance_read_at == config_changes())
		return;
	distance = draw_distance_setting();
	draw_distance_read_at = config_changes();
	/* (another setting changed: the console's or a script's value kept) */
	if (draw_distance_read && distance == draw_distance_applied)
		return;
	draw_distance_read = TRUE;
	draw_distance_apply(distance);
}
