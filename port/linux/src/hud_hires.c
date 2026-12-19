/*
HUD_HIRES.C

The high-res HUD's textures (hud_hires.h): which one stands for a bitmap being
uploaded, and each one's GL texture.

Which bitmap is at an address the game knows (from the loaded map's tags:
port/linux/game/hud_hires_tags.c). Each texture is decoded from its PNG when
first drawn and kept: up to 71 of the HUD's, about 227 MB with their mip
levels, though a game draws only some (the scopes' only when zoomed), and
the titles of the menus shown, about 3 MB each (11 MB for the carnage
report's, a whole panel), and their button icons, about 0.3 MB each (5.3
MB for the message icons' sheet). On the desktop builds a map's HUD PNGs
are decoded as it loads, on a thread of their own, so that the HUD's first
frame only uploads them (decoding them there held that frame up); what is
decoded and not drawn is let go when the map is unloaded.
They are drawn with linear filtering and their mip levels (d3d8_gl.c,
configure_sampler), as they are larger than they appear.

The embedded PNGs are the ones tools/hud_assets.py, title_assets.py and
button_assets.py write. A menus folder's PNGs can be anyone's. Only 8-bit
RGB/RGBA, non-interlaced PNGs are read, with their data inflated by the port's
zlib (port/third_party/zlib).
*/

#include "hud_hires.h"
#include "platform.h"
#include "png_decode.h"
#include "port_config.h"
#include "port_mods.h"
#ifdef HALO_ANDROID
#include "../game/android_ce_texture_cache.h"
#endif
#include "xgpu.h"

#include "zlib_prefixed.h"

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
#define HUD_HIRES_DECODE_AHEAD
#include <pthread.h>
#endif
#include <stdlib.h>
#include <string.h>

/* the game's (port/linux/game/hud_hires_tags.c) */
long hud_hires_asset_at(unsigned long address, long width, long height);
/* (port/linux/game/mod_bitmaps.c) */
long mod_bitmaps_hires_file_at(unsigned long address);
long hud_hires_asset_stock_custom_edition(unsigned long address, long width, long height, long asset);

/* Include every embedded HUD and button style, including stick frames. */
#define MAXIMUM_TEXTURES 256
/* a PNG's inflated rows and its texels, which are held at once: 128 MB for
a 4096 by 4096 sheet (the largest shipped, 2048 by 2048, takes 32 MB), and
no more for a small file that names a large size (a menus folder's) */
#define MAXIMUM_DECODED_SIZE (192UL << 20)

/* a texture's PNG decoded ahead of its first draw (decode_state) */
enum
{
	_decode_none,
	_decode_queued,
	_decode_decoding,
	_decode_done,
};

static struct
{
	unsigned int texture;
	unsigned long levels;
	int failed;
	int other_pixels_logged;
	/* (decoded ahead: these, the decoding thread's until it is done, under
	decode_lock) */
	int decode_state;
	unsigned char *pixels;
	unsigned long width, height;
} textures[MAXIMUM_TEXTURES];

#ifdef HUD_HIRES_DECODE_AHEAD
/* (the thread, detached, is waited for by its decode_running) */
static pthread_mutex_t decode_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t decode_finished = PTHREAD_COND_INITIALIZER;
static int decode_running, decode_stopping;
#endif

long hud_hires_asset_count(void)
{
	return hud_hires_embedded_count < MAXIMUM_TEXTURES ? (long)hud_hires_embedded_count : MAXIMUM_TEXTURES;
}

/* whether the texture may stand for a Custom Edition map's stock bitmap of
its name too (port/assets/hud/custom_edition.json) */
int hud_hires_asset_custom_edition(long asset)
{
	return asset >= 0 && asset < hud_hires_asset_count() && hud_hires_embedded[asset].custom_edition;
}

int hud_hires_asset_ce_only(long asset)
{
	return asset >= 0 && asset < hud_hires_asset_count() && hud_hires_embedded[asset].ce_only;
}

long hud_hires_ce_stock_find(char const *tag, long bitmap)
{
	unsigned int index;
	for (index = 0; index < hud_hires_ce_stock_count; index++)
		if (hud_hires_ce_stock[index].bitmap == bitmap && !strcmp(tag, hud_hires_ce_stock[index].tag))
			return (long)index;
	return -1;
}

long hud_hires_ce_stock_count_get(void) { return hud_hires_ce_stock_count; }
char const *hud_hires_ce_stock_tag(long index) { return hud_hires_ce_stock[index].tag; }
long hud_hires_ce_stock_bitmap(long index) { return hud_hires_ce_stock[index].bitmap; }

int hud_hires_ce_stock_matches(long index, unsigned long address, long width, long height,
	unsigned long size)
{
	const struct hud_hires_ce_stock *stock;
	if (index < 0 || (unsigned long)index >= hud_hires_ce_stock_count || !address)
		return 0;
	stock = &hud_hires_ce_stock[index];
	return width == stock->width && height == stock->height && size == stock->size &&
		crc32(0L, (const Bytef *)address, (uInt)size) == stock->crc;
}

char const *hud_hires_asset_tag(long asset)
{
	return hud_hires_embedded[asset].tag;
}

long hud_hires_asset_bitmap(long asset)
{
	return hud_hires_embedded[asset].bitmap;
}

/* whether the texture can stand for a bitmap of this size: a whole multiple
of it, the same both ways */
long hud_hires_asset_fits(long asset, long width, long height)
{
	const struct hud_hires_embedded *embedded = &hud_hires_embedded[asset];

	return width > 0 && height > 0 && embedded->width % width == 0 && embedded->height % height == 0 &&
		embedded->width / width == embedded->height / height && embedded->width / width > 1;
}

/* Changed settings since the previous rendered frame: HUD bit 0, titles bit 1.
 * Pending menu edits do not change config_changes(). */
unsigned long hud_hires_settings_changed(void)
{
	static unsigned long read_at = (unsigned long)-1;
	static unsigned long previous;
	unsigned long current, changed;

	if (read_at == config_changes()) return 0;
	current = (config_boolean("display.high_res_hud") ? 1UL : 0UL) |
		(config_boolean("display.high_res_text") ? 2UL : 0UL);
	changed = read_at == (unsigned long)-1 ? 0 : previous ^ current;
	read_at = config_changes();
	previous = current;
	return changed;
}

int hud_hires_bitmap_affected(unsigned long address, long width, long height, unsigned long changed)
{
	long asset = hud_hires_asset_at(address, width, height);

	return asset >= 0 && asset < hud_hires_asset_count() &&
		(changed & (hud_hires_embedded[asset].title ? 2UL : 1UL)) != 0;
}

long hud_hires_override_find(unsigned long address, unsigned long width, unsigned long height,
	unsigned long level0_size)
{
	static int hud_enabled, titles_enabled;
	static unsigned long read_at = (unsigned long)-1;
	long asset;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		hud_enabled = config_boolean("display.high_res_hud");
		titles_enabled = config_boolean("display.high_res_text");
	}
	if (!hud_enabled && !titles_enabled)
		return -1;
	asset = hud_hires_asset_at(address, (long)width, (long)height);
	if (asset < 0 || asset >= hud_hires_asset_count())
		return -1;
	if (!(hud_hires_embedded[asset].title ? titles_enabled : hud_enabled))
		return -1;
	/* (a Custom Edition map's stock HUD bitmap, laid out as this texture's,
	has its own pixels) */
	if (hud_hires_asset_stock_custom_edition(address, (long)width, (long)height, asset))
	{
		const struct hud_hires_embedded *embedded = &hud_hires_embedded[asset];

		/* Resource maps can be modified too. Match the stock pixels after
		the CE loader has put them in hardware order, not just their name. */
		return width == embedded->ce_width && height == embedded->ce_height &&
			level0_size == embedded->ce_size &&
			crc32(0L, (const Bytef *)address, (uInt)level0_size) == embedded->ce_crc ? asset : -1;
	}
	if (crc32(0L, (const Bytef *)address, (uInt)level0_size) != hud_hires_embedded[asset].crc)
	{
		if (!textures[asset].other_pixels_logged)
		{
			platform_log("high-res hud: %s bitmap %d is not the one its texture was drawn for here "
				"(another language's or a modified map): drawn as it is",
				hud_hires_embedded[asset].tag, hud_hires_embedded[asset].bitmap);
			textures[asset].other_pixels_logged = 1;
		}
		return -1;
	}
	return asset;
}

int hud_hires_override_coverage(long asset)
{
	return asset >= 0 && asset < hud_hires_asset_count() && hud_hires_embedded[asset].coverage;
}

/* ---------- sprites */

/* the placeholders of the textures drawn for some of a bitmap's sprites
(port/linux/game/hud_hires_tags.c): their D3D textures' Data */
/* Room for the gameplay button styles and map-owned sprite placeholders. */
#define MAXIMUM_PLACEHOLDERS 32

static struct
{
	unsigned long data;
	long asset;
} placeholders[MAXIMUM_PLACEHOLDERS];
static long placeholder_count = 0;
/* a bit of 1024 for each placeholder's Data (placeholder_filter_bit): a
texture whose bit is clear is no placeholder, found without searching
them, as the renderer asks for each texture it binds */
static unsigned char placeholder_filter[128];

static unsigned long placeholder_filter_bit(unsigned long data)
{
	return (unsigned long)((data * 2654435761UL) & 0xFFFFFFFFUL) >> 22;
}

/* (after a placeholder's Data has changed) */
static void placeholder_filter_build(void)
{
	long index;

	memset(placeholder_filter, 0, sizeof(placeholder_filter));
	for (index = 0; index < placeholder_count; index++)
	{
		unsigned long bit = placeholder_filter_bit(placeholders[index].data);

		if (placeholders[index].data)
			placeholder_filter[bit >> 3] |= (unsigned char)(1 << (bit & 7));
	}
}

/* the sequences whose sprites the texture is drawn for (hud_hires.h), or 0 */
unsigned long hud_hires_asset_sprites(long asset)
{
	return hud_hires_embedded[asset].sprites;
}

/* whether the texture drawn for some of a bitmap's sprites can be drawn for
the bitmap whose pixels are at address (guest virtual; its first mip level
level0_size bytes): its setting on, the pixels those it was drawn for, and
the texture decoded */
int hud_hires_sprites_drawable(long asset, unsigned long address, unsigned long level0_size)
{
	static int hud_enabled, titles_enabled;
	static unsigned long read_at = (unsigned long)-1;
	unsigned long levels;

	if (read_at != config_changes())
	{
		read_at = config_changes();
		hud_enabled = config_boolean("display.high_res_hud");
		titles_enabled = config_boolean("display.high_res_text");
	}
	if (asset < 0 || asset >= hud_hires_asset_count() || !hud_hires_embedded[asset].sprites ||
		!(hud_hires_embedded[asset].title ? titles_enabled : hud_enabled))
	{
		return 0;
	}
	if (crc32(0L, (const Bytef *)address, (uInt)level0_size) != hud_hires_embedded[asset].crc)
	{
		if (!textures[asset].other_pixels_logged)
		{
			platform_log("high-res hud: %s bitmap %d is not the one its sprites' texture was drawn for "
				"here (another language's or a modified map): drawn as it is",
				hud_hires_embedded[asset].tag, hud_hires_embedded[asset].bitmap);
			textures[asset].other_pixels_logged = 1;
		}
		return 0;
	}
#ifdef HALO_MACOS_NATIVE_METAL
    /* Metal resolves the sprite sheet by asset when the placeholder binds. */
    return hud_hires_embedded[asset].png_size != 0;
#else
    return hud_hires_override_texture(asset, &levels) != 0;
#endif
}

/* the placeholder the game draws the texture's sprites from: its D3D
texture (NULL forgets it) */
void hud_hires_register_placeholder(long asset, const unsigned long *texture)
{
	long index;

	/* (the placeholder's lookups give the texture drawn for it from now on) */
	xgpu_texture_lookups_changed();
	for (index = 0; index < placeholder_count && placeholders[index].asset != asset; index++)
		;
	if (texture && index == placeholder_count && placeholder_count < MAXIMUM_PLACEHOLDERS)
		placeholder_count++;
	if (index < placeholder_count)
	{
		placeholders[index].data = texture ? texture[1] : 0;
		placeholders[index].asset = asset;
	}
	placeholder_filter_build();
}

#ifdef HALO_MACOS_NATIVE_METAL
long metal_placeholder_asset(unsigned long data)
{
    unsigned long bit = placeholder_filter_bit(data);
    if (data && (placeholder_filter[bit >> 3] & 1 << (bit & 7)))
        for (long i = 0; i < placeholder_count; i++)
            if (placeholders[i].data == data) return placeholders[i].asset;
    return -1;
}
#else
unsigned int hud_hires_placeholder_texture(unsigned long data, unsigned long *levels)
{
	unsigned long bit = placeholder_filter_bit(data);
	long index;

	if (!(placeholder_filter[bit >> 3] & 1 << (bit & 7)))
		return 0;
	for (index = 0; data && index < placeholder_count; index++)
	{
		if (placeholders[index].data == data)
			return hud_hires_override_texture(placeholders[index].asset, levels);
	}
	return 0;
}

#endif
int hud_hires_override_point_threshold(long asset)
{
	return asset >= 0 && asset < hud_hires_asset_count() && hud_hires_embedded[asset].point_threshold;
}

/* ---------- decoding */

/* Catmull-Rom interpolation of the map's original texels. No font, sprite
 * rectangle, registration point or animation frame is substituted. Keeping
 * the input centres at (x + .5) also keeps the original HUD alignment. */
static void upscale_weights(float t, float *weights)
{
	float square = t * t, cube = square * t;

	weights[0] = -0.5f * t + square - 0.5f * cube;
	weights[1] = 1.0f - 2.5f * square + 1.5f * cube;
	weights[2] = 0.5f * t + 2.0f * square - 1.5f * cube;
	weights[3] = -0.5f * square + 0.5f * cube;
}

static unsigned char *upscale_pixels(const unsigned char *bgra, unsigned long width, unsigned long height,
	unsigned long maximum)
{
	unsigned char *out;
	float weights[4][4];
	long phase, ix, y;

	if (!bgra || !width || !height || width > maximum || height > maximum)
		return NULL;
	out = malloc(width * height * 16 * 4);
	if (!out)
		return NULL;
	/* At 4x, the offsets from a source centre repeat every four pixels.
	 * The first output centre is 3/8 of a texel before the first source
	 * centre, halfway through the group starting at source index -1. */
	for (phase = 0; phase < 4; phase++)
		upscale_weights((phase + 0.5f) * 0.25f, weights[phase]);
	for (y = 0; y < (long)height * 4; y++)
	{
		long iy = (y + 2) / 4 - 1;
		const float *wy = weights[(y + 2) & 3];

		/* Keep the same order of additions for each of the four pixels
		 * sharing these 16 texels, so the last bit rounds the same way. */
		for (ix = -1; ix < (long)width; ix++)
		{
			float sums[4][4] = {{0}};
			long row, column, channel;

			for (row = 0; row < 4; row++)
			{
				long py = iy + row - 1;

				if (py < 0) py = 0;
				if (py >= (long)height) py = height - 1;
				for (column = 0; column < 4; column++)
				{
					long px = ix + column - 1;
					const unsigned char *pixel;

					if (px < 0) px = 0;
					if (px >= (long)width) px = width - 1;
					pixel = bgra + (py * width + px) * 4;
					for (phase = 0; phase < 4; phase++)
						for (channel = 0; channel < 4; channel++)
							sums[phase][channel] += pixel[channel] * wy[row] * weights[phase][column];
				}
			}
			for (phase = 0; phase < 4; phase++)
			{
				long x = ix * 4 + 2 + phase;

				if (x < 0 || x >= (long)width * 4)
					continue;
				for (channel = 0; channel < 4; channel++)
				{
					float value = sums[phase][channel == 0 ? 2 : channel == 2 ? 0 : channel] + 0.5f;

					value = value < 0 ? 0 : value;
					value = value > 255 ? 255 : value;
					out[(y * width * 4 + x) * 4 + channel] = (unsigned char)value;
				}
			}
		}
	}
	return out;
}

unsigned char *hud_hires_upscale_pixels(const unsigned char *bgra, unsigned long width, unsigned long height)
{
	return upscale_pixels(bgra, width, height, 256);
}

static unsigned char *png_decode(const unsigned char *data, unsigned long size,
	unsigned long *png_width, unsigned long *png_height)
{
	unsigned char *pixels = png_decode_rgba(data, size, 0, 8192, MAXIMUM_DECODED_SIZE, png_width, png_height);
	unsigned long width, height, decoded_bytes;

	if (!pixels && png_decode_ihdr(data, size, &width, &height, NULL, &decoded_bytes) &&
		width <= 8192 && height <= 8192 && decoded_bytes > MAXIMUM_DECODED_SIZE)
		platform_log("png: %lux%lu is too large to decode (more than %lu MB)", width, height,
			MAXIMUM_DECODED_SIZE >> 20);
	return pixels;
}

#ifdef HALO_MACOS_NATIVE_METAL
unsigned char *metal_art_pixels(long asset, unsigned long *width, unsigned long *height)
{
    if (asset < 0) {
        unsigned long size = 0;
        const unsigned char *png = metal_menu_png(-1 - asset, &size);
        return png ? png_decode(png, size, width, height) : NULL;
    }
    if (asset >= hud_hires_asset_count()) return NULL;
    const struct hud_hires_embedded *embedded = &hud_hires_embedded[asset];
    return png_decode((const unsigned char *)embedded->png, embedded->png_size, width, height);
}
#else
/* a GL texture of a decoded PNG's texels (which it frees), as below */
static unsigned int png_pixels_texture(unsigned char *pixels, unsigned long width, unsigned long height,
	unsigned long *levels)
{
	unsigned long largest;
	GLuint texture;

	/* (no OpenGL: a null renderer's postgame scoreboard asks for its icons) */
	if (!pixels || !xgpu_gl_ready())
	{
		free(pixels);
		return 0;
	}
	texture = xgpu_texture_name_new();
	if (!texture)
	{
		free(pixels);
		return 0;
	}
	*levels = 1;
	for (largest = width > height ? width : height; largest > 1; largest >>= 1)
		(*levels)++;
	glBindTexture(GL_TEXTURE_2D, texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, (GLint)*levels - 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	glGenerateMipmap(GL_TEXTURE_2D);
	xgpu_gl_state_invalidate();
	free(pixels);
	return texture;
}

/* The background's old icon otherwise draws over the existing high-res meter
 * contour. Only the five known Xbox sheets get this matching contour; their
 * text, and customized sheets, retain their original pixels and layout. */
static void upscale_outline(unsigned char *pixels, const unsigned char *bgra,
	unsigned long width, unsigned long height, long kind)
{
	unsigned long crc, png_width, png_height, row;
	long asset;
	unsigned char *outline;
	char const *name;
	unsigned long left, top, right, bottom;

	if (width != 128 || height != 32 || (kind != 2 && kind != 3))
		return;
	crc = crc32(0L, bgra, (uInt)(width * height * 4));
	if (kind == 2)
	{
		if (crc != 0x23894da5UL && crc != 0x38fb467aUL && crc != 0xcd279468UL)
			return;
		name = "ui\\hud\\redraws\\vehicle_wrench_outline";
		left = 73; top = 11; right = 101; bottom = 25;
	}
	else
	{
		if (crc != 0x17446e88UL && crc != 0xb14f00a1UL)
			return;
		name = "ui\\hud\\redraws\\passenger_health_outline";
		left = 74; top = 10; right = 89; bottom = 24;
	}
	for (asset = 0; asset < hud_hires_asset_count(); asset++)
	{
		const struct hud_hires_embedded *embedded = &hud_hires_embedded[asset];

		if (strcmp(embedded->tag, name))
			continue;
		outline = png_decode((const unsigned char *)embedded->png, embedded->png_size, &png_width, &png_height);
		if (outline && png_width == width * 4 && png_height == height * 4)
			for (row = top * 4; row < bottom * 4; row++)
				memcpy(pixels + (row * width * 4 + left * 4) * 4,
					outline + (row * width * 4 + left * 4) * 4, (right - left) * 16);
		free(outline);
		break;
	}
}

/* The upscaled textures by their sheet's pixels, kept after the texture
 * that wanted one lets it go: a sheet out of sight for half a minute is
 * dropped by the texture cache (xbox_textures.c) and the game writes some
 * sheets again, the same pixels each time, and each time the upscale (tens
 * of milliseconds for a 256-pixel sheet) held a frame up, about once a
 * minute through a game. The same pixels, width, height and kind give the
 * same texture, so it is used again (the pixels compared whole), in this map
 * or a later one: the stock sheets are the same in every map. Up to
 * UPSCALE_CACHE_SIZE are kept; of those no texture uses, the
 * UPSCALE_CACHE_UNUSED last used stay while they hold no more than
 * UPSCALE_CACHE_UNUSED_BYTES (all go when the cache is full). */
#define UPSCALE_CACHE_SIZE 32
#define UPSCALE_CACHE_UNUSED 8
#define UPSCALE_CACHE_UNUSED_BYTES (16UL << 20)

struct upscale_cached
{
	GLuint texture;
	unsigned long crc;
	unsigned long width, height;
	long kind;
	/* the sheet's pixels, compared whole */
	unsigned char *source;
	unsigned long levels;
	long users;
	unsigned long last_used;
	/* about what it holds: the texture (4 times as wide and high, RGBA,
	a third more for its mip levels) and the sheet's pixels */
	unsigned long bytes;
};

static struct upscale_cached upscale_cache[UPSCALE_CACHE_SIZE];
static unsigned long upscale_cache_clock;

/* the longest unused of the cached textures no texture uses, deleted, while
more than keep of them are cached, or more than keep_bytes */
static void upscale_cache_trim(long keep, unsigned long keep_bytes)
{
	for (;;)
	{
		long index, oldest = -1, unused = 0;
		unsigned long unused_bytes = 0;

		for (index = 0; index < UPSCALE_CACHE_SIZE; index++)
		{
			if (!upscale_cache[index].texture || upscale_cache[index].users > 0)
				continue;
			unused++;
			unused_bytes += upscale_cache[index].bytes;
			if (oldest < 0 || upscale_cache[index].last_used < upscale_cache[oldest].last_used)
				oldest = index;
		}
		if (oldest < 0 || (unused <= keep && unused_bytes <= keep_bytes))
			return;
		glDeleteTextures(1, &upscale_cache[oldest].texture);
		xgpu_gl_state_invalidate();
		free(upscale_cache[oldest].source);
		memset(&upscale_cache[oldest], 0, sizeof(upscale_cache[oldest]));
	}
}

void hud_hires_upscale_release(unsigned int texture)
{
	long index;

	if (!texture)
		return;
	for (index = 0; index < UPSCALE_CACHE_SIZE; index++)
	{
		if (upscale_cache[index].texture == texture)
		{
			if (upscale_cache[index].users > 0)
				upscale_cache[index].users--;
			upscale_cache[index].last_used = ++upscale_cache_clock;
			upscale_cache_trim(UPSCALE_CACHE_UNUSED, UPSCALE_CACHE_UNUSED_BYTES);
			return;
		}
	}
	/* (one the cache had no room for) */
	glDeleteTextures(1, (GLuint *)&texture);
	xgpu_gl_state_invalidate();
}

static unsigned int upscale_texture_make(const unsigned char *bgra, unsigned long width,
	unsigned long height, long kind, unsigned long *levels);

unsigned int hud_hires_upscale_texture(const unsigned char *bgra, unsigned long width,
	unsigned long height, long kind, unsigned long *levels)
{
	unsigned long crc;
	long index, free_index = -1;
	GLuint texture;
	unsigned char *source;

	if (!xgpu_gl_ready() || !bgra)
		return 0;
	crc = crc32(0L, (const Bytef *)bgra, (uInt)(width * height * 4));
	for (index = 0; index < UPSCALE_CACHE_SIZE; index++)
	{
		struct upscale_cached *cached = &upscale_cache[index];

		if (!cached->texture)
		{
			if (free_index < 0)
				free_index = index;
			continue;
		}
		if (cached->crc == crc && cached->width == width && cached->height == height && cached->kind == kind &&
			!memcmp(cached->source, bgra, width * height * 4))
		{
			cached->users++;
			cached->last_used = ++upscale_cache_clock;
			*levels = cached->levels;
			return cached->texture;
		}
	}
	texture = upscale_texture_make(bgra, width, height, kind, levels);
	if (!texture)
		return 0;
	if (free_index < 0)
	{
		upscale_cache_trim(0, 0);
		for (index = 0; index < UPSCALE_CACHE_SIZE && free_index < 0; index++)
		{
			if (!upscale_cache[index].texture)
				free_index = index;
		}
	}
	if (free_index >= 0 && (source = (unsigned char *)malloc(width * height * 4)) != NULL)
	{
		struct upscale_cached *cached = &upscale_cache[free_index];

		memcpy(source, bgra, width * height * 4);
		cached->source = source;
		cached->texture = texture;
		cached->crc = crc;
		cached->width = width;
		cached->height = height;
		cached->kind = kind;
		cached->levels = *levels;
		cached->users = 1;
		cached->last_used = ++upscale_cache_clock;
		cached->bytes = width * height * 4 * (16 * 4 / 3 + 1);
	}
	return texture;
}

static unsigned int upscale_texture_make(const unsigned char *bgra, unsigned long width,
	unsigned long height, long kind, unsigned long *levels)
{
	unsigned char *pixels;

#ifndef HALO_GLES
	/* Let the desktop driver submit the scene while we enlarge a new
	 * sheet. Otherwise the scene can wait for the HUD until Present. */
	glFlush();
#endif
	pixels = kind == 4 ? upscale_pixels(bgra, width, height, 512) : hud_hires_upscale_pixels(bgra, width, height);
	if (!pixels)
		return 0;
	upscale_outline(pixels, bgra, width, height, kind);
	return png_pixels_texture(pixels, width * 4, height * 4, levels);
}

unsigned int hud_hires_png_texture(const void *png, unsigned long size, unsigned long *levels)
{
	unsigned long width = 0, height = 0;
	unsigned char *pixels = png_decode(png, size, &width, &height);

	return png_pixels_texture(pixels, width, height, levels);
}

/* ---------- mods' high-res pictures */

/* A 1024-square RGBA sheet with mipmaps takes about 5.3 MiB. Bound the
resident textures separately from the file and the decoder's scratch space. */
#define MOD_TEXTURE_BUDGET (64UL << 20)
#define MAXIMUM_MOD_PNG_SIZE (16UL << 20)
#define MAXIMUM_MOD_PICTURES 256

struct mod_picture
{
	unsigned long scan;
	long file;
	unsigned long size, width, height, bytes, levels;
	unsigned int texture;
	int used, mismatch_logged;
};

static struct mod_picture mod_pictures[MAXIMUM_MOD_PICTURES];
static long mod_picture_count;
static unsigned long mod_texture_bytes;
static int mod_cache_full;

long hud_hires_mod_file(const unsigned long *resource)
{
	const void *pixels = PLATFORM_PHYSICAL_TO_VIRTUAL(resource[1]);

#ifdef HALO_ANDROID
	unsigned long bytes;
	const void *heap = android_ce_texture_pixels(resource, &bytes);

	if (heap)
		pixels = heap;
#endif
	return mod_bitmaps_hires_file_at((unsigned long)pixels);
}

/* A scan rebuilds the file table. Never use an old index against a new one,
even if a reload happens between views of the same frame. */
static struct mod_picture *mod_picture_get(long file)
{
	unsigned long scan = port_mods_scans();
	struct mod_picture *picture;
	unsigned long stamp[2];
	unsigned char header[33];
	unsigned long w, h;
	long index;

	for (index = 0; index < mod_picture_count; index++)
	{
		picture = &mod_pictures[index];
		if (picture->scan == scan && picture->file == file)
			return picture;
	}
	if (mod_picture_count == MAXIMUM_MOD_PICTURES)
	{
		mod_cache_full = 1;
		return NULL;
	}
	picture = &mod_pictures[mod_picture_count++];
	memset(picture, 0, sizeof(*picture));
	picture->scan = scan;
	picture->file = file;
	if (!port_mods_file_stamp(file, &picture->size, stamp) ||
		picture->size < sizeof(header) || picture->size > MAXIMUM_MOD_PNG_SIZE ||
		!port_mods_file_read(file, 0, header, sizeof(header)) ||
		!png_decode_ihdr(header, sizeof(header), &w, &h, NULL, NULL))
	{
		platform_log("mods: cannot read %s as a HUD picture", port_mods_file_path(file));
		return picture;
	}
	picture->width = w;
	picture->height = h;
	/* The decoder bounds each side to 16384. Include every RGBA8 mip,
	even the last rows or columns of a non-square texture. */
	for (;;)
	{
		picture->bytes += w * h * 4;
		if (w == 1 && h == 1)
			break;
		if (w > 1) w >>= 1;
		if (h > 1) h >>= 1;
	}
	if (picture->bytes > MOD_TEXTURE_BUDGET)
	{
		platform_log("mods: %s exceeds the HUD picture budget", port_mods_file_path(file));
		picture->bytes = 0;
	}
	return picture;
}

unsigned int hud_hires_mod_texture(long file, unsigned long width, unsigned long height, unsigned long *levels)
{
	struct mod_picture *picture;
	unsigned char *png, *pixels = NULL;
	unsigned long w, h;

	if (file < 0 || !width || !height || !xgpu_gl_ready())
		return 0;
	picture = mod_picture_get(file);
	if (!picture || !picture->bytes)
		return 0;
	/* Fit belongs to the bitmap and is checked even on a texture hit. */
	if (picture->width % width || picture->height % height || picture->width / width < 2 ||
		picture->width / width != picture->height / height)
	{
		if (!picture->mismatch_logged)
			platform_log("mods: %s does not fit its %lux%lu bitmap", port_mods_file_path(file), width, height);
		picture->mismatch_logged = 1;
		return 0;
	}
	picture->used = 1;
	if (!picture->texture)
	{
		if (picture->bytes > MOD_TEXTURE_BUDGET - mod_texture_bytes)
		{
			mod_cache_full = 1;
			return 0;
		}
		png = malloc(picture->size);
		if (png && port_mods_file_read(file, 0, png, picture->size) &&
			png_decode_ihdr(png, picture->size, &w, &h, NULL, NULL) &&
			w == picture->width && h == picture->height)
			pixels = png_decode(png, picture->size, &w, &h);
		free(png);
		if (pixels)
			picture->texture = png_pixels_texture(pixels, w, h, &picture->levels);
		if (!picture->texture)
		{
			platform_log("mods: could not decode %s", port_mods_file_path(file));
			picture->bytes = 0;
			return 0;
		}
		mod_texture_bytes += picture->bytes;
	}
	*levels = picture->levels;
	return picture->texture;
}

/* After Present all the frame's draws have been submitted. Under pressure
keep the pictures used this frame and let excess draws use the bitmap. */
void hud_hires_mod_end_frame(void)
{
	unsigned long scan = port_mods_scans();
	long index;

	for (index = mod_picture_count - 1; index >= 0; index--)
	{
		struct mod_picture *picture = &mod_pictures[index];

		if (picture->scan != scan || (mod_cache_full && !picture->used))
		{
			if (picture->texture)
			{
				glDeleteTextures(1, &picture->texture);
				mod_texture_bytes -= picture->bytes;
			}
			*picture = mod_pictures[--mod_picture_count];
		}
		else
			picture->used = 0;
	}
	mod_cache_full = 0;
}

unsigned int hud_hires_override_texture(long asset, unsigned long *levels)
{
	const struct hud_hires_embedded *embedded;

	if (asset < 0 || asset >= hud_hires_asset_count() || textures[asset].failed || !xgpu_gl_ready())
		return 0;
	if (textures[asset].texture)
	{
		*levels = textures[asset].levels;
		return textures[asset].texture;
	}
	embedded = &hud_hires_embedded[asset];
	{
		unsigned char *pixels = NULL;
		unsigned long width = 0, height = 0;
		int decoded = 0;

#ifdef HUD_HIRES_DECODE_AHEAD
		/* (its PNG decoded as the map loaded, or being decoded: waited for) */
		pthread_mutex_lock(&decode_lock);
		while (textures[asset].decode_state == _decode_decoding)
			pthread_cond_wait(&decode_finished, &decode_lock);
		if (textures[asset].decode_state == _decode_done)
		{
			pixels = textures[asset].pixels;
			width = textures[asset].width;
			height = textures[asset].height;
			textures[asset].pixels = NULL;
			decoded = 1;
		}
		textures[asset].decode_state = _decode_none;
		pthread_mutex_unlock(&decode_lock);
#endif
		if (!decoded)
			pixels = png_decode((const unsigned char *)embedded->png, embedded->png_size, &width, &height);
		if (!pixels)
		{
			platform_log("high-res hud: could not decode the texture for %s bitmap %d", embedded->tag, embedded->bitmap);
			textures[asset].failed = 1;
			return 0;
		}
		textures[asset].texture = png_pixels_texture(pixels, width, height, &textures[asset].levels);
	}
	if (!textures[asset].texture)
		return 0;
	*levels = textures[asset].levels;
	return textures[asset].texture;
}

#endif
/* ---------- decoding ahead */

#ifdef HUD_HIRES_DECODE_AHEAD
static void *decode_thread_main(void *unused)
{
	long asset, count = hud_hires_asset_count();

	(void)unused;
	for (asset = 0; asset < count; asset++)
	{
		const struct hud_hires_embedded *embedded = &hud_hires_embedded[asset];
		unsigned long width = 0, height = 0;
		unsigned char *pixels;

		pthread_mutex_lock(&decode_lock);
		if (decode_stopping)
		{
			pthread_mutex_unlock(&decode_lock);
			break;
		}
		if (textures[asset].decode_state != _decode_queued)
		{
			pthread_mutex_unlock(&decode_lock);
			continue;
		}
		textures[asset].decode_state = _decode_decoding;
		pthread_mutex_unlock(&decode_lock);
		pixels = png_decode((const unsigned char *)embedded->png, embedded->png_size, &width, &height);
		pthread_mutex_lock(&decode_lock);
		textures[asset].pixels = pixels;
		textures[asset].width = width;
		textures[asset].height = height;
		textures[asset].decode_state = _decode_done;
		pthread_cond_broadcast(&decode_finished);
		pthread_mutex_unlock(&decode_lock);
	}
	pthread_mutex_lock(&decode_lock);
	decode_running = 0;
	pthread_cond_broadcast(&decode_finished);
	pthread_mutex_unlock(&decode_lock);
	return NULL;
}
#endif

void hud_hires_map_unloaded(void)
{
#ifdef HUD_HIRES_DECODE_AHEAD
	long asset;

	pthread_mutex_lock(&decode_lock);
	decode_stopping = 1;
	while (decode_running)
		pthread_cond_wait(&decode_finished, &decode_lock);
	pthread_mutex_unlock(&decode_lock);
	for (asset = 0; asset < MAXIMUM_TEXTURES; asset++)
	{
		free(textures[asset].pixels);
		textures[asset].pixels = NULL;
		textures[asset].decode_state = _decode_none;
	}
#endif
}

void hud_hires_map_loaded(const long *assets, long count)
{
#ifdef HUD_HIRES_DECODE_AHEAD
	long index, queued = 0;
	pthread_t thread;

	hud_hires_map_unloaded();
	/* (none for a test's run that draws nothing, or with the high-res HUD
	off: then each is decoded when first drawn, as titles are) */
	if (!config_boolean("display.high_res_hud") || config_boolean("debug.null_renderer"))
		return;
	for (index = 0; index < count; index++)
	{
		long asset = assets[index];

		if (asset >= 0 && asset < hud_hires_asset_count() && !hud_hires_embedded[asset].title &&
			!textures[asset].texture && !textures[asset].failed)
		{
			textures[asset].decode_state = _decode_queued;
			queued++;
		}
	}
	if (!queued)
		return;
	decode_stopping = 0;
	decode_running = 1;
	if (pthread_create(&thread, NULL, decode_thread_main, NULL) == 0)
	{
		pthread_detach(thread);
	}
	else
	{
		decode_running = 0;
		for (index = 0; index < MAXIMUM_TEXTURES; index++)
			textures[index].decode_state = _decode_none;
	}
#else
	(void)assets;
	(void)count;
#endif
}
