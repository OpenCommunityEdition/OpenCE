/*
MAP_CATALOG.H

Repository listings are untrusted display data. Neither a digest in a
listing nor a file name authorises a transfer or names a local path.
*/

#ifndef MAP_CATALOG_H
#define MAP_CATALOG_H

#include <stddef.h>

enum { MAP_CATALOG_BYTES = 4 * 1024 * 1024, MAP_CATALOG_LIMIT = 16384 };

enum { MAP_ARCHIVE, MAP_HALONET };
enum { MAP_UNKNOWN, MAP_MULTIPLAYER, MAP_SOLO };
enum { MAP_IMAGE_NAME = 128, MAP_CATALOG_FILENAME_SIZE = 64 };

struct map_listing
{
	char filename[MAP_CATALOG_FILENAME_SIZE], version[9], digest[65], share[65];
	unsigned long bytes;
	/* Only a signed archive reference can attribute a listing to a source.
	A filename match can suggest a ZIP to try, never a local path. */
	unsigned long halomaps;
	char halonet[96], display[80], creator[64], image[MAP_IMAGE_NAME];
	char zip_hint[64];
	short category, archived, in_halonet, shared_name, hint_matches;
	wchar_t title[96], author[66];
};

struct map_catalog
{
	unsigned long serial;
	int count, supplements, authenticated;
	struct map_listing maps[];
};

struct map_catalog *map_catalog_parse(char const *text, unsigned long size);

/* A file is identified by its complete contents, including after a rename. */
int map_listing_matches(struct map_listing const *listing, unsigned long bytes, char const *digest);

int map_image_name(char const *name);
/* Return the length of the usable page to cache, or zero on failure. */
unsigned long map_catalog_supplement(struct map_catalog *catalog, char const *text, unsigned long size, int source);
int map_archive_description(char const *text, unsigned long size, unsigned long id, char *out, size_t capacity);
int map_label_valid(char const *text);
int map_catalog_compare(char const *a, char const *b);

#endif
