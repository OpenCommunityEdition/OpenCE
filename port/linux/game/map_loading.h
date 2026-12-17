/* The stock loading screen from the initial map copy or conversion through
   desktop shadow preparation. Only the initial load may open it. */
#ifndef MAP_LOADING_H
#define MAP_LOADING_H

int map_loading_begin(int skip_capture, int reserve_shadows);
float map_loading_conversion_fraction(float progress);
void map_loading_conversion(float progress);
void map_loading_cached_programs(long index, long count);
void map_loading_begin_shadows(void);
void map_loading_shadows(float progress);
int map_loading_frame_due(void);
void map_loading_pulse(void);
int map_loading_active(void);
int map_loading_advance_sweep(float *position);
void map_loading_end(int success);

#endif
