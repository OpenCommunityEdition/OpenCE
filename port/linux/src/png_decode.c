/*
PNG_DECODE.C

Shared 8-bit indexed, RGB and RGBA non-interlaced PNG decoder for hud_hires.c and
mcc_preview_image.c. Validates chunk CRCs, ordering and exact zlib stream
consumption using port/third_party/zlib, then unfilters rows into RGBA bytes.
*/

#include "png_decode.h"
#include "zlib_prefixed.h"

#include <stdlib.h>
#include <string.h>

static unsigned long png_decode_be32(const unsigned char *p)
{
	return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) |
		((unsigned long)p[2] << 8) | p[3];
}

static unsigned char png_decode_paeth(unsigned char left, unsigned char up, unsigned char up_left)
{
	int estimate = (int)left + up - up_left;
	int to_left = abs(estimate - left), to_up = abs(estimate - up), to_up_left = abs(estimate - up_left);

	if (to_left <= to_up && to_left <= to_up_left)
		return left;
	return to_up <= to_up_left ? up : up_left;
}

int png_decode_ihdr(const unsigned char *data, unsigned long size,
	unsigned long *width_out, unsigned long *height_out,
	unsigned long *channels_out, unsigned long *decoded_bytes_out)
{
	unsigned long width, height, channels, filtered_size, rgba_size;

	if (!data || size < 33 || memcmp(data, "\x89PNG\r\n\x1a\n", 8) ||
		png_decode_be32(data + 8) != 13 || memcmp(data + 12, "IHDR", 4) ||
		crc32(0, data + 12, 17) != png_decode_be32(data + 29))
		return 0;
	width = png_decode_be32(data + 16);
	height = png_decode_be32(data + 20);
	if (!width || !height || width > 16384 || height > 16384 ||
		data[24] != 8 || (data[25] != 2 && data[25] != 3 && data[25] != 6) || data[26] || data[27] || data[28])
		return 0;
	/* (width, height <= 16384 bounds filtered_size + rgba_size to 0x80004000, < 4 GiB) */
	channels = data[25] == 3 ? 1UL : data[25] == 2 ? 3UL : 4UL;
	filtered_size = (width * channels + 1) * height;
	rgba_size = width * height * 4;
	if (width_out)
		*width_out = width;
	if (height_out)
		*height_out = height;
	if (channels_out)
		*channels_out = channels;
	if (decoded_bytes_out)
		*decoded_bytes_out = filtered_size + rgba_size;
	return 1;
}

unsigned char *png_decode_rgba(const unsigned char *data, unsigned long size,
	unsigned long max_file_size, unsigned long max_dimension, unsigned long max_decoded_bytes,
	unsigned long *width_out, unsigned long *height_out)
{
	unsigned long at = 33, width = 0, height = 0, channels = 0, decoded_bytes = 0;
	unsigned long stride, filtered_size, rgba_size, compressed_size = 0;
	unsigned long idat_start = 0, idat_count = 0, row, x;
	int state = 1, ended = 0;
	unsigned long colors = 0, alphas = 0;
	const unsigned char *palette = NULL, *transparency = NULL;
	const unsigned char *compressed_data = NULL, *single_idat = NULL;
	unsigned char *compressed = NULL, *filtered = NULL, *pixels = NULL;
	uLongf output;
	uLong input;

	if (!data || !width_out || !height_out || (max_file_size && size > max_file_size) ||
		!max_dimension || max_dimension > 16384)
		return NULL;
	if (!png_decode_ihdr(data, size, &width, &height, &channels, &decoded_bytes) ||
		width > max_dimension || height > max_dimension ||
		(max_decoded_bytes && decoded_bytes > max_decoded_bytes))
		return NULL;
	stride = width * channels;
	filtered_size = (stride + 1) * height;
	rgba_size = width * height * 4;
	while (at <= size - 12)
	{
		unsigned long length = png_decode_be32(data + at), k;
		const unsigned char *kind = data + at + 4, *body = data + at + 8;

		if (length > 0x7FFFFFFFUL || length > size - at - 12 ||
			crc32(0, kind, (uInt)(length + 4)) != png_decode_be32(body + length))
			return NULL;
		for (k = 0; k < 4; k++)
			if (!((kind[k] >= 'A' && kind[k] <= 'Z') || (kind[k] >= 'a' && kind[k] <= 'z')))
				return NULL;
		if (kind[2] & 32)
			return NULL;
		if (!memcmp(kind, "IDAT", 4))
		{
			if (state > 2 || (channels == 1 && !palette))
				return NULL;
			if (!idat_count)
			{
				idat_start = at;
				single_idat = body;
			}
			idat_count++;
			compressed_size += length;
			state = 2;
		}
		else if (!memcmp(kind, "IEND", 4))
		{
			if (length || state < 2 || !compressed_size || at + 12 != size)
				return NULL;
			ended = 1;
			break;
		}
		else
		{
			if (!memcmp(kind, "PLTE", 4))
			{
				if (state != 1 || palette || !length || length > 768 || length % 3)
					return NULL;
				palette = body;
				colors = length / 3;
			}
			else if (!memcmp(kind, "tRNS", 4))
			{
				if (state != 1 || channels != 1 || transparency || !length || length > colors)
					return NULL;
				transparency = body;
				alphas = length;
			}
			else if (!(kind[0] & 32))
				return NULL;
			if (state == 2)
				state = 3;
		}
		at += length + 12;
	}
	if (!ended)
		return NULL;
	if (idat_count == 1)
		compressed_data = single_idat;
	else
	{
		unsigned long offset = 0, i;

		compressed = malloc(compressed_size);
		if (!compressed)
			return NULL;
		for (at = idat_start, i = 0; i < idat_count; i++)
		{
			unsigned long length = png_decode_be32(data + at);

			if (length)
			{
				memcpy(compressed + offset, data + at + 8, length);
				offset += length;
			}
			at += length + 12;
		}
		compressed_data = compressed;
	}
	filtered = malloc(filtered_size);
	pixels = filtered ? malloc(rgba_size) : NULL;
	if (!pixels)
		goto failed;
	output = filtered_size;
	input = compressed_size;
	if (uncompress2(filtered, &output, compressed_data, &input) != Z_OK ||
		output != filtered_size || input != compressed_size)
		goto failed;
	for (row = 0; row < height; row++)
	{
		const unsigned char *line = filtered + row * (stride + 1) + 1;
		unsigned char filter = line[-1];
		unsigned char *out = pixels + row * stride;
		const unsigned char *above = row ? out - stride : NULL;

		if (filter > 4)
			goto failed;
		if (!above && filter == 2)
			filter = 0;
		else if (!above && filter == 4)
			filter = 1;
		switch (filter)
		{
		case 0:
			memcpy(out, line, stride);
			break;
		case 1:
			/* (constant 4-byte offset lets compilers auto-vectorize RGBA rows) */
			memcpy(out, line, channels);
			if (channels == 4)
				for (x = 4; x < stride; x++)
					out[x] = (unsigned char)(line[x] + out[x - 4]);
			else
				for (x = channels; x < stride; x++)
					out[x] = (unsigned char)(line[x] + out[x - channels]);
			break;
		case 2:
			for (x = 0; x < stride; x++)
				out[x] = (unsigned char)(line[x] + above[x]);
			break;
		case 3:
			for (x = 0; x < channels; x++)
				out[x] = (unsigned char)(line[x] + (above ? above[x] : 0) / 2);
			for (x = channels; x < stride; x++)
				out[x] = (unsigned char)(line[x] + ((unsigned)out[x - channels] + (above ? above[x] : 0)) / 2);
			break;
		default:
			for (x = 0; x < channels; x++)
				out[x] = (unsigned char)(line[x] + above[x]);
			if (channels == 4)
				for (x = 4; x < stride; x++)
					out[x] = (unsigned char)(line[x] + png_decode_paeth(out[x - 4], above[x], above[x - 4]));
			else
				for (x = channels; x < stride; x++)
					out[x] = (unsigned char)(line[x] + png_decode_paeth(out[x - channels], above[x], above[x - channels]));
			break;
		}
	}
	/* (expand backwards so the next palette index or RGB sample is still intact) */
	if (channels == 1)
		for (x = width * height; x--; )
		{
			unsigned index = pixels[x];

			if (index >= colors)
				goto failed;
			memcpy(pixels + x * 4, palette + index * 3, 3);
			pixels[x * 4 + 3] = index < alphas ? transparency[index] : 255;
		}
	else if (channels == 3)
		for (x = width * height; x--; )
		{
			pixels[x * 4 + 3] = 255;
			pixels[x * 4 + 2] = pixels[x * 3 + 2];
			pixels[x * 4 + 1] = pixels[x * 3 + 1];
			pixels[x * 4 + 0] = pixels[x * 3 + 0];
		}
	*width_out = width;
	*height_out = height;
	free(filtered);
	free(compressed);
	return pixels;
failed:
	free(pixels);
	free(filtered);
	free(compressed);
	return NULL;
}
