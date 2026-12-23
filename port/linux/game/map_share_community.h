/*
MAP_SHARE_COMMUNITY.H

A choice of sources for the map in a Custom Edition host's offer.
The network update owns the transfer. Menu events only record a choice.
*/

#ifndef MAP_SHARE_COMMUNITY_H
#define MAP_SHARE_COMMUNITY_H

#include "../src/map_download.h"

enum
{
	COMMUNITY_JOIN_WAIT,
	COMMUNITY_JOIN_HOST,
	COMMUNITY_JOIN_CANCEL,
	COMMUNITY_JOIN_DOWNLOAD,
	COMMUNITY_JOIN_INSTALLED
};

struct community_join_view
{
	char filename[64];
	unsigned long bytes;
	boolean resources, available;
	int transfer;
	struct map_download progress;
	wchar_t const *problem;
};

struct community_join_view const *map_share_community_view(void);
void map_share_community_action(short action);
void map_share_community_closed(void);
void map_share_community_end(void);
short map_share_community_update(char const *name, unsigned long bytes, byte const *hash,
	boolean resources, long owner, unsigned long *received);

#endif
