/*
MAP_METADATA.C

The two lists describe archives, not individual .map files. Only follow
references supplied by the digest index for attribution. Read each
listing as text, never as markup to render or links to visit.
*/

#include "map_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int unescape(char const *start, char const *end, char *out, size_t capacity)
{
	static char const *const entities[] = { "&amp;", "&lt;", "&gt;", "&quot;", "&#x27;", "&#39;", "&nbsp;" };
	static char const plain[] = "&<>\"'' ";
	size_t used = 0;

	while (start < end && used + 1 < capacity)
	{
		char c = *start++;

		if (c == '<')
			return 0;
		if (c == '&')
		{
			int i;

			for (i = 0; i < 7; i++)
			{
				size_t n = strlen(entities[i]);

				if ((size_t)(end - start + 1) >= n && !memcmp(start - 1, entities[i], n))
				{
					c = plain[i];
					start += n - 1;
					break;
				}
			}
		}
		if (c == '\n' || c == '\r' || c == '\t')
			c = ' ';
		if (c != ' ' || (used && out[used - 1] != ' '))
			out[used++] = c;
	}
	if (!capacity)
		return 0;
	out[used] = 0;
	return used && map_label_valid(out);
}

static int hex_digit(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return -1;
}

/* A single encoded basename beneath the known image directory. */
int map_image_name(char const *name)
{
	size_t length = strlen(name), i;
	char extension[4];

	if (length < 5 || length >= MAP_IMAGE_NAME || *name == '.' || name[length - 4] != '.')
		return 0;
	for (i = 0; i < length; i++)
	{
		char c = name[i];

		if (c == '%')
		{
			int a, b;

			if (i + 2 >= length || (a = hex_digit(name[i + 1])) < 0 || (b = hex_digit(name[i + 2])) < 0)
				return 0;
			c = (char)(a * 16 + b);
			if (!c || !strchr(" ()[]!-", c))
				return 0;
			i += 2;
		}
		else if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
			!(c >= '0' && c <= '9') && !strchr("._-", c))
			return 0;
	}
	for (i = 0; i < 3; i++)
		extension[i] = name[length - 3 + i] | 32;
	extension[3] = 0;
	return !strcmp(extension, "jpg") || !strcmp(extension, "png");
}

static int by_id(void const *a, void const *b)
{
	unsigned long x = (*(struct map_listing *const *)a)->halomaps;
	unsigned long y = (*(struct map_listing *const *)b)->halomaps;

	return x < y ? -1 : x > y;
}

static char const *zip_name(struct map_listing const *map)
{
	return *map->halonet ? map->halonet : map->zip_hint;
}

static int by_zip(void const *a, void const *b)
{
	return map_catalog_compare(zip_name(*(struct map_listing *const *)a), zip_name(*(struct map_listing *const *)b));
}

static int section(char const *line)
{
	if (strstr(line, ">Halo CE Maps <") || strstr(line, ">Multiplayer Maps w/ AI <") ||
		strstr(line, ">Modified Multiplayer Maps <"))
		return MAP_MULTIPLAYER;
	if (strstr(line, ">Lumoria Campaign <") || strstr(line, ">Modified Single Player Maps <") ||
		strstr(line, ">CMT Single Player Maps <") || strstr(line, ">Custom Single Player Maps <"))
		return MAP_SOLO;
	return MAP_UNKNOWN;
}

static void category(struct map_listing *map, int value)
{
	if (value && map->category && map->category != value)
		map->category = MAP_UNKNOWN;
	else if (value)
		map->category = (short)value;
}

static int archive_card(struct map_listing **rows, int count, char *line, int kind)
{
	char *link = strstr(line, "<a href=\"html/"), *image, *end, *name, *author;
	char anchor[80];
	struct map_listing key = { 0 }, *wanted = &key, **found, *map;

	if (!link)
		return 0;
	link += strlen("<a href=\"html/");
	end = link;
	while (*end >= '0' && *end <= '9' && end - link < 7)
		key.halomaps = key.halomaps * 10 + *end++ - '0';
	if (!key.halomaps || strncmp(end, ".html\"><img ", 12))
		return 0;
	found = bsearch(&wanted, rows, count, sizeof(*rows), by_id);
	if (!found || (found > rows && !by_id(found - 1, found)) ||
		(found + 1 < rows + count && !by_id(found, found + 1)))
		return 0;
	map = *found;
	snprintf(anchor, sizeof(anchor), "<a href=\"html/%lu.html\"><b>", key.halomaps);
	name = strstr(end, anchor);
	if (!name || map->archived)
		return 0;
	image = strstr(end, "src=\"img/lg/");
	name += strlen(anchor);
	end = strstr(name, "</b></a>");
	if (!end || !unescape(name, end, map->display, sizeof(map->display)))
	{
		map->display[0] = 0;
		return 0;
	}
	map->archived = 1;
	category(map, kind);
	author = strstr(end, "<div class=\"muted\">");
	if (author)
	{
		author += strlen("<div class=\"muted\">");
		end = strstr(author, " &middot;");
		if (end && !unescape(author, end, map->creator, sizeof(map->creator)))
			map->creator[0] = 0;
	}
	if (image && image < name)
	{
		image += strlen("src=\"img/lg/");
		end = strchr(image, '"');
		if (end && end < name)
		{
			*end = 0;
			if (map_image_name(image))
				strcpy(map->image, image);
		}
	}
	return 1;
}

static int halonet_row(struct map_listing **rows, int count, int references, char const *line)
{
	struct map_listing key = { 0 }, *wanted = &key, **found;
	char const *p = line + strlen("<tr><td><a href=\"/maps/");
	char const *type;
	size_t n = 0;
	int kind;

	while (*p && *p != '"' && n + 1 < sizeof(key.halonet))
	{
		if (*p == '%')
		{
			int a = hex_digit(p[1]), b;

			if (a < 0 || (b = hex_digit(p[2])) < 0 || !(a || b))
				return 0;
			key.halonet[n++] = (char)(a * 16 + b);
			p += 3;
		}
		else
			key.halonet[n++] = *p++;
	}
	key.halonet[n] = 0;
	if (*p != '"' || !n || !(type = strstr(p, "</a></td><td>CE</td><td>")))
		return 0;
	type += strlen("</a></td><td>CE</td><td>");
	kind = !strncmp(type, "Multiplayer</td>", 16) ? MAP_MULTIPLAYER :
		!strncmp(type, "Campaign</td>", 13) ? MAP_SOLO : MAP_UNKNOWN;
	/* A filename guess must never compete with a signed reference. */
	found = bsearch(&wanted, rows, references, sizeof(*rows), by_zip);
	if (found)
		count = references;
	else
	{
		rows += references;
		count -= references;
		found = bsearch(&wanted, rows, count, sizeof(*rows), by_zip);
	}
	if (!kind || !found || (*found)->in_halonet || (found > rows && !by_zip(found - 1, found)) ||
		(found + 1 < rows + count && !by_zip(found, found + 1)))
		return 0;
	/* A unique CE filename is a download hint only. Preserve the
	server's spelling for case-sensitive HTTPS paths. */
	if (!*(*found)->halonet)
	{
		if (n >= sizeof((*found)->zip_hint))
			return 0;
		if (!(*found)->hint_matches)
		{
			strcpy((*found)->zip_hint, key.halonet);
			(*found)->hint_matches = 1;
		}
		else
			(*found)->hint_matches = 2;
		return 1;
	}
	if (strcmp((*found)->halonet, key.halonet))
		return 0;
	(*found)->in_halonet = 1;
	category(*found, kind);
	return 1;
}

static char const *after(char const *text, char const *end, char const *pattern)
{
	size_t n = strlen(pattern);

	while (text && (size_t)(end - text) >= n)
	{
		text = memchr(text, *pattern, (size_t)(end - text) - n + 1);
		if (!text)
			break;
		if (!memcmp(text, pattern, n))
			return text + n;
		text++;
	}
	return NULL;
}

unsigned long map_catalog_supplement(struct map_catalog *catalog, char const *text, unsigned long size, int source)
{
	struct map_listing **rows;
	int i, count = 0, references = 0, kind = MAP_UNKNOWN, matched = 0;
	char line[2048];
	char const *start = text, *first, *end;

	if (!size || size > MAP_CATALOG_BYTES || memchr(text, 0, size) ||
		(source != MAP_ARCHIVE && source != MAP_HALONET))
		return 0;
	/* A partial page can still have valid rows. Require its closing
	marker before changing any listings. Ignore scripts after the table. */
	first = after(text, text + size, source == MAP_ARCHIVE ? "<div class=\"card\"" : "<tr><td><a href=\"/maps/");
	end = after(first, text + size, source == MAP_ARCHIVE ? "</html>" : "</table>");
	if (!end)
		return 0;
	rows = malloc(catalog->count * sizeof(*rows));
	if (!rows)
		return 0;
	for (i = 0; i < catalog->count; i++)
	{
		struct map_listing *map = &catalog->maps[i];

		if (source == MAP_HALONET && catalog->authenticated && !*map->halonet && !map->shared_name)
		{
			size_t length = strlen(map->filename);

			if (length < 5 || length >= sizeof(map->zip_hint))
				continue;
			memcpy(map->zip_hint, map->filename, length - 4);
			strcpy(map->zip_hint + length - 4, ".zip");
			map->hint_matches = 0;
		}
		if (source == MAP_ARCHIVE ? map->halomaps != 0 : *map->halonet != 0)
			rows[count++] = map;
	}
	qsort(rows, count, sizeof(*rows), source == MAP_ARCHIVE ? by_id : by_zip);
	if (source == MAP_HALONET)
	{
		references = count;
		for (i = 0; i < catalog->count; i++)
		{
			struct map_listing *map = &catalog->maps[i];

			if (!*map->halonet && *map->zip_hint)
				rows[count++] = map;
		}
		qsort(rows + references, count - references, sizeof(*rows), by_zip);
	}
	while (text < end && count)
	{
		char const *next = memchr(text, '\n', end - text);
		size_t length = (next ? next : end) - text;

		if (length < sizeof(line))
		{
			memcpy(line, text, length);
			line[length] = 0;
			if (source == MAP_ARCHIVE)
			{
				if (!strncmp(line, "<h2 ", 4))
					kind = section(line);
				else if (!strncmp(line, "<div class=\"card\"", 17))
					matched += archive_card(rows, count, line, kind);
			}
			else if (!strncmp(line, "<tr><td><a href=\"/maps/", strlen("<tr><td><a href=\"/maps/")))
				matched += halonet_row(rows, count, references, line);
		}
		text = next ? next + 1 : end;
	}
	if (source == MAP_HALONET)
		for (i = 0; i < count; i++)
			if (rows[i]->hint_matches != 1)
				rows[i]->zip_hint[0] = 0;
	free(rows);
	if (matched)
		catalog->supplements |= 1 << source;
	return matched ? (unsigned long)(end - start) : 0;
}

int map_archive_description(char const *text, unsigned long size, unsigned long id, char *out, size_t capacity)
{
	char saved[64];
	char const *start, *end;

	if (!capacity)
		return 0;
	*out = 0;
	if (!id || !size || size > 128 * 1024 || memchr(text, 0, size))
		return 0;
	snprintf(saved, sizeof(saved), "href=\"../saved/%lu.html\"", id);
	start = after(text, text + size, saved);
	start = after(start, text + size, "<h2>Description</h2><p>");
	end = after(start, text + size, "</p>");
	if (end && unescape(start, end - 4, out, capacity))
		return 1;
	*out = 0;
	return 0;
}
