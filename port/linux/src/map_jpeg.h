/* MAP_JPEG.H */
#ifndef MAP_JPEG_H
#define MAP_JPEG_H

enum { MAP_JPEG_SIDE = 1024, MAP_JPEG_BYTES = 512 * 1024 };
unsigned char *jpeg_decode_rgba(unsigned char const *data, unsigned long size,
	unsigned long maximum, int side, unsigned long *width, unsigned long *height);
unsigned char *map_jpeg_decode(unsigned char const *data, unsigned long size, unsigned long *width, unsigned long *height);

#endif
