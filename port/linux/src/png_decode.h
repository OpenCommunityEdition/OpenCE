/*
PNG_DECODE.H

Shared 8-bit indexed, RGB and RGBA non-interlaced PNG decoder for hud_hires.c and
mcc_preview_image.c.
*/

#ifndef PNG_DECODE_H
#define PNG_DECODE_H

/* validates the PNG signature and IHDR chunk (CRC, 8-bit indexed, RGB or RGBA,
non-interlaced, <= 16384 per side); writes any non-NULL output fields and
returns 1 on success, 0 otherwise */
int png_decode_ihdr(const unsigned char *data, unsigned long size,
	unsigned long *width_out, unsigned long *height_out,
	unsigned long *channels_out, unsigned long *decoded_bytes_out);

/* decodes an 8-bit indexed, RGB or RGBA, non-interlaced PNG into a malloc'd buffer of
width * height * 4 RGBA bytes (top row first, alpha 255 for RGB); returns NULL
on malformed data, bad CRCs, unsupported chunks/formats or exceeded bounds;
pass 0 for max_file_size or max_decoded_bytes to leave that bound unchecked */
unsigned char *png_decode_rgba(const unsigned char *data, unsigned long size,
	unsigned long max_file_size, unsigned long max_dimension, unsigned long max_decoded_bytes,
	unsigned long *width_out, unsigned long *height_out);

#endif
