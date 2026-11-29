/*
XBOX_TEXTURES.C

Xbox texture decoding and the OpenGL texture cache.

An Xbox texture is a Direct3D header - Common, Data (physical address),
Lock, Format and Size - over texels in guest memory. Power-of-two textures
are swizzled (Morton order, one level after another); textures with a Size
field are linear, with a pitch, and are addressed with texel coordinates.
DXT textures are stored as plain 4x4 blocks. R5G6B5, L8/AL8/A8, and A8L8 are
uploaded in native compact GPU formats; all other uncompressed formats are
converted to 32-bit RGBA on upload.

A cached texture stays valid until any page it was read from is written;
memory_watch.c detects that by write-protecting the pages.
*/

#include "xgpu.h"
#include "hud_hires.h"
#include "menu_files.h"
#include "text_hires.h"
#include "port_config.h"
#include "../game/cache_file_formats.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef HALO_ANDROID
#include "../game/android_ce_texture_cache.h"
#include "../../android/include/android_render_policy.h"
#endif

#ifndef GL_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83f1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83f2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83f3
#endif
#ifndef GL_RGB565
#define GL_RGB565 0x8d62
#endif
#ifndef GL_UNSIGNED_SHORT_5_6_5
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#endif
#ifndef GL_R8
#define GL_R8 0x8229
#endif
#ifndef GL_RG8
#define GL_RG8 0x822b
#endif
#ifndef GL_RG
#define GL_RG 0x8227
#endif

/* ---------- formats */

enum texel_kind
{
	_texel_unknown,
	_texel_a8r8g8b8, _texel_x8r8g8b8, _texel_r5g6b5, _texel_a1r5g5b5, _texel_x1r5g5b5, _texel_a4r4g4b4,
	_texel_l8, _texel_al8, _texel_a8, _texel_a8l8, _texel_p8, _texel_g8b8, _texel_r8b8, _texel_r6g5b5,
	_texel_l16, _texel_v16u16, _texel_a8b8g8r8, _texel_b8g8r8a8, _texel_r8g8b8a8, _texel_r5g5b5a1,
	_texel_r4g4b4a4, _texel_yuy2, _texel_uyvy, _texel_d24s8, _texel_d16,
	_texel_dxt1, _texel_dxt3, _texel_dxt5,
};

struct format_information
{
	unsigned char kind;
	unsigned char bytes; /* per texel; per 4x4 block for DXT */
	unsigned char linear;
};

static struct format_information format_information(DWORD format)
{
	static const struct format_information table[0x42] =
	{
		[0x00] = { _texel_l8, 1, 0 },
		[0x01] = { _texel_al8, 1, 0 },
		[0x02] = { _texel_a1r5g5b5, 2, 0 },
		[0x03] = { _texel_x1r5g5b5, 2, 0 },
		[0x04] = { _texel_a4r4g4b4, 2, 0 },
		[0x05] = { _texel_r5g6b5, 2, 0 },
		[0x06] = { _texel_a8r8g8b8, 4, 0 },
		[0x07] = { _texel_x8r8g8b8, 4, 0 },
		[0x0b] = { _texel_p8, 1, 0 },
		[0x0c] = { _texel_dxt1, 8, 0 },
		[0x0e] = { _texel_dxt3, 16, 0 },
		[0x0f] = { _texel_dxt5, 16, 0 },
		[0x10] = { _texel_a1r5g5b5, 2, 1 },
		[0x11] = { _texel_r5g6b5, 2, 1 },
		[0x12] = { _texel_a8r8g8b8, 4, 1 },
		[0x13] = { _texel_l8, 1, 1 },
		[0x16] = { _texel_r8b8, 2, 1 },
		[0x17] = { _texel_g8b8, 2, 1 },
		[0x19] = { _texel_a8, 1, 0 },
		[0x1a] = { _texel_a8l8, 2, 0 },
		[0x1b] = { _texel_al8, 1, 1 },
		[0x1c] = { _texel_x1r5g5b5, 2, 1 },
		[0x1d] = { _texel_a4r4g4b4, 2, 1 },
		[0x1e] = { _texel_x8r8g8b8, 4, 1 },
		[0x1f] = { _texel_a8, 1, 1 },
		[0x20] = { _texel_a8l8, 2, 1 },
		[0x24] = { _texel_yuy2, 2, 1 },
		[0x25] = { _texel_uyvy, 2, 1 },
		[0x27] = { _texel_r6g5b5, 2, 0 },
		[0x28] = { _texel_g8b8, 2, 0 },
		[0x29] = { _texel_r8b8, 2, 0 },
		[0x2a] = { _texel_d24s8, 4, 0 },
		[0x2b] = { _texel_d24s8, 4, 0 },
		[0x2c] = { _texel_d16, 2, 0 },
		[0x2d] = { _texel_d16, 2, 0 },
		[0x2e] = { _texel_d24s8, 4, 1 },
		[0x2f] = { _texel_d24s8, 4, 1 },
		[0x30] = { _texel_d16, 2, 1 },
		[0x31] = { _texel_d16, 2, 1 },
		[0x32] = { _texel_l16, 2, 0 },
		[0x33] = { _texel_v16u16, 4, 0 },
		[0x35] = { _texel_l16, 2, 1 },
		[0x36] = { _texel_v16u16, 4, 1 },
		[0x37] = { _texel_r6g5b5, 2, 1 },
		[0x38] = { _texel_r5g5b5a1, 2, 0 },
		[0x39] = { _texel_r4g4b4a4, 2, 0 },
		[0x3a] = { _texel_a8b8g8r8, 4, 0 },
		[0x3b] = { _texel_b8g8r8a8, 4, 0 },
		[0x3c] = { _texel_r8g8b8a8, 4, 0 },
		[0x3d] = { _texel_r5g5b5a1, 2, 1 },
		[0x3e] = { _texel_r4g4b4a4, 2, 1 },
		[0x3f] = { _texel_a8b8g8r8, 4, 1 },
		[0x40] = { _texel_b8g8r8a8, 4, 1 },
		[0x41] = { _texel_r8g8b8a8, 4, 1 },
	};
	struct format_information unknown = { _texel_a8r8g8b8, 4, 0 };

	if (format < sizeof(table) / sizeof(table[0]) && table[format].kind != _texel_unknown)
		return table[format];
	return unknown;
}

static BOOL kind_compressed(unsigned char kind)
{
	return kind == _texel_dxt1 || kind == _texel_dxt3 || kind == _texel_dxt5;
}

/* ---------- geometry of a texture in memory */

static unsigned long floor_log2(unsigned long value)
{
	unsigned long result = 0;

	while (value > 1)
	{
		value >>= 1;
		result++;
	}
	return result;
}

static unsigned long level_dimension(unsigned long base, unsigned long level)
{
	unsigned long value = base >> level;

	return value ? value : 1;
}

void xgpu_texture_describe(DWORD format_word, DWORD size_word, struct xgpu_texture_description *description)
{
	struct format_information information;

	memset(description, 0, sizeof(*description));
	description->format = (format_word & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT;
	information = format_information(description->format);
	description->cube_map = (format_word & D3DFORMAT_CUBEMAP) != 0;
	description->compressed = kind_compressed(information.kind);
	if (size_word)
	{
		description->width = (size_word & D3DSIZE_WIDTH_MASK) + 1;
		description->height = ((size_word & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1;
		description->depth = 1;
		description->levels = 1;
		description->pitch = (((size_word & D3DSIZE_PITCH_MASK) >> D3DSIZE_PITCH_SHIFT) + 1) * D3DTEXTURE_PITCH_ALIGNMENT;
		description->linear = TRUE;
	}
	else
	{
		description->width = 1UL << ((format_word & D3DFORMAT_USIZE_MASK) >> D3DFORMAT_USIZE_SHIFT);
		description->height = 1UL << ((format_word & D3DFORMAT_VSIZE_MASK) >> D3DFORMAT_VSIZE_SHIFT);
		description->depth = 1UL << ((format_word & D3DFORMAT_PSIZE_MASK) >> D3DFORMAT_PSIZE_SHIFT);
		description->levels = (format_word & D3DFORMAT_MIPMAP_MASK) >> D3DFORMAT_MIPMAP_SHIFT;
		if (!description->levels)
			description->levels = 1;
		description->linear = information.linear;
		description->pitch = description->width * information.bytes;
	}
	if ((format_word & D3DFORMAT_DIMENSION_MASK) >> D3DFORMAT_DIMENSION_SHIFT != 3)
		description->depth = 1;
}

static unsigned long level_bytes(const struct xgpu_texture_description *description, unsigned long level)
{
	struct format_information information = format_information(description->format);
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);

	if (description->compressed)
		return ((width + 3) / 4) * ((height + 3) / 4) * information.bytes * depth;
	if (description->linear)
		return description->pitch * height;
	return width * height * depth * information.bytes;
}

unsigned long xgpu_texture_level_offset(const struct xgpu_texture_description *description, unsigned long level)
{
	unsigned long offset = 0;
	unsigned long index;

	for (index = 0; index < level && index < description->levels; index++)
		offset += level_bytes(description, index);
	return offset;
}

unsigned long xgpu_texture_face_size(const struct xgpu_texture_description *description)
{
	unsigned long size = xgpu_texture_level_offset(description, description->levels);

	if (description->cube_map)
		size = (size + D3DTEXTURE_CUBEFACE_ALIGNMENT - 1) & ~(unsigned long)(D3DTEXTURE_CUBEFACE_ALIGNMENT - 1);
	return size;
}

/* whether the size is one D3DDevice_GetDeviceCaps allows (d3d8_gl.c): up
to 4096 by 4096, and 512 each way for a volume */
static BOOL texture_size_supported(const struct xgpu_texture_description *description)
{
	if (description->depth > 1)
		return description->width <= 512 && description->height <= 512 && description->depth <= 512;
	return description->width <= 4096 && description->height <= 4096;
}

unsigned long xgpu_texture_level_pitch(const struct xgpu_texture_description *description, unsigned long level)
{
	struct format_information information = format_information(description->format);

	if (description->linear)
		return description->pitch;
	if (description->compressed)
		return ((level_dimension(description->width, level) + 3) / 4) * information.bytes;
	return level_dimension(description->width, level) * information.bytes;
}

/* ---------- swizzling */

struct swizzle_masks
{
	unsigned long x, y, z;
};

static struct swizzle_masks swizzle_masks(unsigned long width, unsigned long height, unsigned long depth)
{
	struct swizzle_masks masks = { 0, 0, 0 };
	unsigned long bit = 1, mask_bit = 1;
	BOOL done;

	/* bits of x, y and z alternate until each dimension runs out */
	do
	{
		done = TRUE;
		if (bit < width)
		{
			masks.x |= mask_bit;
			mask_bit <<= 1;
			done = FALSE;
		}
		if (bit < height)
		{
			masks.y |= mask_bit;
			mask_bit <<= 1;
			done = FALSE;
		}
		if (bit < depth)
		{
			masks.z |= mask_bit;
			mask_bit <<= 1;
			done = FALSE;
		}
		bit <<= 1;
	} while (!done);
	return masks;
}

/* ---------- texel conversion */

static unsigned long expand5(unsigned long v) { return (v << 3) | (v >> 2); }
static unsigned long expand6(unsigned long v) { return (v << 2) | (v >> 4); }
static unsigned long expand4(unsigned long v) { return v * 0x11; }

/* 32-bit RGBA word (bytes R, G, B, A in little-endian memory for direct GL_RGBA upload) */
static unsigned long rgba(unsigned long a, unsigned long r, unsigned long g, unsigned long b)
{
	return (a << 24) | (b << 16) | (g << 8) | r;
}

static unsigned long bgra_to_rgba(unsigned long v)
{
	return (v & 0xff00ff00UL) | ((v >> 16) & 0xffUL) | ((v & 0xffUL) << 16);
}

static unsigned char clamp_byte(long value)
{
	return (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
}

static unsigned long yuv_to_rgba(long y, long u, long v)
{
	long c = y - 16, d = u - 128, e = v - 128;

	return rgba(255, clamp_byte((298 * c + 409 * e + 128) >> 8),
		clamp_byte((298 * c - 100 * d - 208 * e + 128) >> 8),
		clamp_byte((298 * c + 516 * d + 128) >> 8));
}

/* a texel's 16 and 32 bits, read only for the kinds that have them (the last
texel of a 1-byte texture read 3 bytes past it) */
#define TEXEL16(source) ((unsigned long)(source)[0] | ((unsigned long)(source)[1] << 8))
#define TEXEL32(source) (TEXEL16(source) | ((unsigned long)(source)[2] << 16) | ((unsigned long)(source)[3] << 24))

static unsigned long convert_texel(unsigned char kind, const unsigned char *source, const D3DCOLOR *palette,
	unsigned long x, const unsigned char *row)
{
	switch (kind)
	{
	case _texel_a8r8g8b8: return bgra_to_rgba(TEXEL32(source));
	case _texel_x8r8g8b8: return bgra_to_rgba(TEXEL32(source)) | 0xff000000UL;
	case _texel_r5g6b5: return rgba(255, expand5(TEXEL16(source) >> 11), expand6((TEXEL16(source) >> 5) & 0x3f), expand5(TEXEL16(source) & 0x1f));
	case _texel_a1r5g5b5: return rgba((TEXEL16(source) & 0x8000) ? 255 : 0, expand5((TEXEL16(source) >> 10) & 0x1f), expand5((TEXEL16(source) >> 5) & 0x1f), expand5(TEXEL16(source) & 0x1f));
	case _texel_x1r5g5b5: return rgba(255, expand5((TEXEL16(source) >> 10) & 0x1f), expand5((TEXEL16(source) >> 5) & 0x1f), expand5(TEXEL16(source) & 0x1f));
	case _texel_a4r4g4b4: return rgba(expand4(TEXEL16(source) >> 12), expand4((TEXEL16(source) >> 8) & 0xf), expand4((TEXEL16(source) >> 4) & 0xf), expand4(TEXEL16(source) & 0xf));
	case _texel_l8: return rgba(255, source[0], source[0], source[0]);
	case _texel_al8: return rgba(source[0], source[0], source[0], source[0]);
	case _texel_a8: return rgba(source[0], 255, 255, 255);
	case _texel_a8l8: return rgba(source[1], source[0], source[0], source[0]);
	case _texel_p8: return palette ? bgra_to_rgba(palette[source[0]]) : rgba(255, source[0], source[0], source[0]);
	/* V8U8 shares this format: U (the low byte) reads as red, V as green */
	case _texel_g8b8: return rgba(255, source[0], source[1], 0);
	case _texel_r8b8: return rgba(255, source[1], 0, source[0]);
	case _texel_r6g5b5: return rgba(255, expand6(TEXEL16(source) >> 10), expand5((TEXEL16(source) >> 5) & 0x1f), expand5(TEXEL16(source) & 0x1f));
	case _texel_l16: return rgba(255, source[1], source[1], source[1]);
	case _texel_v16u16: return rgba(255, source[1], source[3], 0);
	case _texel_a8b8g8r8: return rgba(source[3], source[0], source[1], source[2]);
	case _texel_b8g8r8a8: return rgba(source[0], source[1], source[2], source[3]);
	case _texel_r8g8b8a8: return rgba(source[0], source[3], source[2], source[1]);
	case _texel_r5g5b5a1: return rgba((TEXEL16(source) & 1) ? 255 : 0, expand5(TEXEL16(source) >> 11), expand5((TEXEL16(source) >> 6) & 0x1f), expand5((TEXEL16(source) >> 1) & 0x1f));
	case _texel_r4g4b4a4: return rgba(expand4(TEXEL16(source) & 0xf), expand4(TEXEL16(source) >> 12), expand4((TEXEL16(source) >> 8) & 0xf), expand4((TEXEL16(source) >> 4) & 0xf));
	case _texel_yuy2:
	{
		const unsigned char *pair = row + (x & ~1UL) * 2;

		return yuv_to_rgba(pair[(x & 1) ? 2 : 0], pair[1], pair[3]);
	}
	case _texel_uyvy:
	{
		const unsigned char *pair = row + (x & ~1UL) * 2;

		return yuv_to_rgba(pair[(x & 1) ? 3 : 1], pair[0], pair[2]);
	}
	case _texel_d24s8: return rgba(255, source[3], source[3], source[3]);
	case _texel_d16: return rgba(255, source[1], source[1], source[1]);
	default: return bgra_to_rgba(TEXEL32(source));
	}
}

#if defined(__clang__)
typedef unsigned char xtex_v16u8 __attribute__((vector_size(16)));
typedef unsigned int xtex_v4u32 __attribute__((vector_size(16)));
#endif

/* one level (or 3D slice set) of an uncompressed texture into RGBA */
static BOOL decode_level(const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, const D3DCOLOR *palette, unsigned long *destination)
{
	struct format_information information = format_information(description->format);
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);
	unsigned long x, y, z;

	if (description->linear)
	{
		/* only the texels a row's pitch holds: a Size word whose pitch is
		narrower than its width (a map's bitmap) read past the texture's
		pitch * height bytes; the rest of such a row is black (a YUV texel
		reads its pair's four bytes) */
		unsigned long row_texels = information.bytes ? description->pitch / information.bytes : 0;

		if (information.kind == _texel_yuy2 || information.kind == _texel_uyvy)
			row_texels &= ~1UL;
		for (y = 0; y < height; y++)
		{
			const unsigned char *row = source + y * description->pitch;

			for (x = 0; x < width; x++)
				destination[y * width + x] = x < row_texels ?
					convert_texel(information.kind, row + x * information.bytes, palette, x, row) : 0;
		}
		return TRUE;
	}
	{
		struct swizzle_masks masks = swizzle_masks(width, height, depth);
		unsigned long mx = masks.x, my = masks.y, mz = masks.z;
		unsigned long z_off, y_off, x_off;
		BOOL tile4 = depth == 1 && width >= 4 && height >= 4 && (width & 3) == 0 && (height & 3) == 0 &&
			(mx & 0xfUL) == 0x5UL && (my & 0xfUL) == 0xaUL;
		unsigned long mx_hi = mx & ~0x5UL, my_hi = my & ~0xaUL;

		/* O(1) incremental Morton carry: for any mask m and v subset of m,
		(v - m) & m advances v to the next interleaved coordinate. For 2D
		levels >= 4x4, each 4x4 Morton tile is 16 contiguous texels in source,
		avoiding 4x-16x cache-line re-reads and enabling 128-bit SIMD unswizzle. */
		switch (information.kind)
		{
		case _texel_a8r8g8b8:
		case _texel_x8r8g8b8:
			if (tile4)
			{
				BOOL opaque = information.kind == _texel_x8r8g8b8;
				unsigned long alpha_or = opaque ? 0xff000000UL : 0UL;
#if defined(__clang__)
				xtex_v4u32 alpha_vec = { (unsigned int)alpha_or, (unsigned int)alpha_or,
					(unsigned int)alpha_or, (unsigned int)alpha_or };
#endif

				for (y = 0, y_off = 0; y < height; y += 4, y_off = (y_off - my_hi) & my_hi)
				{
					unsigned long *r0 = destination + y * width;
					unsigned long *r1 = r0 + width;
					unsigned long *r2 = r1 + width;
					unsigned long *r3 = r2 + width;

					for (x = 0, x_off = 0; x < width; x += 4, x_off = (x_off - mx_hi) & mx_hi)
					{
						const unsigned char *t = source + (x_off | y_off) * 4;
#if defined(__clang__)
						if (sizeof(unsigned long) == 4)
						{
							xtex_v16u8 s0, s1, s2, s3, d0, d1, d2, d3;
							xtex_v4u32 o0, o1, o2, o3;

							memcpy(&s0, t, 16);
							memcpy(&s1, t + 16, 16);
							memcpy(&s2, t + 32, 16);
							memcpy(&s3, t + 48, 16);
							/* De-interleave 4x4 Morton tile AND swap BGRA -> RGBA in one shuffle. */
							d0 = __builtin_shufflevector(s0, s1, 2,1,0,3, 6,5,4,7, 18,17,16,19, 22,21,20,23);
							d1 = __builtin_shufflevector(s0, s1, 10,9,8,11, 14,13,12,15, 26,25,24,27, 30,29,28,31);
							d2 = __builtin_shufflevector(s2, s3, 2,1,0,3, 6,5,4,7, 18,17,16,19, 22,21,20,23);
							d3 = __builtin_shufflevector(s2, s3, 10,9,8,11, 14,13,12,15, 26,25,24,27, 30,29,28,31);
							o0 = (xtex_v4u32)d0 | alpha_vec;
							o1 = (xtex_v4u32)d1 | alpha_vec;
							o2 = (xtex_v4u32)d2 | alpha_vec;
							o3 = (xtex_v4u32)d3 | alpha_vec;
							memcpy(r0 + x, &o0, 16);
							memcpy(r1 + x, &o1, 16);
							memcpy(r2 + x, &o2, 16);
							memcpy(r3 + x, &o3, 16);
							continue;
						}
#endif
						r0[x + 0] = bgra_to_rgba(TEXEL32(t + 0)) | alpha_or;
						r0[x + 1] = bgra_to_rgba(TEXEL32(t + 4)) | alpha_or;
						r0[x + 2] = bgra_to_rgba(TEXEL32(t + 16)) | alpha_or;
						r0[x + 3] = bgra_to_rgba(TEXEL32(t + 20)) | alpha_or;
						r1[x + 0] = bgra_to_rgba(TEXEL32(t + 8)) | alpha_or;
						r1[x + 1] = bgra_to_rgba(TEXEL32(t + 12)) | alpha_or;
						r1[x + 2] = bgra_to_rgba(TEXEL32(t + 24)) | alpha_or;
						r1[x + 3] = bgra_to_rgba(TEXEL32(t + 28)) | alpha_or;
						r2[x + 0] = bgra_to_rgba(TEXEL32(t + 32)) | alpha_or;
						r2[x + 1] = bgra_to_rgba(TEXEL32(t + 36)) | alpha_or;
						r2[x + 2] = bgra_to_rgba(TEXEL32(t + 48)) | alpha_or;
						r2[x + 3] = bgra_to_rgba(TEXEL32(t + 52)) | alpha_or;
						r3[x + 0] = bgra_to_rgba(TEXEL32(t + 40)) | alpha_or;
						r3[x + 1] = bgra_to_rgba(TEXEL32(t + 44)) | alpha_or;
						r3[x + 2] = bgra_to_rgba(TEXEL32(t + 56)) | alpha_or;
						r3[x + 3] = bgra_to_rgba(TEXEL32(t + 60)) | alpha_or;
					}
				}
				break;
			}
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				unsigned long alpha_or = information.kind == _texel_x8r8g8b8 ? 0xff000000UL : 0UL;

				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					{
						const unsigned char *texel = source + (x_off | yz_off) * 4;

						dst_row[x] = bgra_to_rgba(TEXEL32(texel)) | alpha_or;
					}
				}
			}
			break;
		case _texel_r5g6b5:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					{
						const unsigned char *texel = source + (x_off | yz_off) * 2;
						unsigned long v = TEXEL16(texel);

						dst_row[x] = rgba(255, expand5(v >> 11), expand6((v >> 5) & 0x3f), expand5(v & 0x1f));
					}
				}
			}
			break;
		case _texel_a1r5g5b5:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					{
						const unsigned char *texel = source + (x_off | yz_off) * 2;
						unsigned long v = TEXEL16(texel);

						dst_row[x] = rgba((v & 0x8000) ? 255 : 0, expand5((v >> 10) & 0x1f),
							expand5((v >> 5) & 0x1f), expand5(v & 0x1f));
					}
				}
			}
			break;
		case _texel_a4r4g4b4:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					{
						const unsigned char *texel = source + (x_off | yz_off) * 2;
						unsigned long v = TEXEL16(texel);

						dst_row[x] = rgba(expand4(v >> 12), expand4((v >> 8) & 0xf),
							expand4((v >> 4) & 0xf), expand4(v & 0xf));
					}
				}
			}
			break;
		case _texel_l8:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
						dst_row[x] = 0xff000000UL | (unsigned long)source[x_off | yz_off] * 0x00010101UL;
				}
			}
			break;
		case _texel_al8:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
						dst_row[x] = (unsigned long)source[x_off | yz_off] * 0x01010101UL;
				}
			}
			break;
		case _texel_a8:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
						dst_row[x] = ((unsigned long)source[x_off | yz_off] << 24) | 0x00ffffffUL;
				}
			}
			break;
		case _texel_a8l8:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					{
						const unsigned char *texel = source + (x_off | yz_off) * 2;

						dst_row[x] = ((unsigned long)texel[1] << 24) | ((unsigned long)texel[0] * 0x00010101UL);
					}
				}
			}
			break;
		case _texel_p8:
			if (palette)
			{
				unsigned long rgba_palette[256];
				unsigned long p;

				for (p = 0; p < 256; p++)
					rgba_palette[p] = bgra_to_rgba(palette[p]);
				if (tile4)
				{
					for (y = 0, y_off = 0; y < height; y += 4, y_off = (y_off - my_hi) & my_hi)
					{
						unsigned long *r0 = destination + y * width;
						unsigned long *r1 = r0 + width;
						unsigned long *r2 = r1 + width;
						unsigned long *r3 = r2 + width;

						for (x = 0, x_off = 0; x < width; x += 4, x_off = (x_off - mx_hi) & mx_hi)
						{
							const unsigned char *t = source + (x_off | y_off);

							r0[x + 0] = rgba_palette[t[0]];  r0[x + 1] = rgba_palette[t[1]];
							r0[x + 2] = rgba_palette[t[4]];  r0[x + 3] = rgba_palette[t[5]];
							r1[x + 0] = rgba_palette[t[2]];  r1[x + 1] = rgba_palette[t[3]];
							r1[x + 2] = rgba_palette[t[6]];  r1[x + 3] = rgba_palette[t[7]];
							r2[x + 0] = rgba_palette[t[8]];  r2[x + 1] = rgba_palette[t[9]];
							r2[x + 2] = rgba_palette[t[12]]; r2[x + 3] = rgba_palette[t[13]];
							r3[x + 0] = rgba_palette[t[10]]; r3[x + 1] = rgba_palette[t[11]];
							r3[x + 2] = rgba_palette[t[14]]; r3[x + 3] = rgba_palette[t[15]];
						}
					}
					break;
				}
				for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
				{
					for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
					{
						unsigned long yz_off = y_off | z_off;
						unsigned long *dst_row = destination + (z * height + y) * width;

						for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
							dst_row[x] = rgba_palette[source[x_off | yz_off]];
					}
				}
				break;
			}
			/* fall through */
		default:
			for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
			{
				for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
				{
					unsigned long yz_off = y_off | z_off;
					unsigned long *dst_row = destination + (z * height + y) * width;

					for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					{
						const unsigned char *texel = source + (x_off | yz_off) * information.bytes;

						dst_row[x] = convert_texel(information.kind, texel, palette, x, texel);
					}
				}
			}
			break;
		}
	}
	return TRUE;
}

/* one level (or 3D slice set) of an 8-bit texture (L8/AL8/A8) into linear R8 */
static void decode_level_8(const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, unsigned char *destination)
{
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);
	unsigned long x, y, z;

	if (description->linear)
	{
		unsigned long copy_texels = description->pitch < width ? description->pitch : width;

		for (y = 0; y < height; y++)
		{
			const unsigned char *row = source + y * description->pitch;
			unsigned char *dst_row = destination + y * width;

			if (copy_texels)
				memcpy(dst_row, row, copy_texels);
			if (copy_texels < width)
				memset(dst_row + copy_texels, 0, width - copy_texels);
		}
		return;
	}
	{
		struct swizzle_masks masks = swizzle_masks(width, height, depth);
		unsigned long mx = masks.x, my = masks.y, mz = masks.z;
		unsigned long z_off, y_off, x_off;

		if (depth == 1 && width >= 4 && height >= 4 && (width & 3) == 0 && (height & 3) == 0 &&
			(mx & 0xfUL) == 0x5UL && (my & 0xfUL) == 0xaUL)
		{
			unsigned long mx_hi = mx & ~0x5UL, my_hi = my & ~0xaUL;

			for (y = 0, y_off = 0; y < height; y += 4, y_off = (y_off - my_hi) & my_hi)
			{
				unsigned char *r0 = destination + y * width;
				unsigned char *r1 = r0 + width;
				unsigned char *r2 = r1 + width;
				unsigned char *r3 = r2 + width;

				for (x = 0, x_off = 0; x < width; x += 4, x_off = (x_off - mx_hi) & mx_hi)
				{
					const unsigned char *t = source + (x_off | y_off);
#if defined(__clang__)
					xtex_v16u8 s, u;
					unsigned char tmp[16];

					memcpy(&s, t, 16);
					u = __builtin_shufflevector(s, s, 0,1,4,5, 2,3,6,7, 8,9,12,13, 10,11,14,15);
					memcpy(tmp, &u, 16);
					memcpy(r0 + x, tmp + 0, 4);
					memcpy(r1 + x, tmp + 4, 4);
					memcpy(r2 + x, tmp + 8, 4);
					memcpy(r3 + x, tmp + 12, 4);
#else
					r0[x + 0] = t[0];  r0[x + 1] = t[1];  r0[x + 2] = t[4];  r0[x + 3] = t[5];
					r1[x + 0] = t[2];  r1[x + 1] = t[3];  r1[x + 2] = t[6];  r1[x + 3] = t[7];
					r2[x + 0] = t[8];  r2[x + 1] = t[9];  r2[x + 2] = t[12]; r2[x + 3] = t[13];
					r3[x + 0] = t[10]; r3[x + 1] = t[11]; r3[x + 2] = t[14]; r3[x + 3] = t[15];
#endif
				}
			}
			return;
		}
		for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
		{
			for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
			{
				unsigned long yz_off = y_off | z_off;
				unsigned char *dst_row = destination + (z * height + y) * width;

				for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
					dst_row[x] = source[x_off | yz_off];
			}
		}
	}
}

/* one level (or 3D slice set) of a 16-bit texture (R5G6B5 / A8L8) into linear 16-bit */
static void decode_level_16(const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, unsigned short *destination)
{
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);
	unsigned long x, y, z;

	if (description->linear)
	{
		unsigned long row_texels = description->pitch / 2;
		unsigned long copy_texels = row_texels < width ? row_texels : width;

		for (y = 0; y < height; y++)
		{
			const unsigned char *row = source + y * description->pitch;
			unsigned short *dst_row = destination + y * width;

			for (x = 0; x < copy_texels; x++)
				dst_row[x] = (unsigned short)TEXEL16(row + x * 2);
			for (; x < width; x++)
				dst_row[x] = 0;
		}
		return;
	}
	{
		struct swizzle_masks masks = swizzle_masks(width, height, depth);
		unsigned long mx = masks.x, my = masks.y, mz = masks.z;
		unsigned long z_off, y_off, x_off;

		if (depth == 1 && width >= 4 && height >= 4 && (width & 3) == 0 && (height & 3) == 0 &&
			(mx & 0xfUL) == 0x5UL && (my & 0xfUL) == 0xaUL)
		{
			unsigned long mx_hi = mx & ~0x5UL, my_hi = my & ~0xaUL;

			for (y = 0, y_off = 0; y < height; y += 4, y_off = (y_off - my_hi) & my_hi)
			{
				unsigned short *r0 = destination + y * width;
				unsigned short *r1 = r0 + width;
				unsigned short *r2 = r1 + width;
				unsigned short *r3 = r2 + width;

				for (x = 0, x_off = 0; x < width; x += 4, x_off = (x_off - mx_hi) & mx_hi)
				{
					const unsigned char *t = source + (x_off | y_off) * 2;
#if defined(__clang__)
					xtex_v4u32 s0, s1, d01, d23;
					unsigned char tmp[32];

					memcpy(&s0, t, 16);
					memcpy(&s1, t + 16, 16);
					/* Each 32-bit lane holds a contiguous 2-texel pair (x,y),(x+1,y). */
					d01 = __builtin_shufflevector(s0, s0, 0, 2, 1, 3);
					d23 = __builtin_shufflevector(s1, s1, 0, 2, 1, 3);
					memcpy(tmp, &d01, 16);
					memcpy(tmp + 16, &d23, 16);
					memcpy(r0 + x, tmp + 0, 8);
					memcpy(r1 + x, tmp + 8, 8);
					memcpy(r2 + x, tmp + 16, 8);
					memcpy(r3 + x, tmp + 24, 8);
#else
					r0[x + 0] = (unsigned short)TEXEL16(t + 0);  r0[x + 1] = (unsigned short)TEXEL16(t + 2);
					r0[x + 2] = (unsigned short)TEXEL16(t + 8);  r0[x + 3] = (unsigned short)TEXEL16(t + 10);
					r1[x + 0] = (unsigned short)TEXEL16(t + 4);  r1[x + 1] = (unsigned short)TEXEL16(t + 6);
					r1[x + 2] = (unsigned short)TEXEL16(t + 12); r1[x + 3] = (unsigned short)TEXEL16(t + 14);
					r2[x + 0] = (unsigned short)TEXEL16(t + 16); r2[x + 1] = (unsigned short)TEXEL16(t + 18);
					r2[x + 2] = (unsigned short)TEXEL16(t + 24); r2[x + 3] = (unsigned short)TEXEL16(t + 26);
					r3[x + 0] = (unsigned short)TEXEL16(t + 20); r3[x + 1] = (unsigned short)TEXEL16(t + 22);
					r3[x + 2] = (unsigned short)TEXEL16(t + 28); r3[x + 3] = (unsigned short)TEXEL16(t + 30);
#endif
				}
			}
			return;
		}
		for (z = 0, z_off = 0; z < depth; z++, z_off = (z_off - mz) & mz)
		{
			for (y = 0, y_off = 0; y < height; y++, y_off = (y_off - my) & my)
			{
				unsigned long yz_off = y_off | z_off;
				unsigned short *dst_row = destination + (z * height + y) * width;

				for (x = 0, x_off = 0; x < width; x++, x_off = (x_off - mx) & mx)
				{
					const unsigned char *texel = source + (x_off | yz_off) * 2;

					dst_row[x] = (unsigned short)TEXEL16(texel);
				}
			}
		}
	}
}

/* ---------- DXT decoding, for ES drivers without S3TC (Mali) and compressed HUD upscales */

static unsigned long color565(unsigned long value)
{
	return rgba(255, expand5(value >> 11), expand6((value >> 5) & 0x3f), expand5(value & 0x1f));
}

/* Exact division-free DXT RGB interpolation (inputs 0..255, sums 0..765).
For all s in [0..765], (s * 21846) >> 16 == s / 3. */
static unsigned long mix_third(unsigned long a, unsigned long b)
{
	unsigned long c2 = ((((a >> 16) & 0xffUL) * 2 + ((b >> 16) & 0xffUL)) * 21846UL) >> 16;
	unsigned long c1 = ((((a >> 8) & 0xffUL) * 2 + ((b >> 8) & 0xffUL)) * 21846UL) >> 16;
	unsigned long c0 = (((a & 0xffUL) * 2 + (b & 0xffUL)) * 21846UL) >> 16;

	return 0xff000000UL | (c2 << 16) | (c1 << 8) | c0;
}

static unsigned long mix_half(unsigned long a, unsigned long b)
{
	unsigned long c2 = (((a >> 16) & 0xffUL) + ((b >> 16) & 0xffUL)) >> 1;
	unsigned long c1 = (((a >> 8) & 0xffUL) + ((b >> 8) & 0xffUL)) >> 1;
	unsigned long c0 = ((a & 0xffUL) + (b & 0xffUL)) >> 1;

	return 0xff000000UL | (c2 << 16) | (c1 << 8) | c0;
}

static void dxt_decode_level(unsigned char kind, const unsigned char *source, unsigned long width, unsigned long height,
	unsigned long depth, unsigned long *destination)
{
	static const unsigned long dxt3_alpha_shifted[16] =
	{
		0x00000000UL, 0x11000000UL, 0x22000000UL, 0x33000000UL,
		0x44000000UL, 0x55000000UL, 0x66000000UL, 0x77000000UL,
		0x88000000UL, 0x99000000UL, 0xaa000000UL, 0xbb000000UL,
		0xcc000000UL, 0xdd000000UL, 0xee000000UL, 0xff000000UL,
	};
	unsigned long blocks_x = (width + 3) / 4, blocks_y = (height + 3) / 4;
	unsigned long block_bytes = kind == _texel_dxt1 ? 8 : 16;
	unsigned long z, bx, by, x, y;

	for (z = 0; z < depth; z++)
	{
		unsigned long *slice_dst = destination + z * height * width;

		for (by = 0; by < blocks_y; by++)
		{
			unsigned long py0 = by * 4;
			unsigned long max_y = height - py0;
			BOOL full_y = max_y >= 4;

			if (full_y)
				max_y = 4;
			for (bx = 0; bx < blocks_x; bx++)
			{
				const unsigned char *block = source + ((z * blocks_y + by) * blocks_x + bx) * block_bytes;
				const unsigned char *color_block = kind == _texel_dxt1 ? block : block + 8;
				unsigned long c0 = color_block[0] | ((unsigned long)color_block[1] << 8);
				unsigned long c1 = color_block[2] | ((unsigned long)color_block[3] << 8);
				unsigned long cbits = color_block[4] | ((unsigned long)color_block[5] << 8) |
					((unsigned long)color_block[6] << 16) | ((unsigned long)color_block[7] << 24);
				unsigned long palette[4];
				unsigned long px0 = bx * 4;
				unsigned long max_x = width - px0;
				BOOL full_block = full_y && max_x >= 4;
				unsigned long *dst = slice_dst + py0 * width + px0;

				if (max_x > 4)
					max_x = 4;
				palette[0] = color565(c0);
				palette[1] = color565(c1);
				if (c0 > c1 || kind != _texel_dxt1)
				{
					palette[2] = mix_third(palette[0], palette[1]);
					palette[3] = mix_third(palette[1], palette[0]);
				}
				else
				{
					palette[2] = mix_half(palette[0], palette[1]);
					palette[3] = 0;
				}
				if (kind == _texel_dxt1)
				{
					if (full_block)
					{
						for (y = 0; y < 4; y++, dst += width)
						{
							dst[0] = palette[cbits & 3];
							dst[1] = palette[(cbits >> 2) & 3];
							dst[2] = palette[(cbits >> 4) & 3];
							dst[3] = palette[(cbits >> 6) & 3];
							cbits >>= 8;
						}
					}
					else
					{
						for (y = 0; y < max_y; y++, dst += width)
						{
							unsigned long row_bits = cbits >> (y * 8);

							for (x = 0; x < max_x; x++)
								dst[x] = palette[(row_bits >> (x * 2)) & 3];
						}
					}
				}
				else if (kind == _texel_dxt3)
				{
					palette[0] &= 0x00ffffffUL;
					palette[1] &= 0x00ffffffUL;
					palette[2] &= 0x00ffffffUL;
					palette[3] &= 0x00ffffffUL;
					if (full_block)
					{
						for (y = 0; y < 4; y++, dst += width)
						{
							unsigned long a0 = block[y * 2];
							unsigned long a1 = block[y * 2 + 1];

							dst[0] = palette[cbits & 3] | dxt3_alpha_shifted[a0 & 0xf];
							dst[1] = palette[(cbits >> 2) & 3] | dxt3_alpha_shifted[a0 >> 4];
							dst[2] = palette[(cbits >> 4) & 3] | dxt3_alpha_shifted[a1 & 0xf];
							dst[3] = palette[(cbits >> 6) & 3] | dxt3_alpha_shifted[a1 >> 4];
							cbits >>= 8;
						}
					}
					else
					{
						for (y = 0; y < max_y; y++, dst += width)
						{
							unsigned long row_bits = cbits >> (y * 8);

							for (x = 0; x < max_x; x++)
							{
								unsigned long idx = y * 4 + x;
								unsigned long a = (block[idx >> 1] >> ((idx & 1) * 4)) & 0xf;

								dst[x] = palette[(row_bits >> (x * 2)) & 3] | dxt3_alpha_shifted[a];
							}
						}
					}
				}
				else
				{
					unsigned long a0 = block[0], a1 = block[1], avals[8];
					unsigned long long abits =
						(unsigned long long)block[2] | ((unsigned long long)block[3] << 8) |
						((unsigned long long)block[4] << 16) | ((unsigned long long)block[5] << 24) |
						((unsigned long long)block[6] << 32) | ((unsigned long long)block[7] << 40);

					palette[0] &= 0x00ffffffUL;
					palette[1] &= 0x00ffffffUL;
					palette[2] &= 0x00ffffffUL;
					palette[3] &= 0x00ffffffUL;
					avals[0] = a0 << 24;
					avals[1] = a1 << 24;
					if (a0 > a1)
					{
						/* Exact for all s in [0..1785]: (s * 9363) >> 16 == s / 7. */
						avals[2] = (((6 * a0 + 1 * a1) * 9363UL) >> 16) << 24;
						avals[3] = (((5 * a0 + 2 * a1) * 9363UL) >> 16) << 24;
						avals[4] = (((4 * a0 + 3 * a1) * 9363UL) >> 16) << 24;
						avals[5] = (((3 * a0 + 4 * a1) * 9363UL) >> 16) << 24;
						avals[6] = (((2 * a0 + 5 * a1) * 9363UL) >> 16) << 24;
						avals[7] = (((1 * a0 + 6 * a1) * 9363UL) >> 16) << 24;
					}
					else
					{
						/* Exact for all s in [0..1275]: (s * 13108) >> 16 == s / 5. */
						avals[2] = (((4 * a0 + 1 * a1) * 13108UL) >> 16) << 24;
						avals[3] = (((3 * a0 + 2 * a1) * 13108UL) >> 16) << 24;
						avals[4] = (((2 * a0 + 3 * a1) * 13108UL) >> 16) << 24;
						avals[5] = (((1 * a0 + 4 * a1) * 13108UL) >> 16) << 24;
						avals[6] = 0;
						avals[7] = 0xff000000UL;
					}
					if (full_block)
					{
						for (y = 0; y < 4; y++, dst += width)
						{
							unsigned long row_a = (unsigned long)(abits & 0xfffULL);

							dst[0] = palette[cbits & 3] | avals[row_a & 7];
							dst[1] = palette[(cbits >> 2) & 3] | avals[(row_a >> 3) & 7];
							dst[2] = palette[(cbits >> 4) & 3] | avals[(row_a >> 6) & 7];
							dst[3] = palette[(cbits >> 6) & 3] | avals[(row_a >> 9) & 7];
							cbits >>= 8;
							abits >>= 12;
						}
					}
					else
					{
						for (y = 0; y < max_y; y++, dst += width)
						{
							unsigned long row_bits = cbits >> (y * 8);
							unsigned long row_a = (unsigned long)((abits >> (y * 12)) & 0xfffULL);

							for (x = 0; x < max_x; x++)
								dst[x] = palette[(row_bits >> (x * 2)) & 3] | avals[(row_a >> (x * 3)) & 7];
						}
					}
				}
			}
		}
	}
}

#ifdef HALO_GLES
#ifdef HALO_ANDROID
/* ---------- DXT1 as ASTC 4x4, for ES drivers with ASTC and no S3TC

A DXT1 block is two 565 colors and a 2-bit index for each texel, which an
ASTC 4x4 block holds nearly as it is: the colors as its endpoints, the
indices as its weights. So DXT1 needs no encoder here, only its bits moved,
and takes 8 bits a texel on the GPU instead of the 32 it is decoded to
(display.dxt1_astc). DXT3 and DXT5, whose alpha does not fit beside the
colors, are still decoded. A block is one of three kinds:
- four colors (c0 > c1): RGB endpoints of 8 bits and 2-bit weights, 0, 21,
  43 and 64 sixty-fourths of the way (DXT's thirds within a 64th);
- three colors, none transparent: RGB endpoints of 8 bits and weights of
  0, 32 and 64 (exact);
- three colors and transparent texels: two planes, the colors' weights and
  alpha's (0 or 255), with RGBA endpoints of 7 bits, as many as the block
  has room for; a transparent texel takes the darker color, where DXT's is
  black.
(The layout: the Khronos Data Format Specification's "ASTC" chapter.) */

#define GL_COMPRESSED_RGBA_ASTC_4x4_KHR 0x93b0

/* a field's bits written into the block from the bit given, lowest first;
or for weights (reversed), down from the block's top */
static void astc_bits(unsigned char block[16], unsigned long position, unsigned long count, unsigned long value,
	BOOL reversed)
{
	unsigned long bit;

	for (bit = 0; bit < count; bit++)
	{
		unsigned long at = reversed ? 127 - (position + bit) : position + bit;

		if ((value >> bit) & 1)
			block[at >> 3] |= (unsigned char)(1 << (at & 7));
	}
}

/* five trits from their 8 bits, as the specification unpacks them */
static void astc_trits_unpacked(unsigned long bits, unsigned char trits[5])
{
	unsigned long c;

	if (((bits >> 2) & 7) == 7)
	{
		c = (((bits >> 5) & 7) << 2) | (bits & 3);
		trits[4] = 2;
		trits[3] = 2;
	}
	else
	{
		c = bits & 0x1f;
		if (((bits >> 5) & 3) == 3)
		{
			trits[4] = 2;
			trits[3] = (unsigned char)((bits >> 7) & 1);
		}
		else
		{
			trits[4] = (unsigned char)((bits >> 7) & 1);
			trits[3] = (unsigned char)((bits >> 5) & 3);
		}
	}
	if ((c & 3) == 3)
	{
		trits[2] = 2;
		trits[1] = (unsigned char)((c >> 4) & 1);
		trits[0] = (unsigned char)((((c >> 3) & 1) << 1) | ((c >> 2) & 1 & ~(c >> 3)));
	}
	else if (((c >> 2) & 3) == 3)
	{
		trits[2] = 2;
		trits[1] = 2;
		trits[0] = (unsigned char)(c & 3);
	}
	else
	{
		trits[2] = (unsigned char)((c >> 4) & 1);
		trits[1] = (unsigned char)((c >> 2) & 3);
		trits[0] = (unsigned char)((((c >> 1) & 1) << 1) | (c & 1 & ~(c >> 1)));
	}
}

/* pre-reversed 5-trit encodings so each 5-trit group writes one byte directly
at the top of the ASTC block (bits 127 down) */
static unsigned char astc_trit_packed_rev[243];
static BOOL astc_trit_packed_ready;

static void astc_trit_table_init(void)
{
	BOOL filled[243];
	unsigned long bits;

	if (astc_trit_packed_ready)
		return;
	memset(filled, 0, sizeof(filled));
	/* (the smallest bits for each five, so that a last group's unused
	trits, zero, need no bits) */
	for (bits = 0; bits < 256; bits++)
	{
		unsigned char trits[5];
		unsigned long index;

		astc_trits_unpacked(bits, trits);
		index = trits[0] + 3 * trits[1] + 9 * trits[2] + 27 * trits[3] + 81 * trits[4];
		if (!filled[index])
		{
			unsigned char rev = 0;
			unsigned long b;

			for (b = 0; b < 8; b++)
			{
				if ((bits >> b) & 1)
					rev |= (unsigned char)(1 << (7 - b));
			}
			filled[index] = TRUE;
			astc_trit_packed_rev[index] = rev;
		}
	}
	astc_trit_packed_ready = TRUE;
}

static unsigned int astc_bitreverse32(unsigned int v)
{
#if defined(__clang__)
#if __has_builtin(__builtin_bitreverse32)
	return __builtin_bitreverse32(v);
#endif
#endif
	v = ((v >> 1) & 0x55555555U) | ((v & 0x55555555U) << 1);
	v = ((v >> 2) & 0x33333333U) | ((v & 0x33333333U) << 2);
	v = ((v >> 4) & 0x0f0f0f0fU) | ((v & 0x0f0f0f0fU) << 4);
	v = ((v >> 8) & 0x00ff00ffU) | ((v & 0x00ff00ffU) << 8);
	return (v >> 16) | (v << 16);
}

/* the weights (0 to 2, count of them) as trits, packed five to 8 bits, the
last group with only the bits its trits need, from the block's top */
static void astc_trit_weights(unsigned char block[16], const unsigned char *weights, unsigned long count)
{
	unsigned long group;

	for (group = 0; group < count; group += 5)
	{
		unsigned long index = 0, scale = 1, trit, in_group = count - group < 5 ? count - group : 5;

		for (trit = 0; trit < in_group; trit++, scale *= 3)
			index += weights[group + trit] * scale;
		block[15 - group / 5] |= astc_trit_packed_rev[index];
	}
}

/* one DXT1 block as ASTC 4x4 (caller ensures astc_trit_table_init() ran once) */
static void dxt1_astc_block(const unsigned char *source, unsigned char block[16])
{
	unsigned long c0 = source[0] | ((unsigned long)source[1] << 8);
	unsigned long c1 = source[2] | ((unsigned long)source[3] << 8);
	unsigned int indices;
	unsigned long r0, g0, b0, r1, g1, b1;
	unsigned long endpoints[2][3], sums[2], channel, texel;
	unsigned char weights[32];
	BOOL four = c0 > c1, transparent, swap;

	/* (each index's weight from the first color: DXT's order is c0, c1,
	then the colors between) */
	static const unsigned char three_weights[4] = { 0, 2, 1, 0 };
	static const unsigned char three_weights_swap[4] = { 2, 0, 1, 0 };

	memcpy(&indices, source + 4, 4);
	r0 = expand5(c0 >> 11);
	g0 = expand6((c0 >> 5) & 0x3f);
	b0 = expand5(c0 & 0x1f);
	r1 = expand5(c1 >> 11);
	g1 = expand6((c1 >> 5) & 0x3f);
	b1 = expand5(c1 & 0x1f);
	if (four)
	{
		unsigned long long ep, lo64, hi64;
		unsigned int lo_i = indices & 0x55555555U;
		unsigned int hi_i = indices & 0xaaaaaaaaU;
		unsigned int w = (lo_i << 1) | (lo_i ^ (hi_i >> 1));
		unsigned long e0, e1, e2, e3, e4, e5;

		swap = (r1 + g1 + b1) < (r0 + g0 + b0);
		if (swap)
		{
			e0 = r1; e1 = r0; e2 = g1; e3 = g0; e4 = b1; e5 = b0;
			w = ~w;
		}
		else
		{
			e0 = r0; e1 = r1; e2 = g0; e3 = g1; e4 = b0; e5 = b1;
		}
		ep = (unsigned long long)e0 | ((unsigned long long)e1 << 8) |
			((unsigned long long)e2 << 16) | ((unsigned long long)e3 << 24) |
			((unsigned long long)e4 << 32) | ((unsigned long long)e5 << 40);
		lo64 = 0x00010042ULL | (ep << 17);
		/* ASTC 4-color weights: 2-bit map {0,3,1,2} then 32-bit bit-reverse
		(reverses both byte order 7..4 -> 12..15 and bits inside each byte). */
		hi64 = (unsigned long long)(e5 >> 7) | ((unsigned long long)astc_bitreverse32(w) << 32);
		memcpy(block, &lo64, 8);
		memcpy(block + 8, &hi64, 8);
		return;
	}

	/* any 2-bit texel index equal to 3 (0b11) sets the low bit of its pair */
	transparent = ((indices & (indices >> 1)) & 0x55555555U) != 0;
	if (!transparent)
	{
		const unsigned char *tw;
		unsigned long long ep, lo64, hi64;
		unsigned long e0, e1, e2, e3, e4, e5;
		unsigned int w32;

		swap = (r1 + g1 + b1) < (r0 + g0 + b0);
		if (swap)
		{
			e0 = r1; e1 = r0; e2 = g1; e3 = g0; e4 = b1; e5 = b0;
			tw = three_weights_swap;
		}
		else
		{
			e0 = r0; e1 = r1; e2 = g0; e3 = g1; e4 = b0; e5 = b1;
			tw = three_weights;
		}
		ep = (unsigned long long)e0 | ((unsigned long long)e1 << 8) |
			((unsigned long long)e2 << 16) | ((unsigned long long)e3 << 24) |
			((unsigned long long)e4 << 32) | ((unsigned long long)e5 << 40);
		lo64 = 0x00010051ULL | (ep << 17);
		w32 = (unsigned int)astc_trit_packed_rev[tw[indices >> 30]] |
			((unsigned int)astc_trit_packed_rev[
				tw[(indices >> 20) & 3] + 3 * tw[(indices >> 22) & 3] + 9 * tw[(indices >> 24) & 3] +
				27 * tw[(indices >> 26) & 3] + 81 * tw[(indices >> 28) & 3]] << 8) |
			((unsigned int)astc_trit_packed_rev[
				tw[(indices >> 10) & 3] + 3 * tw[(indices >> 12) & 3] + 9 * tw[(indices >> 14) & 3] +
				27 * tw[(indices >> 16) & 3] + 81 * tw[(indices >> 18) & 3]] << 16) |
			((unsigned int)astc_trit_packed_rev[
				tw[indices & 3] + 3 * tw[(indices >> 2) & 3] + 9 * tw[(indices >> 4) & 3] +
				27 * tw[(indices >> 6) & 3] + 81 * tw[(indices >> 8) & 3]] << 24);
		hi64 = (unsigned long long)(e5 >> 7) | ((unsigned long long)w32 << 32);
		memcpy(block, &lo64, 8);
		memcpy(block + 8, &hi64, 8);
		return;
	}

	endpoints[0][0] = r0; endpoints[0][1] = g0; endpoints[0][2] = b0;
	endpoints[1][0] = r1; endpoints[1][1] = g1; endpoints[1][2] = b1;
	memset(block, 0, 16);
	for (texel = 0; texel < 2; texel++)
	{
		sums[texel] = 0;
		for (channel = 0; channel < 3; channel++)
		{
			/* (7 bits: the nearest the decoder's bit replication gives) */
			endpoints[texel][channel] = ((endpoints[texel][channel] >> 1) << 1) | (endpoints[texel][channel] >> 7);
			sums[texel] += endpoints[texel][channel];
		}
	}
	/* (the decoder swaps the endpoints, and blends blue into the others,
	where the second's sum is less: the lesser comes first here instead) */
	swap = sums[1] < sums[0];
	for (texel = 0; texel < 16; texel++)
	{
		unsigned long index = (indices >> (texel * 2)) & 3;
		unsigned char weight = three_weights[index];

		if (index == 3)
			weight = 0;
		else if (swap)
			weight = (unsigned char)(2 - weight);
		weights[texel * 2] = weight;
		weights[texel * 2 + 1] = index != 3 ? 2 : 0;
	}
	/* the block mode (a 4x4 grid; trits on two planes), one partition, and its
	color endpoint mode (RGBA direct) */
	astc_bits(block, 0, 11, 0x451, FALSE);
	astc_bits(block, 13, 4, 12, FALSE);
	for (channel = 0; channel < 3; channel++)
	{
		astc_bits(block, 17 + channel * 14, 7, endpoints[swap][channel] >> 1, FALSE);
		astc_bits(block, 17 + (channel * 2 + 1) * 7, 7, endpoints[!swap][channel] >> 1, FALSE);
	}
	/* (alpha 0 at the first endpoint and 255 at the second, and on the
	second plane: the color component selector, below the weights) */
	astc_bits(block, 17 + 49, 7, 0x7f, FALSE);
	astc_bits(block, 128 - 52 - 2, 2, 3, FALSE);
	astc_trit_weights(block, weights, 32);
}

static void dxt1_astc_level(const unsigned char *source, unsigned long width, unsigned long height,
	unsigned char *blocks)
{
	unsigned long block, count = ((width + 3) / 4) * ((height + 3) / 4);

	astc_trit_table_init();
	for (block = 0; block < count; block++)
		dxt1_astc_block(source + block * 8, blocks + block * 16);
}
#endif
#endif

static GLenum compressed_format(unsigned char kind)
{
	switch (kind)
	{
	case _texel_dxt1: return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
	case _texel_dxt3: return GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
	default: return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
	}
}

/* ---------- upload */

/* debug.texture_dump_directory writes level 0 of every upload as a TGA, read back from GL */
static void texture_dump(GLenum target, const struct xgpu_texture_description *description)
{
#ifdef HALO_GLES
	/* ES cannot read textures back */
	(void)target;
	(void)description;
}
#else
	static unsigned long dump_index = 0;
	static unsigned long dump_config_at = (unsigned long)-1;
	static const char *directory = NULL;
	unsigned long width = description->width, height = description->height;
	unsigned char header[18];
	unsigned char *pixels;
	char path[512];
	FILE *file;

	if (dump_config_at != config_changes())
	{
		const char *configured = config_string("debug.texture_dump_directory");

		dump_config_at = config_changes();
		directory = (configured && *configured) ? configured : NULL;
	}
	if (!directory || target != GL_TEXTURE_2D)
		return;
	pixels = malloc(width * height * 4);
	if (!pixels)
		return;
	glGetTexImage(GL_TEXTURE_2D, 0, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
	snprintf(path, sizeof(path), "%s/tex%05lu_fmt%02x_%lux%lu.tga", directory, dump_index++,
		(unsigned)description->format, width, height);
	file = fopen(path, "wb");
	if (file)
	{
		memset(header, 0, sizeof(header));
		header[2] = 2;
		header[12] = (unsigned char)width; header[13] = (unsigned char)(width >> 8);
		header[14] = (unsigned char)height; header[15] = (unsigned char)(height >> 8);
		header[16] = 32; header[17] = 0x28;
		fwrite(header, 1, sizeof(header), file);
		fwrite(pixels, 4, width * height, file);
		fclose(file);
	}
	free(pixels);
}
#endif

/* ---------- Custom Edition channel orders

Halo PC keeps what some textures hold in other channels than the game reads
it from (enum custom_edition_channel_order): a model shader's multipurpose
masks, and a HUD meter's shape and fill order. The Custom Edition map
loading says which texels hold which order as they arrive
(port/linux/game/custom_edition_bitmaps.c), and textures made of them are
sampled with each channel taken from where Halo PC keeps it, which leaves
them as compressed as they were. Addresses stay listed until other texels
arrive there, which the loading also says, or the map goes; the game and the
renderer share a thread. */

/* for each order, the channel (red, green, blue, alpha) of the texels each
channel is sampled from */
static const unsigned char custom_edition_channel_sources[NUMBER_OF_CUSTOM_EDITION_CHANNEL_ORDERS][4] =
{
	{ 0, 1, 2, 3 },
	/* specular, self-illumination, color change and the auxiliary mask */
	{ 2, 1, 3, 0 },
	/* the fill order in color, the shape in alpha */
	{ 3, 3, 3, 0 },
	/* Explicit Xbox-order HUD artwork must not be converted per draw. */
	{ 0, 1, 2, 3 },
};

struct custom_edition_texels
{
	unsigned long address;
	unsigned char channel_order;
};

static struct custom_edition_texels *custom_edition_texels;
static unsigned long custom_edition_texel_count;
static unsigned long custom_edition_texel_capacity;

static int custom_edition_hud_meter_active;

void halo_custom_edition_hud_meter(int active)
{
	custom_edition_hud_meter_active = active;
}

/* the order of the texels at address */
static unsigned char custom_edition_texels_order(unsigned long address)
{
	unsigned long index;

	for (index = 0; index < custom_edition_texel_count; index++)
	{
		if (custom_edition_texels[index].address == address)
			return custom_edition_texels[index].channel_order;
	}
	return _custom_edition_channels_xbox;
}

void halo_custom_edition_texels_channels(const void *texels, unsigned char channel_order)
{
	unsigned long address = (unsigned long)texels;
	unsigned long index;

	if (channel_order >= NUMBER_OF_CUSTOM_EDITION_CHANNEL_ORDERS)
		channel_order = _custom_edition_channels_xbox;
	for (index = 0; index < custom_edition_texel_count && custom_edition_texels[index].address != address; index++)
	{
	}
	if (index < custom_edition_texel_count)
	{
		if (channel_order == _custom_edition_channels_xbox)
			custom_edition_texels[index] = custom_edition_texels[--custom_edition_texel_count];
		else
			custom_edition_texels[index].channel_order = channel_order;
	}
	else if (channel_order != _custom_edition_channels_xbox)
	{
		if (custom_edition_texel_count == custom_edition_texel_capacity)
		{
			unsigned long capacity = custom_edition_texel_capacity ? custom_edition_texel_capacity * 2 : 64;
			struct custom_edition_texels *grown = realloc(custom_edition_texels, capacity * sizeof(*grown));

			if (!grown)
			{
				platform_log("no memory to list the texels at %08lx: they are sampled in Halo PC's channel order",
					address);
				return;
			}
			custom_edition_texels = grown;
			custom_edition_texel_capacity = capacity;
		}
		custom_edition_texels[custom_edition_texel_count].address = address;
		custom_edition_texels[custom_edition_texel_count].channel_order = channel_order;
		custom_edition_texel_count++;
	}
}

void halo_custom_edition_texels_forget(void)
{
	custom_edition_hud_meter_active = 0;
	free(custom_edition_texels);
	custom_edition_texels = NULL;
	custom_edition_texel_count = 0;
	custom_edition_texel_capacity = 0;
}


#define UPLOAD_SCRATCH_MAX_KEEP (4UL * 1024UL * 1024UL)

static void *upload_scratch;
static unsigned long upload_scratch_bytes;

static void *upload_scratch_acquire(unsigned long bytes)
{
	void *grown;

	if (!bytes)
		return NULL;
	if (bytes <= upload_scratch_bytes)
		return upload_scratch;
	if (bytes > UPLOAD_SCRATCH_MAX_KEEP)
		return malloc(bytes);
	grown = realloc(upload_scratch, bytes);
	if (!grown)
		return NULL;
	upload_scratch = grown;
	upload_scratch_bytes = bytes;
	return grown;
}

static void upload_scratch_release(void *buffer)
{
	if (buffer && buffer != upload_scratch)
		free(buffer);
}

enum upload_pixel_format
{
	_upload_rgba8,
	_upload_rgb565,
	_upload_r8,
	_upload_rg8
};

struct upload_plan
{
	unsigned char kind;
	unsigned char upload_fmt;
	unsigned long face_count;
	unsigned long face_size;
	unsigned long levels;
	unsigned long bytes_per_texel;
	GLenum internal_format;
	GLenum gl_format;
	GLenum gl_type;
	BOOL decode_compressed;
	BOOL use_astc;
	BOOL direct_compressed;
	BOOL use_storage;
};

static unsigned long upload_plan_decoded_level_bytes(const struct upload_plan *plan,
	const struct xgpu_texture_description *description, unsigned long level)
{
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);

	if (plan->use_astc)
		return ((width + 3) / 4) * ((height + 3) / 4) * 16;
	return width * height * depth * plan->bytes_per_texel;
}

static void upload_plan_build(struct upload_plan *plan, GLenum target,
	const struct xgpu_texture_description *description, unsigned char channel_order)
{
	struct format_information information = format_information(description->format);
	unsigned long max_dim = description->width > description->height ? description->width : description->height;
	unsigned long max_levels;

	memset(plan, 0, sizeof(*plan));
	plan->kind = information.kind;
	plan->upload_fmt = _upload_rgba8;
	plan->face_count = description->cube_map ? 6 : 1;
	plan->face_size = xgpu_texture_face_size(description);
	if (target == GL_TEXTURE_3D && description->depth > max_dim)
		max_dim = description->depth;
	max_levels = floor_log2(max_dim) + 1;
	plan->levels = description->levels < max_levels ? description->levels : max_levels;
	plan->bytes_per_texel = sizeof(unsigned long);

#ifdef HALO_GLES
	plan->decode_compressed = description->compressed && !xgpu_capabilities.s3tc;
#endif
#ifdef HALO_ANDROID
	/* (DXT1 as ASTC 4x4, its bits moved instead of decoded: dxt1_astc_block) */
	if (plan->decode_compressed && information.kind == _texel_dxt1 && target != GL_TEXTURE_3D &&
		xgpu_capabilities.astc)
	{
		static unsigned long astc_config_at = (unsigned long)-1;
		static BOOL astc_enabled;

		if (astc_config_at != config_changes())
		{
			astc_config_at = config_changes();
			astc_enabled = config_boolean("display.dxt1_astc") != 0;
		}
		if (astc_enabled)
		{
			plan->use_astc = TRUE;
			plan->decode_compressed = FALSE;
		}
	}
#endif
#ifdef HALO_WEB
	/* WebGL's S3TC takes 2D textures whose sides are multiples of 4; and a
	texture whose channels are where Halo PC keeps them is decoded, to put
	them in order (WebGL 2 has no texture swizzle) */
	plan->decode_compressed |= description->compressed &&
		(target == GL_TEXTURE_3D || (description->width & 3) || (description->height & 3) ||
			channel_order != _custom_edition_channels_xbox);
	if (!description->compressed && information.kind == _texel_r5g6b5 &&
		channel_order == _custom_edition_channels_xbox)
	{
		plan->upload_fmt = _upload_rgb565;
		plan->bytes_per_texel = 2;
	}
#else
	(void)channel_order;
	if (!description->compressed)
	{
		if (information.kind == _texel_r5g6b5)
		{
			plan->upload_fmt = _upload_rgb565;
			plan->bytes_per_texel = 2;
		}
		else if (information.kind == _texel_l8 || information.kind == _texel_al8 || information.kind == _texel_a8)
		{
			plan->upload_fmt = _upload_r8;
			plan->bytes_per_texel = 1;
		}
		else if (information.kind == _texel_a8l8)
		{
			plan->upload_fmt = _upload_rg8;
			plan->bytes_per_texel = 2;
		}
	}
#endif
	plan->direct_compressed = description->compressed && !plan->decode_compressed && !plan->use_astc;
	if (plan->use_astc)
	{
#ifdef HALO_ANDROID
		plan->internal_format = GL_COMPRESSED_RGBA_ASTC_4x4_KHR;
#endif
		plan->use_storage = !(description->cube_map && description->width != description->height);
	}
	else if (plan->direct_compressed)
	{
		plan->internal_format = compressed_format(information.kind);
#ifdef HALO_GLES
		/* WebGL 2 and legacy ES 2.0 S3TC extension drivers reject S3TC in texStorage2D. */
		plan->use_storage = FALSE;
#else
		plan->use_storage = target != GL_TEXTURE_3D &&
			!(description->cube_map && description->width != description->height);
#endif
	}
	else
	{
		if (plan->upload_fmt == _upload_rgb565)
		{
			plan->internal_format = GL_RGB565;
			plan->gl_format = GL_RGB;
			plan->gl_type = GL_UNSIGNED_SHORT_5_6_5;
		}
		else if (plan->upload_fmt == _upload_r8)
		{
			plan->internal_format = GL_R8;
			plan->gl_format = GL_RED;
			plan->gl_type = GL_UNSIGNED_BYTE;
		}
		else if (plan->upload_fmt == _upload_rg8)
		{
			plan->internal_format = GL_RG8;
			plan->gl_format = GL_RG;
			plan->gl_type = GL_UNSIGNED_BYTE;
		}
		else
		{
			plan->internal_format = GL_RGBA8;
			plan->gl_format = GL_RGBA;
			plan->gl_type = GL_UNSIGNED_BYTE;
		}
		plan->use_storage = !(description->cube_map && description->width != description->height);
	}
}

static void upload_begin_gl(GLuint texture, GLenum target, const struct xgpu_texture_description *description,
	const struct upload_plan *plan, unsigned char channel_order)
{
	glBindTexture(target, texture);
	xgpu_gl_state_invalidate();
#ifndef HALO_WEB
	{
		GLint channels[4] = { GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA };

		if (plan->upload_fmt == _upload_r8)
		{
			if (plan->kind == _texel_l8)
			{
				channels[0] = GL_RED; channels[1] = GL_RED; channels[2] = GL_RED; channels[3] = GL_ONE;
			}
			else if (plan->kind == _texel_al8)
			{
				channels[0] = GL_RED; channels[1] = GL_RED; channels[2] = GL_RED; channels[3] = GL_RED;
			}
			else
			{
				channels[0] = GL_ONE; channels[1] = GL_ONE; channels[2] = GL_ONE; channels[3] = GL_RED;
			}
		}
		else if (plan->upload_fmt == _upload_rg8)
		{
			channels[0] = GL_RED; channels[1] = GL_RED; channels[2] = GL_RED; channels[3] = GL_GREEN;
		}
		if (channel_order != _custom_edition_channels_xbox)
		{
			GLint stored[4] = { channels[0], channels[1], channels[2], channels[3] };
			unsigned long channel;

			for (channel = 0; channel < 4; channel++)
				channels[channel] = stored[custom_edition_channel_sources[channel_order][channel]];
		}
		/* texture is always a freshly allocated name whose default swizzle is R,G,B,A */
		if (channels[0] != GL_RED || channels[1] != GL_GREEN ||
			channels[2] != GL_BLUE || channels[3] != GL_ALPHA)
		{
			glTexParameteri(target, GL_TEXTURE_SWIZZLE_R, channels[0]);
			glTexParameteri(target, GL_TEXTURE_SWIZZLE_G, channels[1]);
			glTexParameteri(target, GL_TEXTURE_SWIZZLE_B, channels[2]);
			glTexParameteri(target, GL_TEXTURE_SWIZZLE_A, channels[3]);
		}
	}
#else
	(void)channel_order;
#endif
	if (!plan->direct_compressed && !plan->use_astc)
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, (GLint)plan->levels - 1);
	if (plan->use_storage)
	{
		if (target == GL_TEXTURE_3D)
			glTexStorage3D(target, (GLsizei)plan->levels, plan->internal_format,
				(GLsizei)description->width, (GLsizei)description->height, (GLsizei)description->depth);
		else
			glTexStorage2D(target, (GLsizei)plan->levels, plan->internal_format,
				(GLsizei)description->width, (GLsizei)description->height);
	}
}

/* Decode one face/level into dst. */
static BOOL upload_decode_level(const struct upload_plan *plan,
	const struct xgpu_texture_description *description, unsigned long level,
	const unsigned char *source, const D3DCOLOR *palette, unsigned char channel_order,
	unsigned char *dst)
{
	unsigned long width = level_dimension(description->width, level);
	unsigned long height = level_dimension(description->height, level);
	unsigned long depth = level_dimension(description->depth, level);

	if (plan->use_astc)
	{
#ifdef HALO_ANDROID
		dxt1_astc_level(source, width, height, dst);
#else
		(void)width; (void)height; (void)source; (void)dst;
#endif
		return TRUE;
	}
	if (plan->upload_fmt == _upload_r8)
	{
		decode_level_8(description, level, source, dst);
		return TRUE;
	}
	if (plan->upload_fmt == _upload_rg8 || plan->upload_fmt == _upload_rgb565)
	{
		decode_level_16(description, level, source, (unsigned short *)dst);
		return TRUE;
	}
#ifdef HALO_GLES
	if (plan->decode_compressed)
		dxt_decode_level(plan->kind, source, width, height, depth, (unsigned long *)dst);
	else
#endif
	if (!decode_level(description, level, source, palette, (unsigned long *)dst))
		return FALSE;
#ifdef HALO_WEB
	if (channel_order != _custom_edition_channels_xbox)
	{
		unsigned long *converted = (unsigned long *)dst;
		unsigned long texel, count = width * height * depth;

		for (texel = 0; texel < count; texel++)
		{
			unsigned long value = converted[texel];
			unsigned long stored[4];
			unsigned long channel;

			stored[0] = value & 0xffUL;
			stored[1] = (value >> 8) & 0xffUL;
			stored[2] = (value >> 16) & 0xffUL;
			stored[3] = (value >> 24) & 0xffUL;
			converted[texel] = 0;
			for (channel = 0; channel < 4; channel++)
				converted[texel] |= stored[custom_edition_channel_sources[channel_order][channel]] << (8 * channel);
		}
	}
#else
	(void)channel_order;
#endif
	return TRUE;
}

static void upload_submit_level(GLenum image_target, GLenum target, const struct upload_plan *plan,
	unsigned long level, GLsizei width, GLsizei height, GLsizei depth, GLsizei byte_count,
	const void *data)
{
	if (plan->use_astc || plan->direct_compressed)
	{
		if (target == GL_TEXTURE_3D)
			glCompressedTexImage3D(image_target, (GLint)level, plan->internal_format, width, height, depth, 0,
				byte_count, data);
		else if (plan->use_storage)
			glCompressedTexSubImage2D(image_target, (GLint)level, 0, 0, width, height,
				plan->internal_format, byte_count, data);
		else
			glCompressedTexImage2D(image_target, (GLint)level, plan->internal_format, width, height, 0,
				byte_count, data);
	}
	else
	{
		unsigned long row_bytes = (unsigned long)width * plan->bytes_per_texel;
		GLint level_align = (row_bytes & 3) == 0 ? 4 : (row_bytes & 1) == 0 ? 2 : 1;

		if (level_align != 4)
			glPixelStorei(GL_UNPACK_ALIGNMENT, level_align);
		if (target == GL_TEXTURE_3D)
		{
			if (plan->use_storage)
				glTexSubImage3D(image_target, (GLint)level, 0, 0, 0, width, height, depth,
					plan->gl_format, plan->gl_type, data);
			else
				glTexImage3D(image_target, (GLint)level, (GLint)plan->internal_format, width, height, depth, 0,
					plan->gl_format, plan->gl_type, data);
		}
		else if (plan->use_storage)
		{
			glTexSubImage2D(image_target, (GLint)level, 0, 0, width, height,
				plan->gl_format, plan->gl_type, data);
		}
		else
		{
			glTexImage2D(image_target, (GLint)level, (GLint)plan->internal_format, width, height, 0,
				plan->gl_format, plan->gl_type, data);
		}
		if (level_align != 4)
			glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	}
}

static void upload(GLuint texture, GLenum target, const struct xgpu_texture_description *description,
	const unsigned char *base, const D3DCOLOR *palette, unsigned char channel_order)
{
	struct upload_plan plan;
	unsigned char *scratch = NULL;
	unsigned long face, level;

	upload_plan_build(&plan, target, description, channel_order);
	if (!plan.direct_compressed)
	{
		unsigned long level0_bytes = upload_plan_decoded_level_bytes(&plan, description, 0);

		scratch = upload_scratch_acquire(level0_bytes);
		if (!scratch)
		{
			platform_log("textures: no memory to convert a %lux%lux%lu texture; it is not drawn",
				description->width, description->height, description->depth);
			return;
		}
	}
	upload_begin_gl(texture, target, description, &plan, channel_order);
	for (face = 0; face < plan.face_count; face++)
	{
		GLenum image_target = description->cube_map ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : target;
		const unsigned char *source = base + face * plan.face_size;

		for (level = 0; level < plan.levels; level++)
		{
			unsigned long current_bytes = level_bytes(description, level);
			GLsizei width = (GLsizei)level_dimension(description->width, level);
			GLsizei height = (GLsizei)level_dimension(description->height, level);
			GLsizei depth = (GLsizei)level_dimension(description->depth, level);

			if (plan.direct_compressed)
			{
				upload_submit_level(image_target, target, &plan, level, width, height, depth,
					(GLsizei)current_bytes, source);
			}
			else
			{
				unsigned long dst_bytes = upload_plan_decoded_level_bytes(&plan, description, level);

				if (!upload_decode_level(&plan, description, level, source, palette, channel_order, scratch))
				{
					platform_log("textures: no memory to convert a %lux%lux%lu texture; it is not drawn",
						description->width, description->height, description->depth);
					upload_scratch_release(scratch);
					return;
				}
				upload_submit_level(image_target, target, &plan, level, width, height, depth,
					(GLsizei)dst_bytes, scratch);
			}
			source += current_bytes;
		}
	}
	upload_scratch_release(scratch);
	texture_dump(target, description);
}

/* MCC bounded immutable upload. The original guest-memory uploader above
 * remains unchanged; native format decoding is shared, ownership is separate. */
BOOL xgpu_mcc_texture_upload(GLuint texture, GLenum target, const struct xgpu_texture_description *description,
	void const *pixels, unsigned long bytes, const D3DCOLOR *palette)
{
	const unsigned char *base = pixels;
	struct format_information information = format_information(description->format);
	unsigned long face_count = description->cube_map ? 6 : 1;
	unsigned long face_size = xgpu_texture_face_size(description);
	unsigned long largest = description->width * description->height * description->depth;
	BOOL decode_compressed = FALSE;
	unsigned long *converted;
	unsigned long face, level;
	GLenum gl_error;
	GLint maximum;
	/* MCC effects can use a 15360-pixel strip. Keep the legacy texture cache's
	 * size policy unchanged; this entry point owns only checked MCC pixels. */
	if (!base || !description->width || !description->height || !description->depth ||
		description->width > 16384 || description->height > 16384 || description->depth > 512 ||
		(description->depth > 1 && (description->width > 512 || description->height > 512)) ||
		!description->levels || description->levels > 14 || !face_size || face_size > bytes / face_count ||
		information.kind == _texel_unknown) return FALSE;
	glGetIntegerv(target == GL_TEXTURE_CUBE_MAP ? GL_MAX_CUBE_MAP_TEXTURE_SIZE :
		target == GL_TEXTURE_3D ? GL_MAX_3D_TEXTURE_SIZE : GL_MAX_TEXTURE_SIZE, &maximum);
	if (maximum <= 0 || description->width > (unsigned long)maximum ||
		description->height > (unsigned long)maximum || description->depth > (unsigned long)maximum) {
		platform_log("mcc textures: %lux%lux%lu exceeds this GPU's %d-texel limit",
			description->width,description->height,description->depth,maximum);
		return FALSE;
	}
	/* Account for this upload's errors independently of earlier rendering. */
	gl_error = glGetError();
	if (gl_error != GL_NO_ERROR)
		platform_log("mcc textures: prior GL error %lx", (unsigned long)gl_error);

#ifdef HALO_GLES
	decode_compressed = description->compressed && !xgpu_capabilities.s3tc;
#endif
#ifdef HALO_WEB
	/* WebGL S3TC accepts only 2D faces with block-aligned dimensions.
	 * Decode other MCC shapes before uploading them as ordinary RGBA. */
	decode_compressed |= description->compressed &&
		(target == GL_TEXTURE_3D || (description->width & 3) || (description->height & 3));
#endif
	converted = description->compressed && !decode_compressed ? NULL : malloc(largest * sizeof(unsigned long));
	if (!converted && !(description->compressed && !decode_compressed))
	{
		platform_log("mcc textures: no memory to convert a %lux%lux%lu texture; it is not drawn",
			description->width, description->height, description->depth);
		return FALSE;
	}
	glBindTexture(target, texture);
	xgpu_gl_state_invalidate();
#ifndef HALO_WEB
	glTexParameteri(target, GL_TEXTURE_SWIZZLE_R, GL_RED);
	glTexParameteri(target, GL_TEXTURE_SWIZZLE_G, GL_GREEN);
	glTexParameteri(target, GL_TEXTURE_SWIZZLE_B, GL_BLUE);
	glTexParameteri(target, GL_TEXTURE_SWIZZLE_A, GL_ALPHA);
#endif
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, (GLint)description->levels - 1);
	for (face = 0; face < face_count; face++)
	{
		GLenum image_target = description->cube_map ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + face : target;
		const unsigned char *source = base + face * face_size;

		for (level = 0; level < description->levels; level++)
		{
			unsigned long current_bytes = level_bytes(description, level);
			GLsizei width = (GLsizei)level_dimension(description->width, level);
			GLsizei height = (GLsizei)level_dimension(description->height, level);
			GLsizei depth = (GLsizei)level_dimension(description->depth, level);

			if (description->compressed && !decode_compressed)
			{
				if (target == GL_TEXTURE_3D)
					glCompressedTexImage3D(image_target, (GLint)level, compressed_format(information.kind), width, height, depth, 0,
						(GLsizei)current_bytes, source);
				else
					glCompressedTexImage2D(image_target, (GLint)level, compressed_format(information.kind), width, height, 0,
						(GLsizei)current_bytes, source);
			}
			else
			{
#ifdef HALO_GLES
				if (decode_compressed)
					dxt_decode_level(information.kind, source, (unsigned long)width, (unsigned long)height,
						(unsigned long)depth, converted);
				else
#endif
				if (!decode_level(description, level, source, palette, converted))
				{
					platform_log("mcc textures: no memory to convert a %lux%lux%lu texture; it is not drawn",
						description->width, description->height, description->depth);
					free(converted);
					return FALSE;
				}
				if (target == GL_TEXTURE_3D)
					glTexImage3D(image_target, (GLint)level, GL_RGBA8, width, height, depth, 0, GL_RGBA, GL_UNSIGNED_BYTE, converted);
				else
					glTexImage2D(image_target, (GLint)level, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, converted);
			}
			source += current_bytes;
		}
	}
	free(converted);
	gl_error = glGetError();
	if (gl_error != GL_NO_ERROR) {
		platform_log("mcc textures: upload failed, GL error %lx", (unsigned long)gl_error);
		return FALSE;
	}
	texture_dump(target, description);
	return TRUE;
}

/* ---------- cache */

struct texture_entry
{
	struct texture_entry *next;
	DWORD data, format_word, size_word;
	unsigned long palette_hash;
	GLuint texture;
	GLenum target;
	struct xgpu_texture_description description;
	unsigned long address, size;
	unsigned long generation;
	unsigned long last_used_frame;
	/* the high-res HUD texture drawn in its place (hud_hires.h), or -1 */
	long override;
	GLuint hud_upscale;
	unsigned long hud_upscale_levels;
	BOOL hud_upscale_checked;
	/* the newest generation of its pages (memory_watch_generation) as of the
	memory watch serial read before it was found: the same while no watched
	page has been written since (0: never found) */
	unsigned long watched_serial, watched_generation;
#ifdef HALO_ANDROID
	const void *ce_resource;
#endif
};

#define TEXTURE_BUCKET_COUNT 4096
#define TEXTURE_SWEEP_SECONDS 10
#define TEXTURE_IDLE_SECONDS 30
#define TEXTURE_SWEEP_COUNT (TEXTURE_IDLE_SECONDS / TEXTURE_SWEEP_SECONDS)
#define MAXIMUM_PALETTE_VARIANTS 8

static struct texture_entry *texture_buckets[TEXTURE_BUCKET_COUNT];

/* Draws mostly bind the textures the draws before them bound. A lookup of a
texture that is not palettized is remembered with the memory watch serial it
started at: while no watched page has been written since, and no texture
has been dropped, the same lookup finds the same current texture. */
#define RECENT_TEXTURE_COUNT 512

static struct
{
	DWORD data, format_word, size_word;
	struct texture_entry *entry;
	unsigned long watch_serial;
	unsigned long drop_serial;
#ifdef HALO_ANDROID
	const void *ce_resource;
#endif
} recent_textures[RECENT_TEXTURE_COUNT];
static unsigned long texture_drop_serial = 1;
static unsigned long texture_frame = 0;
/* the frame of each of the last sweeps, a sweep apart, and when the next
is due */
static unsigned long texture_sweep_frames[TEXTURE_SWEEP_COUNT];
static unsigned long texture_sweep_count = 0;
static Uint64 texture_next_sweep = 0;
/* Guest-memory range owned by xbox_texture_cache.c: entries inside this range
are freed explicitly on cache eviction or map flush rather than by the 30-second
idle sweep, so pre-uploaded and backtracked map textures stay GPU-resident. */
static unsigned long texture_sweep_resident_base = 0;
static unsigned long texture_sweep_resident_size = 0;
static BOOL texture_preuploading = FALSE;
/* Batch glGenTextures calls: drivers with a threaded GL command queue stall
synchronously per glGenTextures(1) call (~0.33 ms/call on NVIDIA). */
#define TEXTURE_NAME_POOL_SIZE 1024
static GLuint texture_name_pool[TEXTURE_NAME_POOL_SIZE];
static unsigned long texture_name_pool_count = 0;

static GLuint texture_name_alloc(void)
{
	if (!texture_name_pool_count)
	{
		unsigned long pool_index;

		memset(texture_name_pool, 0, sizeof(texture_name_pool));
		glGenTextures(TEXTURE_NAME_POOL_SIZE, texture_name_pool);
		for (pool_index = 0; pool_index < TEXTURE_NAME_POOL_SIZE && texture_name_pool[pool_index]; pool_index++)
		{
		}
		texture_name_pool_count = pool_index;
	}
	return texture_name_pool_count ? texture_name_pool[--texture_name_pool_count] : 0;
}

/* (every bit of the three mixed into the top ones: textures are aligned,
and few sizes and formats are common) */
static unsigned long bucket_index(DWORD data, DWORD format_word, DWORD size_word)
{
	unsigned long hash = (unsigned long)data * 2654435761UL ^ (unsigned long)format_word * 2246822519UL ^
		(unsigned long)size_word * 3266489917UL;

	return ((hash & 0xffffffffUL) >> 20) % TEXTURE_BUCKET_COUNT;
}

/* palettized textures are cached per palette contents: the game rewrites
palettes freely, and often cycles a texture through a few of them */
static unsigned long palette_hash(const D3DCOLOR *palette)
{
	unsigned long hash = 2166136261UL, index;

	if (!palette)
		return 0;
	for (index = 0; index < 256; index++)
		hash = (hash ^ palette[index]) * 16777619UL;
	return hash ? hash : 1;
}

#ifdef HALO_ANDROID
void android_ce_texture_gpu_forget(const void *resource)
{
	const DWORD *header = resource;
	struct texture_entry **link = &texture_buckets[bucket_index(header[1], header[3], header[4])];

	while (*link)
	{
		struct texture_entry *entry = *link;
		if (entry->ce_resource == resource)
		{
			*link = entry->next;
			glDeleteTextures(1, &entry->texture);
			if (entry->hud_upscale)
				glDeleteTextures(1, &entry->hud_upscale);
			texture_drop_serial++;
			free(entry);
		}
		else
			link = &entry->next;
	}
	xgpu_gl_state_invalidate();
}
#endif

static BOOL texture_entry_pixels_valid(const struct texture_entry *entry)
{
#ifdef HALO_ANDROID
	/* Registration and the allocation-length check at creation admit these
	 * pixels. Their owner removes the GPU entry before freeing the storage. */
	if (entry->ce_resource)
		return entry->size != 0;
#endif
	return platform_is_contiguous((void *)entry->address) &&
		platform_is_contiguous((void *)(entry->address + entry->size - 1));
}
/* display.high_res_hud, read again only when a setting changes: it is asked
at every bind, and config_boolean takes the settings' lock and looks the name
up among them all */
static BOOL high_res_hud(void)
{
	static unsigned long read_at = (unsigned long)-1;
	static BOOL enabled;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		enabled = config_boolean("display.high_res_hud") != 0;
	}
	return enabled;
}

/* an entry's GL texture and description: its replacement's, if it has one,
with the bitmap's own size (which its coordinates are in) */
static GLuint texture_entry_result(struct texture_entry *entry, GLenum *target,
	struct xgpu_texture_description *description)
{
	*target = entry->target;
	*description = entry->description;
	/* (the high-res text's atlas, for its placeholder bitmap: text_hires.h) */
	{
		GLuint atlas = text_hires_atlas_texture(entry->data);

		if (atlas)
		{
			description->levels = 1;
			return atlas;
		}
	}
	/* (a menu's bitmap: menu_files.h) */
	{
		unsigned long levels;
		GLuint art = menu_art_texture(entry->data, &levels);

		if (art)
		{
			description->levels = levels;
			description->hires = TRUE;
			return art;
		}
	}
	/* (a high-res texture drawn for some sprites, for the placeholder the
	game draws them from: hud_hires.h) */
	{
		GLuint texture = hud_hires_placeholder_texture(entry->data, &description->levels);

		if (texture)
		{
			description->hires = TRUE;
			return texture;
		}
	}
	if (entry->override >= 0)
	{
		GLuint texture = hud_hires_override_texture(entry->override, &description->levels);

		if (texture)
		{
			description->hires = TRUE;
			description->hires_coverage = hud_hires_override_coverage(entry->override);
			description->hires_point_threshold = hud_hires_override_point_threshold(entry->override);
			return texture;
		}
	}
	/* These sheets keep the map's art and coordinates. Decode through the
	 * normal format reader; the HUD module owns only the interpolation. */
	if (high_res_hud())
	{
		if (!entry->hud_upscale_checked)
		{
			long kind = hud_hires_upscale_at(entry->address, entry->description.width, entry->description.height);

			entry->hud_upscale_checked = TRUE;
			/* Verified stock CE sheets also include compressed and 512-pixel atlases. */
			if (entry->size && (!entry->description.compressed || kind == 4) && entry->target == GL_TEXTURE_2D &&
				format_information(entry->description.format).kind != _texel_p8 &&
				entry->description.width <= (kind == 4 ? 512 : 256) &&
				entry->description.height <= (kind == 4 ? 512 : 256) &&
				kind &&
				custom_edition_texels_order(entry->address) == _custom_edition_channels_xbox &&
				texture_entry_pixels_valid(entry))
			{
				unsigned long *pixels = malloc(entry->description.width * entry->description.height * 4);

				if (pixels)
				{
					BOOL decoded;

					if (entry->description.compressed)
					{
						dxt_decode_level(format_information(entry->description.format).kind,
							(const unsigned char *)entry->address,
							entry->description.width, entry->description.height, 1, pixels);
						decoded = TRUE;
					}
					else
					{
						decoded = decode_level(&entry->description, 0,
							(const unsigned char *)entry->address, NULL, pixels);
					}
					if (decoded)
					{
						/* hud_hires_upscale_texture expects BGRA bytes */
						unsigned long count = entry->description.width * entry->description.height;
						unsigned long px;

						for (px = 0; px < count; px++)
							pixels[px] = bgra_to_rgba(pixels[px]);
						entry->hud_upscale = hud_hires_upscale_texture((const unsigned char *)pixels,
							entry->description.width, entry->description.height, kind, &entry->hud_upscale_levels);
					}
				}
				free(pixels);
			}
		}
		if (entry->hud_upscale)
		{
			description->hires = TRUE;
			description->levels = entry->hud_upscale_levels;
			return entry->hud_upscale;
		}
	}
	/* Mixed-use CE sheets stay raw for ordinary artwork. Only a meter draw
	reads their alpha as the threshold and red as the shape. Replacements
	and sheets already converted above keep their existing channel order. */
	description->ce_meter_channels = custom_edition_hud_meter_active &&
		custom_edition_texels_order(entry->address) == _custom_edition_channels_xbox;
	return entry->texture;
}

GLuint xgpu_texture_get(const DWORD *resource, const D3DCOLOR *palette, GLenum *target,
	struct xgpu_texture_description *description)
{
	GLuint mcc_texture;
	DWORD data, format_word, size_word;
	struct texture_entry **bucket;
	struct texture_entry *entry;
	unsigned long generation;
	BOOL palettized;
	unsigned long hash;

	struct texture_entry *oldest_variant = NULL;
	unsigned long variant_count = 0;
	static int no_cache = -1;
	static int texture_log = -1;
	unsigned long recent;
	unsigned long watch_serial;
	BOOL created_entry = FALSE;
#ifdef HALO_ANDROID
	unsigned long ce_bytes;
	const void *ce_pixels;
	const void *ce_resource;
#endif

	/* Registered MCC headers bypass the native texture and memory-watch caches. */
	if (xgpu_mcc_texture_get(resource, palette, &mcc_texture, target, description))
		return mcc_texture;
	data = resource[1]; format_word = resource[3]; size_word = resource[4];
	bucket = &texture_buckets[bucket_index(data, format_word, size_word)];
	palettized = ((format_word & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT) == 0x0b;
	hash = palettized ? palette_hash(palette) : 0;
	recent = bucket_index(data, format_word, size_word) % RECENT_TEXTURE_COUNT;
	watch_serial = memory_watch_serial();
#ifdef HALO_ANDROID
	ce_pixels = android_texture_fixes ? android_ce_texture_pixels(resource, &ce_bytes) : NULL;
	ce_resource = ce_pixels ? resource : NULL;
#endif

	/* (a texture that is not palettized has the one entry, until one is
	dropped: remembered, a page written since only means checking it) */
	entry = NULL;
	if (!palettized && recent_textures[recent].entry && recent_textures[recent].data == data &&
#ifdef HALO_ANDROID
		recent_textures[recent].ce_resource == ce_resource &&
#endif
		recent_textures[recent].format_word == format_word && recent_textures[recent].size_word == size_word &&
		recent_textures[recent].drop_serial == texture_drop_serial)
	{
		entry = recent_textures[recent].entry;
		if (recent_textures[recent].watch_serial == watch_serial)
		{
			entry->last_used_frame = texture_frame;
			return texture_preuploading ? entry->texture : texture_entry_result(entry, target, description);
		}
	}

	if (!entry)
	{
		for (entry = *bucket; entry; entry = entry->next)
		{
			if (entry->data == data && entry->format_word == format_word && entry->size_word == size_word)
			{
#ifdef HALO_ANDROID
				if (entry->ce_resource != ce_resource)
					continue;
#endif
				if (entry->palette_hash == hash)
					break;
				variant_count++;
				if (!oldest_variant || entry->last_used_frame < oldest_variant->last_used_frame)
					oldest_variant = entry;
			}
		}
	}
	if (!entry && variant_count >= MAXIMUM_PALETTE_VARIANTS)
	{
		/* a palette that keeps changing reuses the stalest copy */
		entry = oldest_variant;
		entry->palette_hash = hash;
		entry->generation = 0;
	}
	if (!entry)
	{
		entry = calloc(1, sizeof(*entry));
		if (!entry)
		{
			xgpu_texture_describe(format_word, size_word, description);
			*target = GL_TEXTURE_2D;
			return 0;
		}
		entry->data = data;
		entry->format_word = format_word;
		entry->size_word = size_word;
		entry->palette_hash = hash;
		xgpu_texture_describe(format_word, size_word, &entry->description);
		entry->target = entry->description.cube_map ? GL_TEXTURE_CUBE_MAP :
			entry->description.depth > 1 ? GL_TEXTURE_3D : GL_TEXTURE_2D;
		entry->address = (unsigned long)PLATFORM_PHYSICAL_TO_VIRTUAL(data);
		/* (a size beyond D3DDevice_GetDeviceCaps' is never uploaded: its
		byte counts would not fit in 32 bits) */
		entry->size = texture_size_supported(&entry->description) ?
			xgpu_texture_face_size(&entry->description) * (entry->description.cube_map ? 6 : 1) : 0;
#ifdef HALO_ANDROID
		entry->ce_resource = ce_resource;
		if (ce_resource)
		{
			entry->address = (unsigned long)ce_pixels;
			if (entry->size > ce_bytes)
				entry->size = 0;
		}
#endif
		if (!entry->size)
		{
			platform_log("textures: a %lux%lux%lu texture is larger than the device takes; it is not drawn",
				entry->description.width, entry->description.height, entry->description.depth);
		}
		entry->generation = 0;
		entry->override = -1;
		entry->texture = texture_name_alloc();
		entry->next = *bucket;
		*bucket = entry;
		created_entry = TRUE;
	}

	if (no_cache < 0)
		no_cache = config_boolean("debug.texture_no_cache");
	/* (its pages' newest generation, found again only once a watched page
	has been written: a large texture's pages, scanned for every draw that
	bound it, were much of a frame with many objects) */
#ifdef HALO_ANDROID
	if (entry->ce_resource)
		generation = 1; /* Published CE map pixels do not change while resident. */
	else
#endif
	if (!entry->generation || no_cache)
		generation = 0;
	else if (entry->watched_serial && entry->watched_serial == watch_serial)
		generation = entry->watched_generation;
	else
	{
		generation = memory_watch_generation(entry->address, entry->size);
		entry->watched_serial = watch_serial;
		entry->watched_generation = generation;
	}
	if (!entry->generation || generation > entry->generation || no_cache)
	{
		/* protect first, so a write racing with the upload is noticed */
#ifdef HALO_ANDROID
		if (entry->ce_resource)
			entry->generation = 1;
		else
#endif
		{
			memory_watch_protect(entry->address, entry->size);
			entry->generation = memory_watch_generation(entry->address, entry->size);
		}
		if (!entry->generation)
			entry->generation = 1;
		entry->watched_serial = watch_serial;
		entry->watched_generation = entry->generation;
		/* (which bitmap is here may have changed with the pixels) */
		if (entry->hud_upscale)
		{
			glDeleteTextures(1, &entry->hud_upscale);
			entry->hud_upscale = 0;
			xgpu_gl_state_invalidate();
		}
		entry->hud_upscale_checked = FALSE;
		entry->override = -1;
		if (entry->size && !palettized && !entry->description.cube_map && entry->description.depth == 1)
		{
			unsigned long levels;

			entry->override = hud_hires_override_find(entry->address, entry->description.width,
				entry->description.height, entry->description.levels > 1 ?
				xgpu_texture_level_offset(&entry->description, 1) : xgpu_texture_face_size(&entry->description));
			if (entry->override >= 0)
			{
				if (texture_preuploading)
				{
					/* (leave high-res HUD/title overrides to hud_hires.c rather than
					synchronously PNG-decoding ~227 MB of unused HUD sheets) */
					if (created_entry)
					{
						*bucket = entry->next;
						if (entry->texture && texture_name_pool_count < TEXTURE_NAME_POOL_SIZE)
							texture_name_pool[texture_name_pool_count++] = entry->texture;
						else if (entry->texture)
							glDeleteTextures(1, &entry->texture);
						free(entry);
					}
					else
					{
						entry->generation = 0;
					}
					return 0;
				}
				if (!hud_hires_override_texture(entry->override, &levels))
					entry->override = -1;
			}
		}
		if (entry->override < 0 && entry->size && texture_entry_pixels_valid(entry))
		{
			/* Replace any previously allocated immutable handle on re-upload so
			upload() always receives a pristine unbound texture name. */
			if (!created_entry)
			{
				if (entry->texture)
				{
					glDeleteTextures(1, &entry->texture);
					xgpu_gl_state_invalidate();
				}
				entry->texture = texture_name_alloc();
			}
			if (entry->texture)
			{
				if (texture_log < 0)
					texture_log = config_boolean("debug.texture_log");
				if (texture_log)
				{
					const unsigned char *bytes = (const unsigned char *)entry->address;
					unsigned long index, ones = 0, zeros = 0;

					for (index = 0; index < entry->size; index++)
					{
						ones += bytes[index] == 0xff;
						zeros += bytes[index] == 0;
					}
					platform_log("texture upload %08lx fmt %02lx %lux%lu size %lu gen %lu ff %lu%% 00 %lu%%",
						(unsigned long)data, (unsigned long)entry->description.format, entry->description.width,
						entry->description.height, entry->size, entry->generation,
						ones * 100 / entry->size, zeros * 100 / entry->size);
				}
				upload(entry->texture, entry->target, &entry->description, (const unsigned char *)entry->address, palette,
					custom_edition_texels_order(entry->address));
				xgpu_statistics_texture_upload(entry->size);
			}
		}
	}
	entry->last_used_frame = texture_frame;
	if (!palettized && !no_cache)
	{
		recent_textures[recent].data = data;
		recent_textures[recent].format_word = format_word;
		recent_textures[recent].size_word = size_word;
		recent_textures[recent].entry = entry;
		recent_textures[recent].watch_serial = watch_serial;
		recent_textures[recent].drop_serial = texture_drop_serial;
#ifdef HALO_ANDROID
		recent_textures[recent].ce_resource = ce_resource;
#endif
	}
	return texture_preuploading ? entry->texture : texture_entry_result(entry, target, description);
}

int xgpu_texture_prepare(const DWORD *resource, const D3DCOLOR *palette)
{
	struct xgpu_texture_description description;
	GLenum target;
	GLuint texture;

	texture_preuploading = TRUE;
	texture = xgpu_texture_get(resource, palette, &target, &description);
	texture_preuploading = FALSE;
	return texture != 0;
}

void xgpu_texture_cache_set_resident_range(const void *base, unsigned long size)
{
	texture_sweep_resident_base = (unsigned long)base;
	texture_sweep_resident_size = size;
}

void xgpu_texture_cache_forget_header(const DWORD *resource)
{
	DWORD data, format_word, size_word;
	unsigned long bucket, recent;
	struct texture_entry **link;
	BOOL dropped = FALSE;

	if (!resource)
		return;
	data = resource[1];
	format_word = resource[3];
	size_word = resource[4];
	bucket = bucket_index(data, format_word, size_word);
	recent = bucket % RECENT_TEXTURE_COUNT;
	link = &texture_buckets[bucket];
	while (*link)
	{
		struct texture_entry *entry = *link;

		if (entry->data == data && entry->format_word == format_word && entry->size_word == size_word
#ifdef HALO_ANDROID
			&& !entry->ce_resource
#endif
			)
		{
			*link = entry->next;
			if (recent_textures[recent].entry == entry)
				recent_textures[recent].entry = NULL;
			if (xgpu_gl_ready())
			{
				glDeleteTextures(1, &entry->texture);
				if (entry->hud_upscale)
					glDeleteTextures(1, &entry->hud_upscale);
			}
			texture_drop_serial++;
			free(entry);
			dropped = TRUE;
		}
		else
		{
			link = &entry->next;
		}
	}
	if (dropped)
		xgpu_gl_state_invalidate();
}

void xgpu_texture_cache_flush_resident(void)
{
	unsigned long index;
	BOOL dropped = FALSE;

	if (!texture_sweep_resident_size)
		return;
	for (index = 0; index < TEXTURE_BUCKET_COUNT; index++)
	{
		struct texture_entry **link = &texture_buckets[index];

		while (*link)
		{
			struct texture_entry *entry = *link;

			if (entry->address - texture_sweep_resident_base < texture_sweep_resident_size
#ifdef HALO_ANDROID
				&& !entry->ce_resource
#endif
				)
			{
				*link = entry->next;
				if (xgpu_gl_ready())
				{
					glDeleteTextures(1, &entry->texture);
					if (entry->hud_upscale)
						glDeleteTextures(1, &entry->hud_upscale);
				}
				texture_drop_serial++;
				free(entry);
				dropped = TRUE;
			}
			else
			{
				link = &entry->next;
			}
		}
	}
	if (dropped)
	{
		memset(recent_textures, 0, sizeof(recent_textures));
		xgpu_gl_state_invalidate();
	}
}

void xgpu_texture_cache_begin_frame(void)
{
	unsigned long index, idle_since;
	unsigned long changed = hud_hires_settings_changed();
	Uint64 now;

	/* Refresh only map bitmaps belonging to the setting that changed. Keep
	 * decoded replacement art and world textures; rebuild native pixels on
	 * demand too, since an override may have skipped their first upload. */
	if (changed)
	{
		for (index = 0; index < TEXTURE_BUCKET_COUNT; index++)
		{
			struct texture_entry *entry;

			for (entry = texture_buckets[index]; entry; entry = entry->next)
				if (hud_hires_bitmap_affected(entry->address,
					(long)entry->description.width, (long)entry->description.height, changed))
					entry->generation = 0;
		}
		/* Recent hits bypass the generation check. Forget lookups, not textures. */
		memset(recent_textures, 0, sizeof(recent_textures));
		xgpu_gl_state_invalidate();
	}
	texture_frame++;
	now = SDL_GetTicks();
	if (now < texture_next_sweep)
		return;
	texture_next_sweep = now + TEXTURE_SWEEP_SECONDS * 1000;
	/* drop the textures not used since the sweep half a minute ago (none
	before the first sweeps, which find frame 0). The time is counted in
	seconds, not frames: 1800 frames, half a minute at 60 frames a second, is
	five seconds at 360, and a texture out of sight that long was converted
	and uploaded again when it came back into view */
	idle_since = texture_sweep_frames[texture_sweep_count % TEXTURE_SWEEP_COUNT];
	texture_sweep_frames[texture_sweep_count % TEXTURE_SWEEP_COUNT] = texture_frame;
	texture_sweep_count++;
	for (index = 0; index < TEXTURE_BUCKET_COUNT; index++)
	{
		struct texture_entry **link = &texture_buckets[index];

		while (*link)
		{
			struct texture_entry *entry = *link;
			int resident = texture_sweep_resident_size &&
				entry->address - texture_sweep_resident_base < texture_sweep_resident_size;
#ifdef HALO_ANDROID
			if (entry->ce_resource)
				resident = 1;
#endif

			if (!resident && texture_frame - entry->last_used_frame > texture_frame - idle_since)
			{
				*link = entry->next;
				glDeleteTextures(1, &entry->texture);
				if (entry->hud_upscale)
					glDeleteTextures(1, &entry->hud_upscale);
				xgpu_gl_state_invalidate();
				texture_drop_serial++;
				free(entry);
			}
			else
			{
				link = &entry->next;
			}
		}
	}
}
