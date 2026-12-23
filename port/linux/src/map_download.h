/*
MAP_DOWNLOAD.H

The browser and join prompt share one transfer. Only the game thread
can accept a verified file after checking the CE header and recording it.
*/

#ifndef MAP_DOWNLOAD_H
#define MAP_DOWNLOAD_H

#include "map_repository.h"

enum { MAP_RANGE_BYTES = 2 * 1024 * 1024 };

enum
{
	MAP_DOWNLOAD_IDLE,
	MAP_DOWNLOAD_RECEIVING,
	MAP_DOWNLOAD_EXTRACTING,
	MAP_DOWNLOAD_CHECKING,
	MAP_DOWNLOAD_READY,
	MAP_DOWNLOAD_BUSY,
	MAP_DOWNLOAD_CONFLICT,
	MAP_DOWNLOAD_STORAGE,
	MAP_DOWNLOAD_NETWORK,
	MAP_DOWNLOAD_ARCHIVE,
	MAP_DOWNLOAD_MISMATCH,
	MAP_DOWNLOAD_VERIFIED
};

struct map_download
{
	char temporary[256], destination[256];
	int source;
	unsigned long received;
};

void map_download_recover(char const *root);
int map_download_start(struct map_catalog const *catalog, struct map_listing const *listing,
	char const *root, char const *folder);
int map_download_poll(struct map_download *download);
void map_download_cancel(void);
enum { MAP_INSTALLED = 1, MAP_INSTALLED_WITHOUT_RECORD };
int map_download_install(void);

/* Artwork only. This reads a receipt without selecting the file for removal. */
int map_download_picture_digest(char const *path, unsigned long bytes, char digest[65]);

/* Manage selects a local CE file. Only after explicit confirmation does
a worker reread it. Removal stays on the menu thread and can be cancelled
until verification completes. */
int map_download_managed(char const *root, char const *folder, char const *filename, unsigned long bytes);
int map_download_verify(void);
int map_download_remove(void);

#endif
