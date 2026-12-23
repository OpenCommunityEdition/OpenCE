/*
MAP_DOWNLOAD.H

The menu owns one transfer. Only its thread may accept a verified file,
after checking the CE header and recording the downloaded map.
*/

#ifndef MAP_DOWNLOAD_H
#define MAP_DOWNLOAD_H

#include "map_repository.h"

enum
{
	MAP_DOWNLOAD_IDLE,
	MAP_DOWNLOAD_RECEIVING,
	MAP_DOWNLOAD_CHECKING,
	MAP_DOWNLOAD_READY,
	MAP_DOWNLOAD_BUSY,
	MAP_DOWNLOAD_CONFLICT,
	MAP_DOWNLOAD_STORAGE,
	MAP_DOWNLOAD_NETWORK,
	MAP_DOWNLOAD_MISMATCH
};

struct map_download
{
	char temporary[256], destination[256];
	unsigned long received;
};

int map_download_start(struct map_catalog const *catalog, struct map_listing const *listing,
	char const *root, char const *folder);
int map_download_poll(struct map_download *download);
void map_download_cancel(void);
int map_download_install(void);

#endif
