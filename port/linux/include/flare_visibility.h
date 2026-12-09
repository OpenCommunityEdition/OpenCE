#ifndef FLARE_VISIBILITY_H
#define FLARE_VISIBILITY_H

/* Counts the depth-tested pixels in the widget's projected rectangle.
   A zero return requests the device's individual visibility query. */
int xgpu_submit_flare_visibility(short x0, short y0, short x1, short y1, float depth, unsigned long slot);
void xgpu_draw_flare_visibility(void);

#endif
