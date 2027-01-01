/*
RECOMP_ACHIEVEMENTS.H

Local campaign observations for RecompLauncher.
*/

#ifndef __RECOMP_ACHIEVEMENTS_H
#define __RECOMP_ACHIEVEMENTS_H

#ifdef HALO_WEB
#define recomp_start() ((void)0)
#define recomp_stop() ((void)0)
#define recomp_frame() ((void)0)
#define recomp_map_loaded(tags, offset, size, length) ((void)0)
#define recomp_map_unloaded() ((void)0)
#define recomp_map_modified() ((void)0)
#define recomp_begin() ((void)0)
#define recomp_abandon() ((void)0)
#define recomp_tick() ((void)0)
#define recomp_skip(skipping) ((void)0)
#define recomp_loaded(profile) ((void)0)
#define recomp_intervention() ((void)0)
#define recomp_player_died(player) ((void)0)
#define recomp_in_hand(player, grenade, slot) ((void)0)
#define recomp_grenade(player, grenade) ((void)0)
#define recomp_game_won() ((void)0)
#define recomp_finish(level) ((void)0)
#else
void recomp_start(void);
void recomp_stop(void);
void recomp_frame(void);
void recomp_map_loaded(void const *tags, long offset, long size, long length);
void recomp_map_unloaded(void);
void recomp_map_modified(void);
void recomp_begin(void);
void recomp_abandon(void);
void recomp_tick(void);
void recomp_skip(boolean skipping);
void recomp_loaded(boolean profile);
void recomp_intervention(void);
void recomp_player_died(long player);
void recomp_in_hand(long player, long grenade, short slot);
void recomp_grenade(long player, long grenade);
void recomp_game_won(void);
void recomp_finish(short level);
#endif

#endif
