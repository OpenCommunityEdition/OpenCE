/* MAP_JPEG.C

Build a single unit with a zero difference and end-of-block per channel.
There is no image fixture on disk or in the game.
*/

#include "harness.h"
#include "map_jpeg.h"

static int segment(unsigned char *data, int start, int marker, int length)
{
	data[start++] = 255;
	data[start++] = (unsigned char)marker;
	data[start++] = (unsigned char)((length + 2) >> 8);
	data[start++] = (unsigned char)(length + 2);
	return start;
}

static int solid(unsigned char *data, int channels)
{
	int i, n = 0;

	memset(data, 0, 256);
	data[n++] = 255;
	data[n++] = 216;
	n = segment(data, n, 219, 65);
	memset(data + n + 1, 1, 64);
	n = segment(data, n + 65, 192, 6 + 3 * channels);
	data[n++] = 8;
	data[n++] = 0;
	data[n++] = 5;
	data[n++] = 0;
	data[n++] = 7;
	data[n++] = (unsigned char)channels;
	for (i = 1; i <= channels; i++)
	{
		data[n++] = (unsigned char)i;
		data[n++] = 17;
		data[n++] = 0;
	}
	n = segment(data, n, 196, 36);
	data[n + 1] = 1;
	data[n + 18] = 16;
	data[n + 19] = 1;
	n = segment(data, n + 36, 218, 4 + 2 * channels);
	data[n++] = (unsigned char)channels;
	for (i = 1; i <= channels; i++)
	{
		data[n++] = (unsigned char)i;
		data[n++] = 0;
	}
	data[n++] = 0;
	data[n++] = 63;
	data[n++] = 0;
	data[n++] = (unsigned char)(255 >> (2 * channels));
	data[n++] = 255;
	data[n++] = 217;
	return n;
}

int main(void)
{
	unsigned char encoded[256], *rgba;
	unsigned long width, height;
	int channels, size, i;

	for (channels = 1; channels <= 3; channels += 2)
	{
		size = solid(encoded, channels);
		rgba = map_jpeg_decode(encoded, size, &width, &height);
		CHECK(rgba && width == 7 && height == 5, "dimensions");
		for (i = 0; i < 4 * 7 * 5; i++)
			CHECK(rgba[i] == (i % 4 == 3 ? 255 : 128), "RGBA");
		free(rgba);
		for (i = 0; i < size; i++)
			CHECK(!map_jpeg_decode(encoded, i, &width, &height), "accepted short image");
	}
	CHECK(!map_jpeg_decode(encoded, MAP_JPEG_BYTES + 1, &width, &height), "compressed size");
	encoded[78] = 5;
	CHECK(!map_jpeg_decode(encoded, size, &width, &height), "oversize width");
	size = solid(encoded, 3);
	encoded[72] = 194;
	CHECK(!map_jpeg_decode(encoded, size, &width, &height), "progressive frame");
	size = solid(encoded, 3);
	encoded[95] = 255;
	CHECK(!map_jpeg_decode(encoded, size, &width, &height), "oversubscribed code");
	size = solid(encoded, 3);
	encoded[size - 3] = 255;
	CHECK(!map_jpeg_decode(encoded, size, &width, &height), "bad entropy stream");
	return 0;
}
