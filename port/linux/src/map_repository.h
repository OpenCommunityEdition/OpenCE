/*
MAP_REPOSITORY.H

Only the Community Maps tab requests a catalogue. Closing it invalidates
pending replies without waiting for an HTTPS request to return.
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
	REPOSITORY_UNAVAILABLE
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
/* returns a new snapshot to be freed by the caller, or NULL for no change */
struct map_catalog *map_repository_take(int *state);

/* A direct link is only a candidate. Compare the received file against
the selected listing with map_listing_matches before accepting it. */
enum { MAP_REPOSITORY_URL_SIZE = 256 };
int map_repository_url(struct map_catalog const *catalog, struct map_listing const *listing,
	char url[MAP_REPOSITORY_URL_SIZE]);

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

/* One visible item at a time. The menu owns the returned pixels. */
int map_repository_request(struct map_listing const *listing, int details);
int map_repository_take_preview(struct map_preview *result);

#endif
