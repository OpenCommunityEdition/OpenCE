/*
DRAW_DISTANCE.H

How far the camera draws (display.draw_distance, draw_distance.c).
*/

#ifndef DRAW_DISTANCE_H
#define DRAW_DISTANCE_H

/* the setting put in place as a map loads, before its scripts run (rasterizer_common.c's
rasterizer_initialize_for_new_map) */
void draw_distance_map_start(void);
/* the setting put in place when it has changed (main.c's set_window_camera_values, before the
window's camera takes it) */
void draw_distance_update(void);

#endif
