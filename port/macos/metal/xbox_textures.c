/*
XBOX_TEXTURES.C

Xbox texture decoding for Metal.

An Xbox texture is a Direct3D header - Common, Data (physical address),
Lock, Format and Size - over texels in guest memory. Power-of-two textures
are swizzled (Morton order, one level after another); textures with a Size
field are linear, with a pitch, and are addressed with texel coordinates.
DXT textures are stored as plain 4x4 blocks. Everything except DXT is
converted to 32-bit BGRA on upload.

A cached texture stays valid until any page it was read from is written;
memory_watch.c detects that by write-protecting the pages.
*/

#include "xgpu.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>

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

static struct format_information known_format_information(DWORD format)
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
	struct format_information unknown = { _texel_unknown, 0, 0 };

	if (format < sizeof(table) / sizeof(table[0]) && table[format].kind != _texel_unknown)
		return table[format];
	return unknown;
}

static struct format_information format_information(DWORD format)
{
	struct format_information information = known_format_information(format);
	struct format_information fallback = { _texel_a8r8g8b8, 4, 0 };

	/* Keep the legacy GL fallback; the CPU copy interface fails explicitly. */
	return information.kind == _texel_unknown ? fallback : information;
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
		/* OpenCE stores a non-power-of-two CE bitmap's exact dimensions in Size.
           Compressed blocks retain normalized UVs and a complete mip chain. */
        description->linear = !description->compressed;
        if (description->compressed) {
            unsigned long levels = (format_word & D3DFORMAT_MIPMAP_MASK) >> D3DFORMAT_MIPMAP_SHIFT;
            description->levels = levels ? levels : 1;
        }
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

static unsigned long spread(unsigned long mask, unsigned long value)
{
	unsigned long result = 0, bit = 1;

	while (value && bit)
	{
		if (mask & bit)
		{
			if (value & 1)
				result |= bit;
			value >>= 1;
		}
		bit <<= 1;
	}
	return result;
}

/* ---------- texel conversion */

static unsigned long expand5(unsigned long v) { return (v << 3) | (v >> 2); }
static unsigned long expand6(unsigned long v) { return (v << 2) | (v >> 4); }
static unsigned long expand4(unsigned long v) { return v * 0x11; }

static unsigned long argb(unsigned long a, unsigned long r, unsigned long g, unsigned long b)
{
	return (a << 24) | (r << 16) | (g << 8) | b;
}

static unsigned char clamp_byte(long value)
{
	return (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
}

static unsigned long yuv_to_argb(long y, long u, long v)
{
	long c = y - 16, d = u - 128, e = v - 128;

	return argb(255, clamp_byte((298 * c + 409 * e + 128) >> 8),
		clamp_byte((298 * c - 100 * d - 208 * e + 128) >> 8),
		clamp_byte((298 * c + 516 * d + 128) >> 8));
}

static unsigned long convert_texel(unsigned char kind, const unsigned char *source, const D3DCOLOR *palette,
	unsigned long x, const unsigned char *row)
{
	unsigned long v16 = source[0] | ((unsigned long)source[1] << 8);
	unsigned long v32 = v16 | ((unsigned long)source[2] << 16) | ((unsigned long)source[3] << 24);

	switch (kind)
	{
	case _texel_a8r8g8b8: return v32;
	case _texel_x8r8g8b8: return v32 | 0xff000000UL;
	case _texel_r5g6b5: return argb(255, expand5(v16 >> 11), expand6((v16 >> 5) & 0x3f), expand5(v16 & 0x1f));
	case _texel_a1r5g5b5: return argb((v16 & 0x8000) ? 255 : 0, expand5((v16 >> 10) & 0x1f), expand5((v16 >> 5) & 0x1f), expand5(v16 & 0x1f));
	case _texel_x1r5g5b5: return argb(255, expand5((v16 >> 10) & 0x1f), expand5((v16 >> 5) & 0x1f), expand5(v16 & 0x1f));
	case _texel_a4r4g4b4: return argb(expand4(v16 >> 12), expand4((v16 >> 8) & 0xf), expand4((v16 >> 4) & 0xf), expand4(v16 & 0xf));
	case _texel_l8: return argb(255, source[0], source[0], source[0]);
	case _texel_al8: return argb(source[0], source[0], source[0], source[0]);
	case _texel_a8: return argb(source[0], 255, 255, 255);
	case _texel_a8l8: return argb(source[1], source[0], source[0], source[0]);
	case _texel_p8: return palette ? palette[source[0]] : argb(255, source[0], source[0], source[0]);
	/* V8U8 shares this format: U (the low byte) reads as red, V as green */
	case _texel_g8b8: return argb(255, source[0], source[1], 0);
	case _texel_r8b8: return argb(255, source[1], 0, source[0]);
	case _texel_r6g5b5: return argb(255, expand6(v16 >> 10), expand5((v16 >> 5) & 0x1f), expand5(v16 & 0x1f));
	case _texel_l16: return argb(255, source[1], source[1], source[1]);
	case _texel_v16u16: return argb(255, source[1], source[3], 0);
	case _texel_a8b8g8r8: return argb(source[3], source[0], source[1], source[2]);
	case _texel_b8g8r8a8: return argb(source[0], source[1], source[2], source[3]);
	case _texel_r8g8b8a8: return argb(source[0], source[3], source[2], source[1]);
	case _texel_r5g5b5a1: return argb((v16 & 1) ? 255 : 0, expand5(v16 >> 11), expand5((v16 >> 6) & 0x1f), expand5((v16 >> 1) & 0x1f));
	case _texel_r4g4b4a4: return argb(expand4(v16 & 0xf), expand4(v16 >> 12), expand4((v16 >> 8) & 0xf), expand4((v16 >> 4) & 0xf));
	case _texel_yuy2:
	{
		const unsigned char *pair = row + (x & ~1UL) * 2;

		return yuv_to_argb(pair[(x & 1) ? 2 : 0], pair[1], pair[3]);
	}
	case _texel_uyvy:
	{
		const unsigned char *pair = row + (x & ~1UL) * 2;

		return yuv_to_argb(pair[(x & 1) ? 3 : 1], pair[0], pair[2]);
	}
	case _texel_d24s8: return argb(255, source[3], source[3], source[3]);
	case _texel_d16: return argb(255, source[1], source[1], source[1]);
	default: return v32;
	}
}

/* ---------- backend-neutral authored mip copies */

enum xgpu_texture_copy_status xgpu_texture_mip_layout(DWORD format_word, DWORD size_word,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	struct xgpu_texture_mip_layout *layout)
{
	struct xgpu_texture_description description;
	struct xgpu_texture_mip_layout result;
	struct format_information information;
	unsigned long dimension = (format_word & D3DFORMAT_DIMENSION_MASK) >> D3DFORMAT_DIMENSION_SHIFT;
	unsigned long format = (format_word & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT;

	if (!layout)
		return _xgpu_texture_copy_invalid;
	memset(layout, 0, sizeof(*layout));
	if (order != _xgpu_texture_copy_rgba && order != _xgpu_texture_copy_bgra)
		return _xgpu_texture_copy_invalid;
	information = known_format_information(format);
	if (dimension != 2 || information.kind == _texel_unknown ||
		information.kind == _texel_d24s8 || information.kind == _texel_d16)
		return _xgpu_texture_copy_unsupported;
	xgpu_texture_describe(format_word, size_word, &description);
	/* The native upload contract currently bounds each axis to 4096. This
	also bounds all pitch, face-chain and output-size arithmetic in ILP32. */
	if (description.width > 4096 || description.height > 4096)
		return _xgpu_texture_copy_unsupported;
	if (description.levels > 1 + floor_log2(description.width > description.height ?
		description.width : description.height) ||
		(description.cube_map && (description.width != description.height || description.linear)) ||
		(!description.compressed && description.pitch < description.width * information.bytes))
		return _xgpu_texture_copy_invalid;
	if (level >= description.levels || face >= (description.cube_map ? 6UL : 1UL))
		return _xgpu_texture_copy_invalid;
	memset(&result, 0, sizeof(result));
	result.texture_width = description.width;
	result.texture_height = description.height;
	result.levels = description.levels;
	result.faces = description.cube_map ? 6 : 1;
	result.face = face;
	result.level = level;
	result.width = level_dimension(description.width, level);
	result.height = level_dimension(description.height, level);
	result.source_face_pitch = xgpu_texture_face_size(&description);
	result.source_total_size = result.source_face_pitch * result.faces;
	result.source_offset = face * result.source_face_pitch + xgpu_texture_level_offset(&description, level);
	result.source_size = level_bytes(&description, level);
	result.source_row_pitch = xgpu_texture_level_pitch(&description, level);
	if ((information.kind == _texel_yuy2 || information.kind == _texel_uyvy) &&
		result.source_row_pitch < ((result.width + 1) & ~1UL) * 2)
		return _xgpu_texture_copy_invalid;
	if (description.compressed)
	{
		result.format = information.kind == _texel_dxt1 ? _xgpu_texture_copy_bc1 :
			information.kind == _texel_dxt3 ? _xgpu_texture_copy_bc2 : _xgpu_texture_copy_bc3;
		result.output_row_pitch = result.source_row_pitch;
		result.output_size = result.source_size;
	}
	else
	{
		result.format = order == _xgpu_texture_copy_rgba ? _xgpu_texture_copy_rgba8 : _xgpu_texture_copy_bgra8;
		result.output_row_pitch = result.width * 4;
		result.output_size = result.output_row_pitch * result.height;
	}
	*layout = result;
	return _xgpu_texture_copy_ok;
}

static BOOL copy_ranges_overlap(uintptr_t first, unsigned long first_bytes,
	uintptr_t second, unsigned long second_bytes)
{
	return first < second + second_bytes && second < first + first_bytes;
}

enum xgpu_texture_copy_status xgpu_texture_mip_copy(DWORD format_word, DWORD size_word,
	const void *source, unsigned long source_bytes, const D3DCOLOR *palette, unsigned long palette_entries,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	void *destination, unsigned long destination_bytes, struct xgpu_texture_mip_layout *layout)
{
	struct xgpu_texture_mip_layout result;
	struct format_information information;
	struct xgpu_texture_description description;
	enum xgpu_texture_copy_status status;
	uintptr_t source_address = (uintptr_t)source, destination_address = (uintptr_t)destination;
	unsigned char *output = destination;
	const unsigned char *input;
	unsigned long x, y;

	if (!layout)
		return _xgpu_texture_copy_invalid;
	memset(layout, 0, sizeof(*layout));
	status = xgpu_texture_mip_layout(format_word, size_word, face, level, order, &result);
	if (status != _xgpu_texture_copy_ok)
		return status;
	if (!source || !destination)
		return _xgpu_texture_copy_invalid;
	if (source_bytes < result.source_total_size || destination_bytes < result.output_size ||
		result.source_total_size > UINTPTR_MAX - source_address ||
		result.output_size > UINTPTR_MAX - destination_address)
		return _xgpu_texture_copy_bounds;
	if (copy_ranges_overlap(source_address, result.source_total_size, destination_address, result.output_size))
		return _xgpu_texture_copy_invalid;
	xgpu_texture_describe(format_word, size_word, &description);
	information = known_format_information(description.format);
	if (information.kind == _texel_p8)
	{
		uintptr_t palette_address = (uintptr_t)palette;
		unsigned long palette_bytes = 256 * sizeof(D3DCOLOR);

		if (!palette || palette_entries != 256 || palette_bytes > UINTPTR_MAX - palette_address ||
			copy_ranges_overlap(palette_address, palette_bytes, destination_address, result.output_size))
			return _xgpu_texture_copy_invalid;
	}
	input = (const unsigned char *)source + result.source_offset;
	if (description.compressed)
		memcpy(destination, input, result.output_size);
	else
	{
		struct swizzle_masks masks = swizzle_masks(result.width, result.height, 1);

		for (y = 0; y < result.height; y++)
		{
			const unsigned char *row = description.linear ? input + y * description.pitch : input;
			unsigned long y_offset = spread(masks.y, y), x_offset = 0;

			for (x = 0; x < result.width; x++)
			{
				const unsigned char *texel = description.linear ? row + x * information.bytes :
					input + (x_offset | y_offset) * information.bytes;
				unsigned char padded[4] = { 0, 0, 0, 0 };
				unsigned long value;

				/* The shared legacy converter reads a four-byte word. Padding
				keeps one/two-byte final texels inside their authored allocation. */
				memcpy(padded, texel, information.bytes);
				value = convert_texel(information.kind, padded, palette, x, row);
				output[0] = (unsigned char)(value >> (order == _xgpu_texture_copy_rgba ? 16 : 0));
				output[1] = (unsigned char)(value >> 8);
				output[2] = (unsigned char)(value >> (order == _xgpu_texture_copy_rgba ? 0 : 16));
				output[3] = (unsigned char)(value >> 24);
				output += 4;
				/* Increment a counter in the scattered x bits without allocating
				an offset table or changing the original Morton coordinate order. */
				x_offset = (x_offset - masks.x) & masks.x;
			}
		}
	}
	*layout = result;
	return _xgpu_texture_copy_ok;
}

enum xgpu_texture_copy_status xgpu_texture_volume_mip_layout(DWORD format_word, DWORD size_word,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	struct xgpu_texture_volume_mip_layout *layout)
{
	struct xgpu_texture_description description;
	struct xgpu_texture_volume_mip_layout result;
	struct format_information information;
	unsigned long maximum;
	uint64_t total = 0, offset = 0, size = 0;
	unsigned long dimension = (format_word & D3DFORMAT_DIMENSION_MASK) >> D3DFORMAT_DIMENSION_SHIFT;
	unsigned long format = (format_word & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT;

	if (!layout) return _xgpu_texture_copy_invalid;
	memset(layout, 0, sizeof(*layout));
	if (order != _xgpu_texture_copy_rgba && order != _xgpu_texture_copy_bgra)
		return _xgpu_texture_copy_invalid;
	information = known_format_information(format);
	if (dimension != 3 || size_word || (format_word & D3DFORMAT_CUBEMAP) ||
		information.linear || kind_compressed(information.kind) || information.kind == _texel_unknown ||
		information.kind == _texel_d24s8 || information.kind == _texel_d16)
		return _xgpu_texture_copy_unsupported;
	xgpu_texture_describe(format_word, size_word, &description);
	if (description.width > 512 || description.height > 512 || description.depth > 512)
		return _xgpu_texture_copy_unsupported;
	maximum = description.width > description.height ? description.width : description.height;
	if (description.depth > maximum) maximum = description.depth;
	if (description.levels > 1 + floor_log2(maximum) || face || level >= description.levels)
		return _xgpu_texture_copy_invalid;
	/* Validate the entire allocation in wide arithmetic before narrowing for
	   the ILP32 guest. Independently authored levels are never regenerated. */
	for (unsigned long i = 0; i < description.levels; i++) {
		uint64_t bytes = (uint64_t)level_dimension(description.width, i) *
			level_dimension(description.height, i) * level_dimension(description.depth, i) * information.bytes;
		if (i == level) { offset = total; size = bytes; }
		total += bytes;
	}
	memset(&result, 0, sizeof(result));
	result.mip.texture_width = description.width;
	result.mip.texture_height = description.height;
	result.texture_depth = description.depth;
	result.mip.levels = description.levels;
	result.mip.faces = 1;
	result.mip.level = level;
	result.mip.width = level_dimension(description.width, level);
	result.mip.height = level_dimension(description.height, level);
	result.depth = level_dimension(description.depth, level);
	uint64_t output_size = (uint64_t)result.mip.width * result.mip.height * result.depth * 4;
	if (total > ULONG_MAX || size > ULONG_MAX || offset > ULONG_MAX || output_size > ULONG_MAX)
		return _xgpu_texture_copy_bounds;
	result.mip.source_face_pitch = result.mip.source_total_size = (unsigned long)total;
	result.mip.source_offset = (unsigned long)offset;
	result.mip.source_size = (unsigned long)size;
	result.mip.source_row_pitch = result.mip.width * information.bytes;
	result.source_image_pitch = result.mip.source_row_pitch * result.mip.height;
	result.mip.output_row_pitch = result.mip.width * 4;
	result.output_image_pitch = result.mip.output_row_pitch * result.mip.height;
	result.mip.output_size = (unsigned long)output_size;
	result.mip.format = order == _xgpu_texture_copy_rgba ? _xgpu_texture_copy_rgba8 : _xgpu_texture_copy_bgra8;
	*layout = result;
	return _xgpu_texture_copy_ok;
}

enum xgpu_texture_copy_status xgpu_texture_volume_mip_copy(DWORD format_word, DWORD size_word,
	const void *source, unsigned long source_bytes, const D3DCOLOR *palette, unsigned long palette_entries,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	void *destination, unsigned long destination_bytes, struct xgpu_texture_volume_mip_layout *layout)
{
	struct xgpu_texture_volume_mip_layout result;
	struct format_information information;
	struct xgpu_texture_description description;
	uintptr_t source_address = (uintptr_t)source, destination_address = (uintptr_t)destination;
	unsigned char *output = destination;
	const unsigned char *input;

	if (!layout) return _xgpu_texture_copy_invalid;
	memset(layout, 0, sizeof(*layout));
	enum xgpu_texture_copy_status status = xgpu_texture_volume_mip_layout(format_word, size_word,
		face, level, order, &result);
	if (status != _xgpu_texture_copy_ok) return status;
	if (!source || !destination) return _xgpu_texture_copy_invalid;
	if (source_bytes < result.mip.source_total_size || destination_bytes < result.mip.output_size ||
		result.mip.source_total_size > UINTPTR_MAX - source_address ||
		result.mip.output_size > UINTPTR_MAX - destination_address)
		return _xgpu_texture_copy_bounds;
	if (copy_ranges_overlap(source_address, result.mip.source_total_size, destination_address, result.mip.output_size))
		return _xgpu_texture_copy_invalid;
	xgpu_texture_describe(format_word, size_word, &description);
	information = known_format_information(description.format);
	if (information.kind == _texel_p8) {
		uintptr_t palette_address = (uintptr_t)palette;
		unsigned long palette_bytes = 256 * sizeof(D3DCOLOR);
		if (!palette || palette_entries != 256 || palette_bytes > UINTPTR_MAX - palette_address ||
			copy_ranges_overlap(palette_address, palette_bytes, destination_address, result.mip.output_size))
			return _xgpu_texture_copy_invalid;
	}
	input = (const unsigned char *)source + result.mip.source_offset;
	struct swizzle_masks masks = swizzle_masks(result.mip.width, result.mip.height, result.depth);
	for (unsigned long z = 0; z < result.depth; z++) {
		unsigned long z_offset = spread(masks.z, z);
		for (unsigned long y = 0; y < result.mip.height; y++) {
			unsigned long y_offset = spread(masks.y, y) | z_offset, x_offset = 0;
			for (unsigned long x = 0; x < result.mip.width; x++) {
				const unsigned char *texel = input + (x_offset | y_offset) * information.bytes;
				unsigned char padded[4] = {0, 0, 0, 0};
				memcpy(padded, texel, information.bytes);
				unsigned long value = convert_texel(information.kind, padded, palette, x, padded);
				output[0] = (unsigned char)(value >> (order == _xgpu_texture_copy_rgba ? 16 : 0));
				output[1] = (unsigned char)(value >> 8);
				output[2] = (unsigned char)(value >> (order == _xgpu_texture_copy_rgba ? 0 : 16));
				output[3] = (unsigned char)(value >> 24);
				output += 4;
				x_offset = (x_offset - masks.x) & masks.x;
			}
		}
	}
	*layout = result;
	return _xgpu_texture_copy_ok;
}

/* ---------- CPU texture inspection */
unsigned char *xgpu_texture_level0_rgba(DWORD format_word, DWORD size_word, const void *source,
	unsigned long source_bytes, unsigned long *width, unsigned long *height)
{
	struct xgpu_texture_mip_layout layout;
	unsigned char *pixels;

	if (!width || !height ||
		xgpu_texture_mip_layout(format_word, size_word, 0, 0, _xgpu_texture_copy_rgba, &layout) != _xgpu_texture_copy_ok ||
		layout.format != _xgpu_texture_copy_rgba8 || layout.faces != 1)
		return NULL;
	pixels = malloc(layout.output_size);
	if (!pixels)
		return NULL;
	if (xgpu_texture_mip_copy(format_word, size_word, source, source_bytes, NULL, 0, 0, 0, _xgpu_texture_copy_rgba,
			pixels, layout.output_size, &layout) != _xgpu_texture_copy_ok ||
		layout.output_row_pitch != layout.width * 4)
	{
		free(pixels);
		return NULL;
	}
	*width = layout.width;
	*height = layout.height;
	return pixels;
}
