/*
DISCORD_PRESENCE.H
*/

#ifndef __DISCORD_PRESENCE_H
#define __DISCORD_PRESENCE_H

/* Start the level's timer again after Restart Level. */
void discord_presence_level_restarted(void);

/* tells Discord what is being played (port/linux/src/p2p_discord.c), about
once a second: called each frame, with whether the main menu's scenario is
loaded */
void discord_presence_update(
	boolean main_menu);

#endif
