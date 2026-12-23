/*
MAP_CATALOG.H

Repository listings are untrusted display data. Neither a digest in a
listing nor a file name authorises a transfer or names a local path.
*/

#ifndef MAP_CATALOG_H
#define MAP_CATALOG_H

#include <stddef.h>

enum { MAP_CATALOG_BYTES = 4 * 1024 * 1024, MAP_CATALOG_LIMIT = 16384 };

struct map_listing
{
	char filename[64], version[9], digest[65], share[65];
	unsigned long bytes;
	wchar_t title[80];
};

struct map_catalog
{
	unsigned long serial;
	int count;
	struct map_listing maps[];
};

struct map_catalog *map_catalog_parse(char const *text, unsigned long size);

#endif
