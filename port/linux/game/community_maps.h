/*
COMMUNITY_MAPS.H

The Community Maps tab owns one catalogue until Mods closes. The source
owns the strings for that time. Only the local CE list supplies a picture
index. A catalogue entry is display data, never a path or a download grant.
*/

#ifndef COMMUNITY_MAPS_H
#define COMMUNITY_MAPS_H

#include <stddef.h>

enum
{
	/* before matching, the signed list and both CE lists can all be full */
	COMMUNITY_MAP_LIMIT = 16384 + 8192 + 1024,
	COMMUNITY_SOURCE_LIMIT = 16,
	COMMUNITY_QUERY_LENGTH = 38
};

enum { COMMUNITY_ALL, COMMUNITY_MULTIPLAYER, COMMUNITY_CAMPAIGN };
enum { COMMUNITY_ANY, COMMUNITY_AVAILABLE, COMMUNITY_INSTALLED };
enum { COMMUNITY_FORMAT_ALL, COMMUNITY_CE, COMMUNITY_UNVERIFIED, COMMUNITY_UNSUPPORTED };
enum { COMMUNITY_FEATURED, COMMUNITY_NAME, COMMUNITY_SMALLEST };

struct community_source
{
	char const *id;
	wchar_t const *name;
};

struct community_map
{
	/* The source, its own identifier and version belong together. */
	short source;
	char const *id, *version;
	wchar_t const *name, *author, *description, *players;
	unsigned long bytes;
	short campaign, installed, picture;
	char folder[64], filename[64];
	short format, other_version;
	/* Local row plus one when this exact file is installed. */
	short linked;
	unsigned long sources;
	struct map_listing const *listing;
};

struct community_filter
{
	short category, source, show, sort, format;
	char query[COMMUNITY_QUERY_LENGTH + 1];
};

struct community_catalogue
{
	struct community_source sources[COMMUNITY_SOURCE_LIMIT + 1];
	short source_count;
	struct community_map *entries;
	struct community_map const **results;
	short capacity, count, matches, chosen;
};

int community_catalogue_create(struct community_catalogue *catalogue, long capacity);
void community_catalogue_free(struct community_catalogue *catalogue);
short community_source(struct community_catalogue *catalogue, char const *id, wchar_t const *name);
int community_add(struct community_catalogue *catalogue, struct community_map const *map);
void community_filter_apply(struct community_catalogue *catalogue, struct community_filter const *filter);
struct community_map const *community_selected(struct community_catalogue const *catalogue);
short community_first(struct community_catalogue const *catalogue, short rows);
void community_move(struct community_catalogue *catalogue, long delta, short rows, int page, int wrap);

#endif
