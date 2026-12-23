/*
MAP_CATALOG.C

FractumSeraph's map_torrents.txt, halo map torrents v1. The header
checksum is a label for the player. Only a whole-file digest identifies
a copy. The torrent and archive fields are never download instructions.
*/

#include "map_catalog.h"

#include <stdlib.h>
#include <string.h>

static int decimal(char const *text, unsigned long *value)
{
	unsigned long n = 0;

	while (*text)
	{
		unsigned long digit = (unsigned char)*text++ - '0';

		if (digit > 9 || n > (0xffffffffUL - digit) / 10)
			return 0;
		n = n * 10 + digit;
	}
	*value = n;
	return n != 0;
}

static int hex_string(char const *text, size_t length)
{
	return strlen(text) == length && strspn(text, "0123456789abcdefABCDEF") == length;
}

static int lower(int c)
{
	return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : (unsigned char)c;
}

int map_catalog_compare(char const *a, char const *b)
{
	while (*a && lower(*a) == lower(*b))
	{
		a++;
		b++;
	}
	return lower(*a) - lower(*b);
}

static int by_digest(void const *left, void const *right)
{
	struct map_listing const *a = left, *b = right;
	int order = strcmp(a->digest, b->digest);

	return order ? order : map_catalog_compare(a->filename, b->filename);
}

static int by_name(void const *left, void const *right)
{
	struct map_listing const *a = left, *b = right;
	int order = map_catalog_compare(a->filename, b->filename);

	return order ? order : strcmp(a->digest, b->digest);
}

/* Only printable UTF-8 can become a label. Reject overlong encodings,
surrogates and directional overrides before conversion to menu text. */
static int label_character(unsigned char const **next)
{
	unsigned char const *p = *next;
	unsigned long code = *p++;
	int n;

	if (code >= 128)
	{
		unsigned long minimum;

		if (code < 0xc2 || code > 0xf4)
			return 0;
		n = code >= 0xf0 ? 3 : code >= 0xe0 ? 2 : 1;
		minimum = n == 3 ? 0x10000 : n == 2 ? 0x800 : 0x80;
		code &= 0x3f >> n;
		while (n--)
		{
			if ((*p & 0xc0) != 0x80)
				return 0;
			code = (code << 6) | (*p++ & 0x3f);
		}
		if (code < minimum || (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff)
			return 0;
	}
	*next = p;
	return code >= 32 && (code < 127 || code >= 160) &&
		(code < 0x2028 || code > 0x202e) && (code < 0x2066 || code > 0x2069);
}

int map_label_valid(char const *text)
{
	unsigned char const *p = (unsigned char const *)text;

	while (*p)
		if (!label_character(&p))
			return 0;
	return 1;
}

/* Ignore unsupported names without losing other maps in the same revision.
Names which cannot travel through CE's file APIs may still be displayed. */
static int display_name(struct map_listing *map, char const *name)
{
	size_t length = strlen(name);

	if (length < 5 || length >= sizeof(map->filename) || map_catalog_compare(name + length - 4, ".map") ||
		*name == '.' || *name == ' ' || name[length - 5] == '.' || name[length - 5] == ' ' ||
		strpbrk(name, "\\/:*?\"<>|") || !map_catalog_compare(name, "bitmaps.map") || !map_catalog_compare(name, "loc.map") ||
		!map_catalog_compare(name, "sounds.map") || !map_catalog_compare(name, "ui.map"))
		return 0;
	if (!map_label_valid(name))
		return 0;
	strcpy(map->filename, name);
	return 1;
}

static void archive_field(struct map_listing *map, char const *field)
{
	unsigned long id;

	if (!strncmp(field, "halomaps:", 9) && decimal(field + 9, &id) && id <= 9999999 && !map->halomaps)
		map->halomaps = id;
	if (!strncmp(field, "halonet:", 8) && !map->halonet[0])
	{
		char const *zip = field + 8;
		size_t length = strlen(zip);

		if (length > 4 && length < sizeof(map->halonet) && !map_catalog_compare(zip + length - 4, ".zip") &&
			!strpbrk(zip, "/\\:") && map_label_valid(zip))
			strcpy(map->halonet, zip);
	}
}

static int parse_row(char *line, struct map_listing *map)
{
	char *fields[7], *archives = NULL;
	unsigned long piece;
	int i;

	for (i = 0; i < 7; i++)
	{
		char *end = strchr(line, '\t');

		if (!end && i < 6)
			return -1;
		fields[i] = line;
		if (end)
		{
			*end = 0;
			line = end + 1;
			if (i == 6)
				archives = line;
		}
	}
	if (!hex_string(fields[1], 8) || !decimal(fields[2], &map->bytes) ||
		map->bytes < 2048 || map->bytes > 0x7fffffffUL || !decimal(fields[3], &piece) ||
		(piece & (piece - 1)) || !hex_string(fields[4], 40) ||
		strncmp(fields[5], "blake2b:", 8) || !hex_string(fields[5] + 8, 64) ||
		strncmp(fields[6], "share:", 6) || !hex_string(fields[6] + 6, 64))
		return -1;
	if (!display_name(map, fields[0]))
		return 0;
	while (archives)
	{
		char *next = strchr(archives, '\t');

		if (next)
			*next++ = 0;
		archive_field(map, archives);
		archives = next;
	}
	strcpy(map->version, fields[1]);
	for (i = 0; i < 64; i++)
	{
		map->digest[i] = (char)lower(fields[5][8 + i]);
		map->share[i] = (char)lower(fields[6][6 + i]);
	}
	return 1;
}

struct map_catalog *map_catalog_parse(char const *text, unsigned long size)
{
	struct map_catalog *catalog;
	char const *end, *next;
	int lines = 0, count, i;
	char line[512];

	if (!text || !size || size > MAP_CATALOG_BYTES || text[size - 1] != '\n' || memchr(text, 0, size))
		return NULL;
	end = text + size;
	for (next = text; next < end; next++)
		if (*next == '\n' && ++lines > MAP_CATALOG_LIMIT + 64)
			return NULL;
	catalog = calloc(1, sizeof(*catalog) + lines * sizeof(*catalog->maps));
	if (!catalog)
		return NULL;
	for (i = 0; text < end; i++)
	{
		size_t length;
		int result;

		next = memchr(text, '\n', end - text);
		length = next - text;
		if (length && text[length - 1] == '\r')
			length--;
		if (!length || length >= sizeof(line))
			goto invalid;
		memcpy(line, text, length);
		line[length] = 0;
		text = next + 1;
		if (i == 0)
		{
			if (strcmp(line, "# halo map torrents v1"))
				goto invalid;
		}
		else if (i == 1)
		{
			if (strncmp(line, "# serial ", 9) || !decimal(line + 9, &catalog->serial))
				goto invalid;
		}
		else if (strncmp(line, "# ", 2))
		{
			result = parse_row(line, &catalog->maps[catalog->count]);
			if (result < 0 || (result && ++catalog->count > MAP_CATALOG_LIMIT))
				goto invalid;
		}
	}
	if (!catalog->count)
		goto invalid;

	/* A direct URL names one file. Detect collisions before dropping
	aliases, since one of those can also name a different version. */
	qsort(catalog->maps, catalog->count, sizeof(*catalog->maps), by_name);
	for (i = 0; i < catalog->count; i = count)
	{
		struct map_listing *first = &catalog->maps[i];
		int j;

		for (count = i + 1; count < catalog->count && !map_catalog_compare(first->filename, catalog->maps[count].filename); count++)
			;
		if (strcmp(first->digest, catalog->maps[count - 1].digest))
			for (j = i; j < count; j++)
				catalog->maps[j].shared_name = 1;
	}

	qsort(catalog->maps, catalog->count, sizeof(*catalog->maps), by_digest);
	count = 0;
	for (i = 0; i < catalog->count; i++)
	{
		struct map_listing *map = &catalog->maps[i];

		if (count && !strcmp(catalog->maps[count - 1].digest, map->digest))
		{
			struct map_listing *previous = &catalog->maps[count - 1];

			if (previous->bytes != map->bytes || strcmp(previous->share, map->share) ||
				map_catalog_compare(previous->version, map->version))
				goto invalid;
			if (!previous->halomaps)
				previous->halomaps = map->halomaps;
			if (!*previous->halonet)
				strcpy(previous->halonet, map->halonet);
			continue;
		}
		if (count != i)
			catalog->maps[count] = *map;
		count++;
	}
	catalog->count = count;
	qsort(catalog->maps, count, sizeof(*catalog->maps), by_name);
	return catalog;

invalid:
	free(catalog);
	return NULL;
}

int map_listing_matches(struct map_listing const *listing, unsigned long bytes, char const *digest)
{
	return listing && listing->bytes == bytes && *digest && !strcmp(listing->digest, digest);
}
