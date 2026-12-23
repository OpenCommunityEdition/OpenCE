/*
MAP_JPEG.C

The archive's and local mods' baseline 8-bit JPEG previews (ITU-T T.81, annexes B, C
and F). Accept only one complete interleaved scan in frame order. Other
formats and progressive scans keep the menu's missing-picture artwork.
*/

#include "map_jpeg.h"
#include <stdlib.h>
#include <string.h>

struct codes
{
	int first[17], count[17], offset[17];
	unsigned char symbols[256];
};

struct component
{
	int id, x, y, table, dc, ac, previous;
	unsigned char samples[16 * 16];
};

struct jpeg
{
	unsigned char const *next, *end;
	unsigned int bits;
	int remaining, width, height, count, side;
	unsigned char quant[4][64];
	struct codes huffman[2][4];
	struct component channels[3];
};

static int word(unsigned char const *p)
{
	return p[0] * 256 + p[1];
}

static int tables(struct jpeg *image, unsigned char const *p, int length, int quant)
{
	while (length > 0)
	{
		int id = *p++, i;

		length--;
		if (quant)
		{
			if (id >= 4 || length < 64 || memchr(p, 0, 64))
				return 0;
			memcpy(image->quant[id], p, 64);
			p += 64;
			length -= 64;
		}
		else
		{
			struct codes *table;
			int first = 0, total = 0;

			if ((id & ~0x13) || length < 16)
				return 0;
			table = &image->huffman[id >> 4][id & 3];
			for (i = 1; i <= 16; i++)
			{
				int count = *p++;

				table->first[i] = first;
				table->count[i] = count;
				table->offset[i] = total;
				total += count;
				if (first + count >= (1 << i))
					return 0;
				first = 2 * (first + count);
			}
			length -= 16;
			if (!total || total > 256 || total > length)
				return 0;
			memcpy(table->symbols, p, total);
			p += total;
			length -= total;
		}
	}
	return 1;
}

static int frame(struct jpeg *image, unsigned char const *p, int length)
{
	int i;

	if (image->count || length < 6 || p[0] != 8 || (p[5] != 1 && p[5] != 3) || length != 6 + 3 * p[5])
		return 0;
	image->height = word(p + 1);
	image->width = word(p + 3);
	image->count = p[5];
	if (!image->width || !image->height || image->width > image->side || image->height > image->side)
		return 0;
	for (i = 0, p += 6; i < image->count; i++, p += 3)
	{
		struct component *channel = &image->channels[i];
		int maximum = i == 0 && image->count == 3 ? 2 : 1;

		channel->id = p[0];
		channel->x = p[1] >> 4;
		channel->y = p[1] & 15;
		channel->table = p[2];
		if ((image->count == 3 && channel->id != i + 1) || !channel->x || channel->x > maximum ||
			!channel->y || channel->y > maximum || channel->table >= 4)
			return 0;
	}
	return 1;
}

static int scan(struct jpeg *image, unsigned char const *p, int length)
{
	int i;

	if (!image->count || length != 4 + 2 * image->count || *p++ != image->count)
		return 0;
	for (i = 0; i < image->count; i++, p += 2)
	{
		struct component *channel = &image->channels[i];

		if (p[0] != channel->id || (p[1] & ~0x33) || !image->quant[channel->table][0])
			return 0;
		channel->dc = p[1] >> 4;
		channel->ac = p[1] & 3;
	}
	return !p[0] && p[1] == 63 && !p[2];
}

static int header(struct jpeg *image)
{
	while (image->end - image->next >= 4)
	{
		unsigned char const *p = image->next;
		int type = p[1], length = word(p + 2);

		if (*p != 255 || length < 2 || length > image->end - p - 2)
			return 0;
		image->next += length + 2;
		p += 4;
		length -= 2;
		if (type == 0xda)
			return scan(image, p, length);
		if (type == 0xc0)
		{
			if (!frame(image, p, length))
				return 0;
		}
		else if (type == 0xdb || type == 0xc4)
		{
			if (!tables(image, p, length, type == 0xdb))
				return 0;
		}
		else if (type != 0xfe && (type < 0xe0 || type > 0xef))
			return 0;
	}
	return 0;
}

static int bits(struct jpeg *image, int count)
{
	while (image->remaining < count)
	{
		unsigned int next;

		if (image->next == image->end)
			return -1;
		next = *image->next++;
		if (next == 255 && (image->next == image->end || *image->next++))
			return -1;
		image->bits = (image->bits << 8) | next;
		image->remaining += 8;
	}
	image->remaining -= count;
	return (image->bits >> image->remaining) & ((1U << count) - 1);
}

static int symbol(struct jpeg *image, struct codes const *table)
{
	int code = 0, i;

	for (i = 1; i <= 16; i++)
	{
		int bit = bits(image, 1), index;

		if (bit < 0)
			return -1;
		code = 2 * code + bit;
		index = code - table->first[i];
		if (index >= 0 && index < table->count[i])
			return table->symbols[table->offset[i] + index];
	}
	return -1;
}

static int sample(int value)
{
	return value < 0 ? 0 : value > 255 ? 255 : value;
}

/* Two one-dimensional inverse transforms. Each coefficient of the
orthonormal cosine basis is rounded at scale 256. Bound dequantised
coefficients before the first pass so both sums fit a signed int. */
static void inverse(int const *coefficients, unsigned char *pixels, int stride)
{
	static short const basis[8][8] =
	{
		{ 91, 126, 118, 106, 91, 71, 49, 25 },
		{ 91, 106, 49, -25, -91, -126, -118, -71 },
		{ 91, 71, -49, -126, -91, 25, 118, 106 },
		{ 91, 25, -118, -71, 91, 106, -49, -126 },
		{ 91, -25, -118, 71, 91, -106, -49, 126 },
		{ 91, -71, -49, 126, -91, -25, 118, -106 },
		{ 91, -106, 49, 25, -91, 126, -118, 71 },
		{ 91, -126, 118, -106, 91, -71, 49, -25 }
	};
	int temp[64], x, y, k;

	for (y = 0; y < 8; y++)
		for (x = 0; x < 8; x++)
		{
			int sum = 0;

			for (k = 0; k < 8; k++)
				sum += basis[x][k] * coefficients[y * 8 + k];
			temp[y * 8 + x] = sum / 16;
		}
	for (y = 0; y < 8; y++)
		for (x = 0; x < 8; x++)
		{
			int sum = 0;

			for (k = 0; k < 8; k++)
				sum += basis[y][k] * temp[k * 8 + x];
			pixels[y * stride + x] = (unsigned char)sample((sum + 128 * 4096 + 2048) / 4096);
		}
}

static int block(struct jpeg *image, struct component *channel, unsigned char *pixels)
{
	static unsigned char const order[64] =
	{
		0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,
		12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
		35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
		58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63
	};
	int coefficients[64] = { 0 }, i = 0;

	while (i < 64)
	{
		int code = symbol(image, i ? &image->huffman[1][channel->ac] : &image->huffman[0][channel->dc]);
		int count, value;

		if (code < 0 || (!i && code > 11))
			return 0;
		if (i && !code)
			break;
		count = code & 15;
		if (i && (count > 10 || (!count && code != 0xf0)))
			return 0;
		i += code >> 4;
		if (i >= 64 || (value = bits(image, count)) < 0)
			return 0;
		if (count && value < (1 << (count - 1)))
			value -= (1 << count) - 1;
		if (!i)
		{
			value += channel->previous;
			channel->previous = value;
		}
		value *= image->quant[channel->table][i];
		if (value < -4096 || value > 4096)
			return 0;
		coefficients[order[i++]] = value;
	}
	inverse(coefficients, pixels, channel->x * 8);
	return 1;
}

static int pixels(struct jpeg *image, unsigned char *rgba)
{
	int x, y, row, col, i;
	int sx = image->channels[0].x, sy = image->channels[0].y;

	for (row = 0; row < image->height; row += sy * 8)
		for (col = 0; col < image->width; col += sx * 8)
		{
			for (i = 0; i < image->count; i++)
			{
				struct component *c = &image->channels[i];

				for (y = 0; y < c->y; y++)
					for (x = 0; x < c->x; x++)
						if (!block(image, c, c->samples + y * c->x * 64 + x * 8))
							return 0;
			}
			for (y = 0; y < sy * 8 && row + y < image->height; y++)
				for (x = 0; x < sx * 8 && col + x < image->width; x++)
				{
					unsigned char *pixel = rgba + 4 * ((row + y) * image->width + col + x);
					int luma = image->channels[0].samples[y * sx * 8 + x];
					int chroma = y / sy * 8 + x / sx;
					int cb = image->count == 1 ? 0 : image->channels[1].samples[chroma] - 128;
					int cr = image->count == 1 ? 0 : image->channels[2].samples[chroma] - 128;

					pixel[0] = (unsigned char)sample(luma + 359 * cr / 256);
					pixel[1] = (unsigned char)sample(luma - (88 * cb + 183 * cr) / 256);
					pixel[2] = (unsigned char)sample(luma + 454 * cb / 256);
					pixel[3] = 255;
				}
		}
	return image->end - image->next == 2 && word(image->next) == 0xffd9;
}

unsigned char *jpeg_decode_rgba(unsigned char const *data, unsigned long size,
	unsigned long maximum, int side, unsigned long *width, unsigned long *height)
{
	struct jpeg image = { 0 };
	unsigned char *rgba;

	if (!data || size < 4 || size > maximum || side < 1 || side > 2048 || word(data) != 0xffd8)
		return NULL;
	image.side = side;
	image.next = data + 2;
	image.end = data + size;
	if (!header(&image))
		return NULL;
	rgba = malloc(image.width * image.height * 4);
	if (!rgba || !pixels(&image, rgba))
	{
		free(rgba);
		return NULL;
	}
	*width = image.width;
	*height = image.height;
	return rgba;
}

unsigned char *map_jpeg_decode(unsigned char const *data, unsigned long size, unsigned long *width, unsigned long *height)
{
	return jpeg_decode_rgba(data, size, MAP_JPEG_BYTES, MAP_JPEG_SIDE, width, height);
}
