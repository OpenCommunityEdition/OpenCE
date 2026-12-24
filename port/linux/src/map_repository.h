/*
MAP_REPOSITORY.H

The Community Maps tab, a lobby source prompt or the visible menu owns the catalogue.
Closing it invalidates pending replies without waiting for HTTPS.
*/

#ifndef MAP_REPOSITORY_H
#define MAP_REPOSITORY_H

#include "map_catalog.h"

enum
{
	REPOSITORY_OFFLINE,
	REPOSITORY_LOADING,
	REPOSITORY_REFRESHING,
	REPOSITORY_LIVE,
	REPOSITORY_CACHED,
	REPOSITORY_UNAVAILABLE,
	REPOSITORY_UNSAVED
};

struct map_provider
{
	char const *id;
	wchar_t const *name;
	char const *url, *cache;
};

extern struct map_provider const map_repository_provider;
extern struct map_provider const map_metadata_sources[2];
void map_repository_open(int online);
void map_repository_close(void);
/* menu previews yield to Community Maps or a join prompt, even while images are pending */
void map_repository_open_previews(int online);
int map_repository_previews_active(void);
/* returns a new snapshot to be freed by the caller, or NULL for no change */
struct map_catalog *map_repository_take(int *state);

/* In transfer order. An empty URL skips that source. */
enum { MAP_DIRECT, MAP_HALONET_PRIMARY, MAP_HALONET_MIRROR_2, MAP_HALONET_MIRROR_1, MAP_DOWNLOAD_SOURCES };
/* Leave room for a percent escape for every byte of the ZIP name. */
enum { MAP_REPOSITORY_URL_SIZE = 320 };
struct map_urls
{
	char url[MAP_DOWNLOAD_SOURCES][MAP_REPOSITORY_URL_SIZE];
};

/* Whether this version has a distinct source on this platform. A
download still requires a signed listing in the current catalogue. */
int map_repository_has_source(struct map_listing const *listing);
int map_repository_urls(struct map_catalog const *catalog, struct map_listing const *listing, struct map_urls *urls);

/* Workers read the entire file, stopping early when their owner closes. */
void map_repository_file_digest(char const *path, unsigned long left, char result[65],
	int (*active)(unsigned long), unsigned long generation);

/* Poll one local file at a time. Returns zero while busy, one on
completion (empty digest if the file could not be read). */
int map_repository_digest(char const *path, unsigned long bytes, char digest[65]);

struct map_preview
{
	char digest[65], description[320];
	unsigned long width, height;
	unsigned char *rgba;
	int details;
};

/* An installed map's receipt can supply a digest without opening the catalogue.
The caller owns the returned RGBA pixels. */
unsigned char *map_repository_cached_picture(char const *digest, unsigned long *width, unsigned long *height);

/* One visible item at a time. The menu owns the returned pixels. */
int map_repository_request(struct map_listing const *listing, int details);
int map_repository_take_preview(struct map_preview *result);

#endif
