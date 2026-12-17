/* headhunter.h: Headhunter, a mode of King of the Hill (port/linux/game/headhunter.c) */
#ifndef HALO_HEADHUNTER_H
#define HALO_HEADHUNTER_H

struct game_engine;

/* the game being played is Headhunter (game_modes_mode's) */
boolean headhunter_enabled(void);
/* King's engine with Headhunter's rules (game_modes_engine) */
struct game_engine *headhunter_engine_get(struct game_engine const *king);
/* a skull on the ground may be deleted (weapons.c's and objects.c's checks
that a game's objective is not) */
boolean headhunter_can_delete_skull(long object_index);
/* the hills' nav point (game_engine_king.c's markers): Headhunter's the
oddball's skull, ball_blue, where the map's HUD has it; King of the Hill's
crown, crown_blue, otherwise */
char const *headhunter_hill_nav_point(void);

/* ---- the rules, shared with the tests */

/* whether a death drops the dead player's own skull: a kill by an enemy
(not by themselves, a teammate or the map: those drop only the skulls
carried) */
boolean headhunter_own_skull(long killing_player_index, long dead_player_index, boolean friendly_fire);
/* the skulls a dead player drops: those they carried, and their own */
long headhunter_skulls_dropped(long carried, boolean own_skull);
/* the skull objects a drop is made of, and the skulls the first of them is
worth (each later one worth one less, at least) */
short headhunter_drop_objects(long skulls);
long headhunter_drop_object_value(long skulls, short object_count, short object);
/* (the host, King's moving hills, game_engine_king.c) the hills in play
moved to others: Headhunter's chat says so */
void headhunter_hills_moved(void);
/* the skulls each player carries, which the host sends with King's state
(game_engine_king.c), by absolute player index, and a player's as this
machine knows them (a client: the host's last) */
void headhunter_write_carried(byte *counts, long count);
void headhunter_read_carried(byte const *counts, long count);
long headhunter_player_skulls(long player_index);
/* a name over a head with the skulls carried after it, "Guven (4)" (none
carried: the name alone) */
void headhunter_name_with_skulls(long skulls, wchar_t *name, long size);
/* a delivery of this many skulls at once earns a Skullamanjaro */
boolean headhunter_skullamanjaro(long delivered);
/* the chat's lines: a player's skulls carried (said to them alone), a
delivery (team NONE in a free for all; score_to_win 0 for none) */
void headhunter_carried_text(long carried, char *text, long size);
void headhunter_delivery_text(char const *name, long delivered, long team_index, long score, long score_to_win,
	char *text, long size);
void headhunter_skullamanjaro_text(char const *name, long delivered, char *text, long size);

#endif
