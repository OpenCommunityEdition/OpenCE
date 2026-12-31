/*
RECOMP_EVENTS.H

The game sends numbers only. The native host owns the launcher's channel.
*/

#ifndef __RECOMP_EVENTS_H
#define __RECOMP_EVENTS_H

enum
{
	_recomp_save_loaded = -1,
	_recomp_casual = -2,
	_recomp_first_mission = 1,
	_recomp_solo_heroic = 11,
	_recomp_first_legendary = 21,
	_recomp_pair_finish = 41,
	_recomp_pair_heroic,
	_recomp_pair_mix,
	_recomp_solo_recover = 51,
	_recomp_solo_both,
	_recomp_solo_hold,
	_recomp_solo_clean
};

enum
{
	_recomp_failed = -1,
	_recomp_off,
	_recomp_active,
	_recomp_new_session
};

int recomp_events_start(void);
int recomp_events_frame(unsigned int milliseconds);
void recomp_events_send(int award, int milliseconds);
void recomp_events_stop(void);

#endif
