/*
MAP_ARCHIVE.C

HaloNet's ZIPs. Read the directory first, then request only the
selected member. No name from the archive ever becomes a path.
The download worker still verifies the whole map against the signed list.
*/

#ifndef HALO_WEB

#include "map_archive.h"
#include "map_download.h"
#include "master_list.h"
#include "zlib_prefixed.h"
#include <stdlib.h>
#include <string.h>

enum { DIRECTORY_LIMIT = 128 * 1024, ENTRY_LIMIT = 256, OUTPUT_BYTES = 65536 };

struct map_member
{
	unsigned long offset, compressed, bytes, crc;
	unsigned int flags, method, length;
	unsigned char name[256];
};

static unsigned int zip_word(unsigned char const *p)
{
	return p[0] | (unsigned int)p[1] << 8;
}

static unsigned long zip_long(unsigned char const *p)
{
	return zip_word(p) | (unsigned long)zip_word(p + 2) << 16;
}

/* Some archives spell the map differently from the signed listing.
Accept one regular, flat .map of the signed size. Ignore unrelated files. */
static int find_member(unsigned char const *tail, unsigned long size, unsigned long length,
	unsigned long bytes, struct map_member *member, unsigned long *directory)
{
	unsigned char const *end, *p;
	unsigned int count, i;

	if (length < 22)
		return 0;
	end = tail + length - 22;
	while (zip_long(end) != 0x06054b50 || zip_word(end + 20) != tail + length - end - 22)
	{
		if (end == tail)
			return 0;
		end--;
	}
	count = zip_word(end + 10);
	*directory = zip_long(end + 16);
	if (zip_long(end + 4) || !count || count > ENTRY_LIMIT || zip_word(end + 8) != count ||
		zip_long(end + 12) > (unsigned long)(end - tail) ||
		*directory != size - length + (end - tail) - zip_long(end + 12))
		return 0;
	p = end - zip_long(end + 12);
	for (i = 0; i < count; i++)
	{
		unsigned int name, extra, comment;
		unsigned char const *s;
		unsigned long attributes;

		if (end - p < 46 || zip_long(p) != 0x02014b50 || zip_word(p + 34))
			return 0;
		name = zip_word(p + 28);
		extra = zip_word(p + 30);
		comment = zip_word(p + 32);
		if (name + extra + comment > (unsigned long)(end - p - 46))
			return 0;
		s = p + 46;
		if (name > 4 && zip_long(p + 24) == bytes && s[name - 4] == '.' &&
			(s[name - 3] | 32) == 'm' && (s[name - 2] | 32) == 'a' && (s[name - 1] | 32) == 'p')
		{
			attributes = zip_long(p + 38);
			if (member->length || name > sizeof(member->name) || *s == '.' || memchr(s, 0, name) ||
				memchr(s, '/', name) || memchr(s, '\\', name) || memchr(s, ':', name) ||
				(attributes & 0x10) || ((attributes >> 28) && (attributes >> 28) != 8))
				return 0;
			member->flags = zip_word(p + 8);
			member->method = zip_word(p + 10);
			member->crc = zip_long(p + 16);
			member->compressed = zip_long(p + 20);
			member->bytes = bytes;
			member->offset = zip_long(p + 42);
			member->length = name;
			memcpy(member->name, s, name);
		}
		p = s + name + extra + comment;
	}
	/* Classic ZIP, no encryption or trailing data descriptors. Deflate
	bits 1 and 2 describe compression effort. Bit 11 marks UTF-8 names. */
	return p == end && member->length && member->offset < *directory &&
		30 + member->length <= *directory - member->offset && member->compressed &&
		member->compressed <= bytes + 1024 * 1024 &&
		((member->method == 0 && !(member->flags & ~0x800) && member->compressed == bytes) ||
		(member->method == 8 && !(member->flags & ~0x806)));
}

static int local_header(unsigned char const *p, struct map_member *member, unsigned long directory)
{
	unsigned long start = member->offset + 30 + member->length + zip_word(p + 28);

	if (zip_long(p) != 0x04034b50 || zip_word(p + 6) != member->flags || zip_word(p + 8) != member->method ||
		zip_long(p + 14) != member->crc || zip_long(p + 18) != member->compressed ||
		zip_long(p + 22) != member->bytes || zip_word(p + 26) != member->length ||
		memcmp(p + 30, member->name, member->length) || start > directory || member->compressed > directory - start)
		return 0;
	member->offset = start;
	return 1;
}

static int extract_member(FILE *file, char const *url, unsigned long size,
	struct map_member const *member, map_archive_progress progress)
{
	unsigned long received = 0, written = 0, crc = 0;
	int state = MAP_DOWNLOAD_ARCHIVE, result = Z_OK;
	unsigned char *output = malloc(OUTPUT_BYTES);
	z_stream stream = { 0 };

	if (!output)
		return MAP_DOWNLOAD_STORAGE;
	if (member->method && inflateInit2(&stream, -MAX_WBITS) != Z_OK)
	{
		free(output);
		return MAP_DOWNLOAD_STORAGE;
	}
	while (received < member->compressed)
	{
		unsigned long left = member->compressed - received;
		unsigned int amount = left < MAP_RANGE_BYTES ? left : MAP_RANGE_BYTES;
		char *body;

		if (!progress(MAP_DOWNLOAD_RECEIVING, written))
		{
			state = MAP_DOWNLOAD_IDLE;
			break;
		}
		if (!platform_https_range(url, member->offset + received, amount, &body, &size))
		{
			state = MAP_DOWNLOAD_NETWORK;
			break;
		}
		received += amount;
		stream.next_in = (unsigned char *)body;
		stream.avail_in = amount;
		do
		{
			unsigned int count;
			unsigned char const *data = output;

			/* Report map bytes throughout. Only switch to extraction
			once the last range has arrived. */
			if (!progress(received == member->compressed ? MAP_DOWNLOAD_EXTRACTING : MAP_DOWNLOAD_RECEIVING, written))
			{
				state = MAP_DOWNLOAD_IDLE;
				break;
			}
			if (member->method)
			{
				stream.next_out = output;
				stream.avail_out = OUTPUT_BYTES;
				result = inflate(&stream, Z_NO_FLUSH);
				if (result != Z_OK && result != Z_STREAM_END)
				{
					if (result == Z_MEM_ERROR)
						state = MAP_DOWNLOAD_STORAGE;
					break;
				}
				count = OUTPUT_BYTES - stream.avail_out;
			}
			else
			{
				data = stream.next_in;
				count = stream.avail_in < OUTPUT_BYTES ? stream.avail_in : OUTPUT_BYTES;
				stream.next_in += count;
				stream.avail_in -= count;
			}
			if (count > member->bytes - written)
			{
				result = Z_DATA_ERROR;
				break;
			}
			if (fwrite(data, 1, count, file) != count)
			{
				state = MAP_DOWNLOAD_STORAGE;
				break;
			}
			crc = crc32(crc, data, count);
			written += count;
		}
		while (result == Z_OK && (stream.avail_in ||
			(member->method && !stream.avail_out && received == member->compressed)));
		free(body);
		if (state != MAP_DOWNLOAD_ARCHIVE || result != Z_OK)
			break;
	}
	if (member->method)
		inflateEnd(&stream);
	free(output);
	if (state == MAP_DOWNLOAD_ARCHIVE && received == member->compressed && !stream.avail_in &&
		(!member->method || result == Z_STREAM_END) && written == member->bytes && crc == member->crc)
		return MAP_DOWNLOAD_CHECKING;
	return state;
}

int map_archive_receive(FILE *file, char const *url, unsigned long bytes, map_archive_progress progress)
{
	struct map_member member = { 0 };
	unsigned long size = 0, length, directory;
	char *data;
	int valid;

	/* Establish the exact length before trusting any offset in the ZIP.
	The directory and end record must fit together in the bounded tail. */
	if (!progress(MAP_DOWNLOAD_RECEIVING, 0))
		return MAP_DOWNLOAD_IDLE;
	if (!platform_https_range(url, 0, 30, &data, &size))
		return MAP_DOWNLOAD_NETWORK;
	valid = !memcmp(data, "PK\003\004", 4) && size <= 1024 * 1024 * 1024UL;
	free(data);
	if (!valid)
		return MAP_DOWNLOAD_ARCHIVE;
	length = size < DIRECTORY_LIMIT ? size : DIRECTORY_LIMIT;
	if (!progress(MAP_DOWNLOAD_RECEIVING, 0))
		return MAP_DOWNLOAD_IDLE;
	if (!platform_https_range(url, size - length, length, &data, &size))
		return MAP_DOWNLOAD_NETWORK;
	valid = find_member((unsigned char const *)data, size, length, bytes, &member, &directory);
	free(data);
	if (!valid)
		return MAP_DOWNLOAD_ARCHIVE;
	if (!progress(MAP_DOWNLOAD_RECEIVING, 0))
		return MAP_DOWNLOAD_IDLE;
	if (!platform_https_range(url, member.offset, 30 + member.length, &data, &size))
		return MAP_DOWNLOAD_NETWORK;
	valid = local_header((unsigned char const *)data, &member, directory);
	free(data);
	if (!valid)
		return MAP_DOWNLOAD_ARCHIVE;
	return extract_member(file, url, size, &member, progress);
}

#endif
