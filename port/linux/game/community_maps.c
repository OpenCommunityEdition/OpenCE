/*
COMMUNITY_MAPS.C

The catalogue stays in source order. Only the pointers in the result
list move when the player filters or sorts it.
*/

#include "community_maps.h"

#include <stdlib.h>
#include <string.h>

void community_catalogue_free(struct community_catalogue *catalogue)
{
	free(catalogue->entries);
	free(catalogue->results);
	memset(catalogue, 0, sizeof(*catalogue));
}

int community_catalogue_create(struct community_catalogue *catalogue, long capacity)
{
	community_catalogue_free(catalogue);
	if (capacity < 0 || capacity > COMMUNITY_MAP_LIMIT)
		return 0;
	if (capacity)
	{
		catalogue->entries = calloc(capacity, sizeof(*catalogue->entries));
		catalogue->results = malloc(capacity * sizeof(*catalogue->results));
		if (!catalogue->entries || !catalogue->results)
		{
			community_catalogue_free(catalogue);
			return 0;
		}
	}
	catalogue->capacity = (short)capacity;
	catalogue->sources[0].name = L"All sources";
	return 1;
}

short community_source(struct community_catalogue *catalogue, char const *id, wchar_t const *name)
{
	short i;

	if (!id || !*id || !name || !*name)
		return 0;
	for (i = 1; i <= catalogue->source_count; i++)
		if (!strcmp(id, catalogue->sources[i].id))
			return i;
	if (catalogue->source_count == COMMUNITY_SOURCE_LIMIT)
		return 0;
	catalogue->source_count++;
	catalogue->sources[i].id = id;
	catalogue->sources[i].name = name;
	return i;
}

int community_add(struct community_catalogue *catalogue, struct community_map const *map)
{
	struct community_map *entry;

	if (catalogue->count >= catalogue->capacity || map->source < 1 || map->source > catalogue->source_count ||
		!map->id || !*map->id || !map->name || (!map->installed && (!map->version || !*map->version)))
		return 0;
	entry = &catalogue->entries[catalogue->count++];
	*entry = *map;
	if (!entry->description)
		entry->description = L"";
	entry->folder[sizeof(entry->folder) - 1] = 0;
	if (!entry->installed)
	{
		entry->picture = -1;
		entry->folder[0] = 0;
	}
	return 1;
}

struct community_map const *community_selected(struct community_catalogue const *catalogue)
{
	if (catalogue->chosen < 0 || catalogue->chosen >= catalogue->matches)
		return NULL;
	return catalogue->results[catalogue->chosen];
}

static int lower(int c)
{
	return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c;
}

static int contains(wchar_t const *text, char const *query)
{
	if (!*query)
		return 1;
	while (text && *text)
	{
		short i = 0;

		while (query[i] && lower(text[i]) == lower((unsigned char)query[i]))
			i++;
		if (!query[i])
			return 1;
		text++;
	}
	return 0;
}

static int filename_contains(char const *filename, char const *query)
{
	while (*filename)
	{
		int i = 0;

		while (query[i] && lower((unsigned char)filename[i]) == lower((unsigned char)query[i]))
			i++;
		if (!query[i])
			return 1;
		filename++;
	}
	return 0;
}

static int by_name(void const *left, void const *right)
{
	struct community_map const *a = *(struct community_map const *const *)left;
	struct community_map const *b = *(struct community_map const *const *)right;
	wchar_t const *x = a->name, *y = b->name;

	while (*x && lower(*x) == lower(*y))
	{
		x++;
		y++;
	}
	if (lower(*x) != lower(*y))
		return lower(*x) - lower(*y);
	return (int)(a - b);
}

static int by_size(void const *left, void const *right)
{
	struct community_map const *a = *(struct community_map const *const *)left;
	struct community_map const *b = *(struct community_map const *const *)right;

	/* (unknown sizes come after the smallest known files) */
	if (a->bytes == b->bytes)
		return by_name(left, right);
	return a->bytes && (!b->bytes || a->bytes < b->bytes) ? -1 : 1;
}

static int matches(struct community_map const *entry, struct community_filter const *filter)
{
	/* Keep unusable listings out of every view. An exact local match
	can still supply the format and open Manage for that copy. */
	if (entry->format == COMMUNITY_UNSUPPORTED)
		return 0;
	if ((filter->source && entry->source != filter->source &&
		(filter->source < 1 || filter->source > COMMUNITY_SOURCE_LIMIT || !(entry->sources & (1UL << filter->source)))) ||
		(filter->format && filter->format != entry->format) ||
		(filter->category && filter->category != entry->campaign + 1) ||
		(filter->show && filter->show != (entry->installed ? COMMUNITY_INSTALLED : COMMUNITY_AVAILABLE)))
		return 0;
	return contains(entry->name, filter->query) || contains(entry->author, filter->query) ||
		filename_contains(entry->filename, filter->query);
}

void community_filter_apply(struct community_catalogue *catalogue, struct community_filter const *filter)
{
	struct community_map const *selected = community_selected(catalogue);
	short i;

	catalogue->matches = 0;
	for (i = 0; i < catalogue->count; i++)
	{
		struct community_map const *entry = &catalogue->entries[i];

		if (!matches(entry, filter))
			continue;
		/* A renamed local file and its published name are both searchable. */
		if (entry->linked > 0 && entry->linked <= i && matches(&catalogue->entries[entry->linked - 1], filter))
			continue;
		catalogue->results[catalogue->matches++] = entry;
	}
	if (catalogue->matches > 1 && filter->sort != COMMUNITY_FEATURED)
		qsort(catalogue->results, catalogue->matches, sizeof(*catalogue->results),
			filter->sort == COMMUNITY_NAME ? by_name : by_size);
	/* (keep the exact record, even when another source lists the same name) */
	catalogue->chosen = 0;
	for (i = 0; i < catalogue->matches; i++)
		if (catalogue->results[i] == selected)
			catalogue->chosen = i;
}

short community_first(struct community_catalogue const *catalogue, short rows)
{
	short first = catalogue->chosen / rows * rows;

	if (rows == 3 && first + rows > catalogue->matches)
		first = catalogue->matches > rows ? catalogue->matches - rows : 0;
	return first;
}

void community_move(struct community_catalogue *catalogue, long delta, short rows, int page, int wrap)
{
	long next = catalogue->chosen + delta;
	short count = catalogue->matches;

	if (!count)
		return;
	if (page)
		next = (catalogue->chosen / rows + delta) * rows;
	if (next < 0)
		next = !wrap ? 0 : page ? (count - 1) / rows * rows : count - 1;
	if (next >= count)
		next = wrap ? 0 : count - 1;
	catalogue->chosen = (short)next;
}
