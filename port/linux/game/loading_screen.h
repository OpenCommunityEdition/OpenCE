/* synchronous loading-screen feedback shared across map load, MCC conversion,
and texture pre-upload. Never advances simulation or dispatches game network
messages; Present pumps platform window events and renders progress_bar. */
#ifndef HALO_LOADING_SCREEN_H
#define HALO_LOADING_SCREEN_H

/* note that game_precache_new_map just displayed the loading screen so the
following map load can keep it visible without a black gap */
void loading_screen_note_precached(void);

/* begin a loading screen span; when immediate is nonzero (or precache just
showed it), progress_bar starts right away, otherwise it stays hidden unless
loading work crosses a short defer threshold so fast warm loads do not flash */
int loading_screen_begin(int immediate);

/* advance progress within [0, 1] and present a frame if the frame interval has
elapsed; safe to call when inactive (no-op) */
void loading_screen_set_progress(float progress);
void loading_screen_pulse(void);

/* end the active loading screen span, presenting a final 1.0 frame if visible
and success is nonzero */
void loading_screen_end(int success);

int loading_screen_is_active(void);

#endif /* HALO_LOADING_SCREEN_H */
