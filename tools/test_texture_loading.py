#!/usr/bin/env python3
"""Regression tests for texture loading, decode fast paths, GPU resident lifetime,
and loading_screen state machine compilation."""
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def find_compiler():
    for name in ("clang", "gcc", "cc"):
        found = shutil.which(name)
        if found:
            return found
    llvm_clang = Path(r"C:\Program Files\LLVM\bin\clang.exe")
    if llvm_clang.is_file():
        return str(llvm_clang)
    raise RuntimeError("No C compiler found (clang/gcc/cc)")


def extract_function(source: str, name: str) -> str:
    m = re.search(rf"^[ \t]*[A-Za-z_][\w \t\*]*\b{re.escape(name)}\s*\([^;]*?\)\s*\{{", source, re.M)
    assert m, f"Function {name} not found"
    start = m.start()
    brace = source.index("{", m.start())
    depth = 0
    i = brace
    while i < len(source):
        c = source[i]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return source[start : i + 1]
        i += 1
    raise AssertionError(f"Unclosed braces in {name}")


def compile_and_run(code: str, extra_flags=None):
    cc = find_compiler()
    with tempfile.TemporaryDirectory(prefix="halo-tex-test-") as td:
        src = Path(td) / "test.c"
        exe = Path(td) / ("test.exe" if os.name == "nt" else "test")
        src.write_text(code, encoding="utf-8")
        cmd = [cc, "-std=gnu99", "-O2", "-Wall", "-Werror", "-Wno-unused-function", str(src), "-o", str(exe)]
        if extra_flags:
            cmd.extend(extra_flags)
        res = subprocess.run(cmd, capture_output=True, text=True)
        assert res.returncode == 0, f"Compile failed:\n{res.stdout}\n{res.stderr}"
        run = subprocess.run([str(exe)], capture_output=True, text=True)
        assert run.returncode == 0, f"Test failed (rc={run.returncode}):\n{run.stdout}\n{run.stderr}"
        return run.stdout


def test_dxt1_astc_fast_path_exact():
    """Verify bitreverse + 64-bit packed dxt1_astc_level and dxt1_astc_block match reference bit-for-bit."""
    src = (ROOT / "port/linux/src/xbox_textures.c").read_text(encoding="utf-8")
    astc_start = src.index("static void astc_bits(")
    astc_end = src.index("#endif\n#endif\n\nstatic GLenum compressed_format(")
    expand_helpers = "\n".join([
        extract_function(src, "expand5"),
        extract_function(src, "expand6"),
        src[astc_start:astc_end],
    ])
    harness = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int BOOL;
#define TRUE 1
#define FALSE 0
""" + expand_helpers + r"""
static void ref_astc_trit_weights(unsigned char block[16], const unsigned char *weights, unsigned long count)
{
	static unsigned char packed[243];
	static BOOL made;
	unsigned long group, position = 0;
	if (!made) {
		static BOOL filled[243];
		unsigned long bits;
		for (bits = 0; bits < 256; bits++) {
			unsigned char trits[5];
			unsigned long index;
			astc_trits_unpacked(bits, trits);
			index = trits[0] + 3 * trits[1] + 9 * trits[2] + 27 * trits[3] + 81 * trits[4];
			if (!filled[index]) { filled[index] = TRUE; packed[index] = (unsigned char)bits; }
		}
		made = TRUE;
	}
	for (group = 0; group < count; group += 5) {
		static const unsigned char group_bits[6] = { 0, 2, 4, 5, 7, 8 };
		unsigned long index = 0, scale = 1, trit, in_group = count - group < 5 ? count - group : 5;
		for (trit = 0; trit < in_group; trit++, scale *= 3)
			index += weights[group + trit] * scale;
		astc_bits(block, position, group_bits[in_group], packed[index], TRUE);
		position += group_bits[in_group];
	}
}

static void ref_dxt1_astc_block(const unsigned char *source, unsigned char block[16])
{
	unsigned long c0 = source[0] | (source[1] << 8), c1 = source[2] | (source[3] << 8);
	unsigned long indices = source[4] | (source[5] << 8) | ((unsigned long)source[6] << 16) |
		((unsigned long)source[7] << 24);
	unsigned long endpoints[2][3], sums[2], channel, texel;
	unsigned char weights[32];
	BOOL four = c0 > c1, transparent = FALSE, swap;
	unsigned long bits = 8, maximum = four ? 3 : 2;
	static const unsigned char four_weights[4] = { 0, 3, 1, 2 }, three_weights[4] = { 0, 2, 1, 0 };

	memset(block, 0, 16);
	for (texel = 0; texel < 16; texel++)
		transparent |= !four && ((indices >> (texel * 2)) & 3) == 3;
	if (transparent) bits = 7;
	endpoints[0][0] = expand5(c0 >> 11);
	endpoints[0][1] = expand6((c0 >> 5) & 0x3f);
	endpoints[0][2] = expand5(c0 & 0x1f);
	endpoints[1][0] = expand5(c1 >> 11);
	endpoints[1][1] = expand6((c1 >> 5) & 0x3f);
	endpoints[1][2] = expand5(c1 & 0x1f);
	for (texel = 0; texel < 2; texel++) {
		sums[texel] = 0;
		for (channel = 0; channel < 3; channel++) {
			if (bits == 7)
				endpoints[texel][channel] = ((endpoints[texel][channel] >> 1) << 1) | (endpoints[texel][channel] >> 7);
			sums[texel] += endpoints[texel][channel];
		}
	}
	swap = sums[1] < sums[0];
	for (texel = 0; texel < 16; texel++) {
		unsigned long index = (indices >> (texel * 2)) & 3;
		unsigned char weight = four ? four_weights[index] : three_weights[index];
		if (!four && index == 3) weight = 0;
		else if (swap) weight = (unsigned char)(maximum - weight);
		if (transparent) {
			weights[texel * 2] = weight;
			weights[texel * 2 + 1] = index != 3 ? 2 : 0;
		} else weights[texel] = weight;
	}
	astc_bits(block, 0, 11, four ? 0x042 : transparent ? 0x451 : 0x051, FALSE);
	astc_bits(block, 13, 4, transparent ? 12 : 8, FALSE);
	for (channel = 0; channel < 3; channel++) {
		astc_bits(block, 17 + channel * 2 * bits, bits, endpoints[swap][channel] >> (8 - bits), FALSE);
		astc_bits(block, 17 + (channel * 2 + 1) * bits, bits, endpoints[!swap][channel] >> (8 - bits), FALSE);
	}
	if (transparent) {
		astc_bits(block, 17 + 7 * bits, bits, 0x7f, FALSE);
		astc_bits(block, 128 - 52 - 2, 2, 3, FALSE);
		ref_astc_trit_weights(block, weights, 32);
	} else if (four) {
		for (texel = 0; texel < 16; texel++)
			astc_bits(block, texel * 2, 2, weights[texel], TRUE);
	} else ref_astc_trit_weights(block, weights, 16);
}

int main(void)
{
	/* Pairs covering: c0>c1 swap=0/1, c0<=c1 swap=0/1 opaque & transparent, c0==c1 */
	unsigned short pairs[][2] = {
		{ 0xf800, 0x001f }, /* c0>c1, swap=0 */
		{ 0xffff, 0x0000 }, /* c0>c1, swap=1 */
		{ 0x8410, 0x07e0 }, /* c0>c1, swap=1 */
		{ 0x8000, 0x7fff }, /* c0>c1, swap=0 */
		{ 0x1234, 0x5678 }, /* c0<=c1, swap=0 */
		{ 0x07e0, 0x0800 }, /* c0<=c1, swap=1 (sum 255 vs 8) */
		{ 0x4208, 0x4208 }, /* c0==c1 */
	};
	unsigned p, b, mode;
	astc_trit_table_init();
	for (p = 0; p < sizeof(pairs)/sizeof(pairs[0]); p++) {
		for (mode = 0; mode < 2; mode++) {
			for (b = 0; b < 256; b++) {
				unsigned char src[8], got[16], ref[16];
				unsigned long idx = (unsigned long)b | (((unsigned long)((b * 37 + 11) & 0xff)) << 8) |
					(((unsigned long)((b * 73 + 29) & 0xff)) << 16) | (((unsigned long)(~b & 0xff)) << 24);
				if (mode == 1)
					idx &= ~((idx & (idx >> 1)) & 0x55555555UL);
				src[0] = (unsigned char)(pairs[p][0] & 0xff);
				src[1] = (unsigned char)(pairs[p][0] >> 8);
				src[2] = (unsigned char)(pairs[p][1] & 0xff);
				src[3] = (unsigned char)(pairs[p][1] >> 8);
				src[4] = (unsigned char)(idx & 0xff);
				src[5] = (unsigned char)((idx >> 8) & 0xff);
				src[6] = (unsigned char)((idx >> 16) & 0xff);
				src[7] = (unsigned char)((idx >> 24) & 0xff);
				dxt1_astc_block(src, got);
				ref_dxt1_astc_block(src, ref);
				if (memcmp(got, ref, 16) != 0) {
					fprintf(stderr, "MISMATCH pair=%u mode=%u b=%u\n", p, mode, b);
					return 1;
				}
			}
		}
	}
	/* Also test dxt1_astc_level across 4-color, 3-color opaque, and 3-color transparent blocks */
	{
		unsigned char level_src[15 * 8], level_got[15 * 16], ref[16];
		unsigned k;
		for (k = 0; k < 15; k++) {
			unsigned pi = k < 8 ? (k & 3) : (k % (sizeof(pairs)/sizeof(pairs[0])));
			unsigned long idx = 0x13579bdfUL ^ (k * 0x11223344UL);
			if (k == 10) idx &= ~((idx & (idx >> 1)) & 0x55555555UL);
			level_src[k * 8 + 0] = (unsigned char)(pairs[pi][0] & 0xff);
			level_src[k * 8 + 1] = (unsigned char)(pairs[pi][0] >> 8);
			level_src[k * 8 + 2] = (unsigned char)(pairs[pi][1] & 0xff);
			level_src[k * 8 + 3] = (unsigned char)(pairs[pi][1] >> 8);
			level_src[k * 8 + 4] = (unsigned char)(idx & 0xff);
			level_src[k * 8 + 5] = (unsigned char)((idx >> 8) & 0xff);
			level_src[k * 8 + 6] = (unsigned char)((idx >> 16) & 0xff);
			level_src[k * 8 + 7] = (unsigned char)((idx >> 24) & 0xff);
		}
		dxt1_astc_level(level_src, 20, 12, level_got);
		for (k = 0; k < 15; k++) {
			ref_dxt1_astc_block(level_src + k * 8, ref);
			if (memcmp(level_got + k * 16, ref, 16) != 0) {
				fprintf(stderr, "LEVEL MISMATCH block=%u\n", k);
				return 2;
			}
		}
	}
	return 0;
}
"""
    compile_and_run(harness, extra_flags=["-Wno-int-to-pointer-cast", "-Wno-int-to-void-pointer-cast", "-Wno-void-pointer-to-int-cast"])


def test_decode_level_fast_paths_exact():
    """Verify O(1) Morton carry decode_level & decode_level_rgb565 match convert_texel bit-for-bit."""
    src = (ROOT / "port/linux/src/xbox_textures.c").read_text(encoding="utf-8")
    decode_end = src.index("/* ---------- DXT decoding")
    keep_funcs = "\n".join([
        src[src.index("enum texel_kind") : src.index("static BOOL kind_compressed")],
        extract_function(src, "level_dimension"),
        src[src.index("struct swizzle_masks\n") : src.index("/* ---------- texel conversion")],
        src[src.index("static unsigned long expand5") : decode_end],
    ])
    harness = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int BOOL;
typedef unsigned long DWORD;
typedef unsigned long D3DCOLOR;
#define TRUE 1
#define FALSE 0
struct xgpu_texture_description {
	DWORD format;
	unsigned long width, height, depth, levels;
	BOOL cube_map, linear, compressed;
	unsigned long pitch;
};
""" + keep_funcs + r"""
static unsigned long ref_spread(unsigned long mask, unsigned long value)
{
	unsigned long result = 0, bit = 1;
	while (value && bit) {
		if (mask & bit) {
			if (value & 1) result |= bit;
			value >>= 1;
		}
		bit <<= 1;
	}
	return result;
}

static void ref_decode_swizzled(const struct xgpu_texture_description *d, const unsigned char *source,
	const D3DCOLOR *palette, unsigned long *dst)
{
	struct format_information info = format_information(d->format);
	struct swizzle_masks masks = swizzle_masks(d->width, d->height, d->depth);
	unsigned long x, y, z;
	for (z = 0; z < d->depth; z++) {
		unsigned long zo = ref_spread(masks.z, z);
		for (y = 0; y < d->height; y++) {
			unsigned long yo = ref_spread(masks.y, y) | zo;
			for (x = 0; x < d->width; x++) {
				const unsigned char *tx = source + (ref_spread(masks.x, x) | yo) * info.bytes;
				dst[(z * d->height + y) * d->width + x] = convert_texel(info.kind, tx, palette, x, tx);
			}
		}
	}
}

int main(void)
{
	DWORD fmts[] = { 0x06, 0x07, 0x05, 0x02, 0x04, 0x00, 0x01, 0x19, 0x1a, 0x0b, 0x28 };
	D3DCOLOR pal[256];
	unsigned char raw[64 * 32 * 4 * 4];
	unsigned long got[64 * 32 * 4], ref[64 * 32 * 4];
	unsigned short got565[64 * 32 * 4];
	unsigned i, f;
	for (i = 0; i < 256; i++) pal[i] = 0xff000000UL | (i << 16) | ((255 - i) << 8) | ((i * 7) & 0xff);
	for (i = 0; i < sizeof(raw); i++) raw[i] = (unsigned char)((i * 131 + 17) & 0xff);

	unsigned long dims[][3] = {
		{ 4, 4, 1 }, { 16, 4, 1 }, { 4, 16, 1 }, { 64, 32, 1 }, { 2, 2, 1 }, { 64, 32, 4 }
	};
	unsigned d_idx;
	for (d_idx = 0; d_idx < sizeof(dims)/sizeof(dims[0]); d_idx++) {
		unsigned long w = dims[d_idx][0], h = dims[d_idx][1], dp = dims[d_idx][2];
		for (f = 0; f < sizeof(fmts)/sizeof(fmts[0]); f++) {
			struct xgpu_texture_description d;
			memset(&d, 0, sizeof(d));
			d.format = fmts[f];
			d.width = w; d.height = h; d.depth = dp; d.levels = 1;
			if (!decode_level(&d, 0, raw, pal, got)) return 2;
			ref_decode_swizzled(&d, raw, pal, ref);
			if (memcmp(got, ref, w * h * dp * sizeof(unsigned long)) != 0) {
				fprintf(stderr, "MISMATCH fmt=0x%lx %lux%lux%lu\n", d.format, w, h, dp);
				return 1;
			}
		}
	}
	/* Verify native decode_level_16 & decode_level_8 (2D 4x4 SIMD + 3D + linear) match decode_level */
	{
		unsigned char got8[64 * 32 * 4];
		struct xgpu_texture_description d;
		for (d_idx = 0; d_idx < sizeof(dims)/sizeof(dims[0]); d_idx++) {
			unsigned long w = dims[d_idx][0], h = dims[d_idx][1], dp = dims[d_idx][2], n = w * h * dp;
			memset(&d, 0, sizeof(d));
			d.format = 0x05; d.width = w; d.height = h; d.depth = dp; d.levels = 1;
			decode_level(&d, 0, raw, NULL, ref);
			decode_level_16(&d, 0, raw, got565);
			for (i = 0; i < n; i++) {
				unsigned long v = got565[i];
				unsigned long expanded = rgba(255, expand5(v >> 11), expand6((v >> 5) & 0x3f), expand5(v & 0x1f));
				if (expanded != ref[i]) { fprintf(stderr, "RGB565 swizzled mismatch %lux%lux%lu at %u\n", w, h, dp, i); return 3; }
			}
			memset(&d, 0, sizeof(d));
			d.format = 0x00; d.width = w; d.height = h; d.depth = dp; d.levels = 1;
			decode_level(&d, 0, raw, NULL, ref);
			decode_level_8(&d, 0, raw, got8);
			for (i = 0; i < n; i++) {
				if (rgba(255, got8[i], got8[i], got8[i]) != ref[i]) { fprintf(stderr, "R8 swizzled mismatch %lux%lux%lu at %u\n", w, h, dp, i); return 5; }
			}
		}
		memset(&d, 0, sizeof(d));
		d.format = 0x05; d.width = 64; d.height = 32; d.depth = 1; d.levels = 1; d.linear = TRUE; d.pitch = 60 * 2;
		decode_level(&d, 0, raw, NULL, ref);
		decode_level_16(&d, 0, raw, got565);
		for (i = 0; i < 64 * 32; i++) {
			unsigned long x = i % 64;
			unsigned long v = got565[i];
			unsigned long expanded = x < 60 ? rgba(255, expand5(v >> 11), expand6((v >> 5) & 0x3f), expand5(v & 0x1f)) : 0;
			if (expanded != ref[i] || (x >= 60 && v != 0)) { fprintf(stderr, "RGB565 linear mismatch at %u\n", i); return 4; }
		}
		memset(&d, 0, sizeof(d));
		d.format = 0x00; d.width = 64; d.height = 32; d.depth = 1; d.levels = 1; d.linear = TRUE; d.pitch = 60;
		decode_level(&d, 0, raw, NULL, ref);
		decode_level_8(&d, 0, raw, got8);
		for (i = 0; i < 64 * 32; i++) {
			unsigned long x = i % 64;
			unsigned long expanded = x < 60 ? rgba(255, got8[i], got8[i], got8[i]) : 0;
			if (expanded != ref[i] || (x >= 60 && got8[i] != 0)) { fprintf(stderr, "R8 linear mismatch at %u\n", i); return 6; }
		}
	}
	return 0;
}
"""
    compile_and_run(harness, extra_flags=["-Wno-int-to-pointer-cast", "-Wno-int-to-void-pointer-cast", "-Wno-void-pointer-to-int-cast"])


def test_dxt_decode_level_exact():
    """Verify division-free dxt_decode_level matches reference dividing decoder bit-for-bit across DXT1/3/5 and edge sizes."""
    src = (ROOT / "port/linux/src/xbox_textures.c").read_text(encoding="utf-8")
    dxt_start = src.index("/* ---------- DXT decoding")
    dxt_end = src.index("#ifdef HALO_GLES\n#ifdef HALO_ANDROID")
    keep_funcs = "\n".join([
        src[src.index("enum texel_kind") : src.index("struct format_information")],
        extract_function(src, "expand5"),
        extract_function(src, "expand6"),
        extract_function(src, "expand4"),
        extract_function(src, "rgba"),
        src[dxt_start:dxt_end],
    ])
    harness = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int BOOL;
#define TRUE 1
#define FALSE 0
""" + keep_funcs + r"""
static unsigned long ref_mix(unsigned long a, unsigned long b, unsigned long wa, unsigned long wb, unsigned long div)
{
	unsigned long r = 0; int s;
	for (s = 0; s < 24; s += 8)
		r |= ((((a >> s) & 0xff) * wa + ((b >> s) & 0xff) * wb) / div) << s;
	return r | 0xff000000UL;
}

static void ref_dxt_decode(unsigned char kind, const unsigned char *source, unsigned long width, unsigned long height,
	unsigned long depth, unsigned long *dst)
{
	unsigned long bx_n = (width + 3) / 4, by_n = (height + 3) / 4;
	unsigned long bb = kind == _texel_dxt1 ? 8 : 16;
	unsigned long z, by, bx, y, x;
	for (z = 0; z < depth; z++)
		for (by = 0; by < by_n; by++)
			for (bx = 0; bx < bx_n; bx++) {
				const unsigned char *blk = source + ((z * by_n + by) * bx_n + bx) * bb;
				const unsigned char *cb = kind == _texel_dxt1 ? blk : blk + 8;
				unsigned long c0 = cb[0] | ((unsigned long)cb[1] << 8);
				unsigned long c1 = cb[2] | ((unsigned long)cb[3] << 8);
				unsigned long cbits = cb[4] | ((unsigned long)cb[5] << 8) | ((unsigned long)cb[6] << 16) | ((unsigned long)cb[7] << 24);
				unsigned long pal[4], cols[16], al[16]; int i;
				pal[0] = color565(c0); pal[1] = color565(c1);
				if (c0 > c1 || kind != _texel_dxt1) {
					pal[2] = ref_mix(pal[0], pal[1], 2, 1, 3);
					pal[3] = ref_mix(pal[0], pal[1], 1, 2, 3);
				} else {
					pal[2] = ref_mix(pal[0], pal[1], 1, 1, 2);
					pal[3] = 0;
				}
				for (i = 0; i < 16; i++) cols[i] = pal[(cbits >> (i * 2)) & 3];
				if (kind == _texel_dxt1) {
					for (i = 0; i < 16; i++) al[i] = cols[i] >> 24;
				} else if (kind == _texel_dxt3) {
					for (i = 0; i < 16; i++) al[i] = expand4((blk[i / 2] >> ((i & 1) * 4)) & 0xf);
				} else {
					unsigned long a0 = blk[0], a1 = blk[1], v[8];
					unsigned long long ab = 0; int b;
					for (b = 0; b < 6; b++) ab |= (unsigned long long)blk[2 + b] << (b * 8);
					v[0] = a0; v[1] = a1;
					if (a0 > a1) { for (i = 2; i < 8; i++) v[i] = ((8 - i) * a0 + (i - 1) * a1) / 7; }
					else { for (i = 2; i < 6; i++) v[i] = ((6 - i) * a0 + (i - 1) * a1) / 5; v[6] = 0; v[7] = 255; }
					for (i = 0; i < 16; i++) al[i] = v[(ab >> (i * 3)) & 7];
				}
				for (y = 0; y < 4; y++)
					for (x = 0; x < 4; x++) {
						unsigned long px = bx * 4 + x, py = by * 4 + y;
						if (px < width && py < height)
							dst[(z * height + py) * width + px] = (cols[y * 4 + x] & 0x00ffffffUL) | (al[y * 4 + x] << 24);
					}
			}
}

int main(void)
{
	unsigned char kinds[] = { _texel_dxt1, _texel_dxt3, _texel_dxt5 };
	unsigned long dims[][3] = { { 12, 8, 2 }, { 5, 3, 2 }, { 2, 2, 1 }, { 1, 1, 1 } };
	unsigned char raw[64 * 16];
	unsigned long got[12 * 8 * 2], ref[12 * 8 * 2];
	unsigned i, k, d;
	for (i = 0; i < sizeof(raw); i++) raw[i] = (unsigned char)((i * 197 + 53) & 0xff);
	/* Ensure both a0>a1 and a0<=a1 and c0>c1 and c0<=c1 occur in raw blocks */
	raw[0] = 0xff; raw[1] = 0x00; raw[16] = 0x00; raw[17] = 0xff;
	raw[8] = 0x00; raw[9] = 0xf8; raw[10] = 0x1f; raw[11] = 0x00;
	raw[24] = 0x1f; raw[25] = 0x00; raw[26] = 0x00; raw[27] = 0xf8;
	for (k = 0; k < 3; k++) {
		for (d = 0; d < 4; d++) {
			unsigned long n = dims[d][0] * dims[d][1] * dims[d][2];
			dxt_decode_level(kinds[k], raw, dims[d][0], dims[d][1], dims[d][2], got);
			ref_dxt_decode(kinds[k], raw, dims[d][0], dims[d][1], dims[d][2], ref);
			if (memcmp(got, ref, n * sizeof(unsigned long)) != 0) {
				fprintf(stderr, "DXT mismatch kind=%u dim=%u\n", k, d);
				return 1;
			}
		}
	}
	return 0;
}
"""
    compile_and_run(harness, extra_flags=["-Wno-int-to-pointer-cast", "-Wno-int-to-void-pointer-cast", "-Wno-void-pointer-to-int-cast"])


def test_texture_name_pool_batching():
    """Verify xgpu_texture_get batches glGenTextures(1024) and recycles skipped HUD-override handles."""
    src = (ROOT / "port/linux/src/xbox_textures.c").read_text(encoding="utf-8")
    struct_slice = src[src.index("struct texture_entry\n") : src.index("/* (every bit of the three mixed")]
    funcs = "\n".join([
        extract_function(src, "bucket_index"),
        extract_function(src, "palette_hash"),
        extract_function(src, "texture_entry_pixels_valid"),
        extract_function(src, "xgpu_texture_get"),
        extract_function(src, "xgpu_texture_prepare"),
    ])
    harness = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef unsigned long DWORD;
typedef unsigned int GLuint, GLenum;
typedef unsigned long D3DCOLOR;
typedef int BOOL;
typedef unsigned long long Uint64;
#define TRUE 1
#define FALSE 0
#define GL_TEXTURE_2D 1
#define GL_TEXTURE_CUBE_MAP 2
#define GL_TEXTURE_3D 3
#define D3DFORMAT_FORMAT_MASK 255
#define D3DFORMAT_FORMAT_SHIFT 0
#define PLATFORM_PHYSICAL_TO_VIRTUAL(x) ((void *)(uintptr_t)(x))
struct xgpu_texture_description {
	unsigned long width, height, depth, levels, format;
	BOOL cube_map;
};
static BOOL xgpu_mcc_texture_get(const DWORD *r,const D3DCOLOR *p,GLuint *t,GLenum *g,struct xgpu_texture_description *d) { (void)r;(void)p;(void)t;(void)g;(void)d; return FALSE; }
static unsigned long gen_calls = 0, del_calls = 0, next_tex = 0, gen_single_mode = 0, override_hit = 0;
static unsigned long memory_watch_serial(void) { return 1; }
static unsigned long memory_watch_generation(unsigned long a,unsigned long s) { (void)a;(void)s; return 1; }
static void memory_watch_protect(unsigned long a,unsigned long s) { (void)a;(void)s; }
static BOOL config_boolean(const char *s) { (void)s; return FALSE; }
static void platform_log(const char *s,...) { (void)s; }
static void xgpu_texture_describe(DWORD f,DWORD s,struct xgpu_texture_description *d) { (void)f;(void)s; memset(d,0,sizeof(*d)); d->width=d->height=16; d->depth=d->levels=1; }
static BOOL texture_size_supported(const struct xgpu_texture_description *d) { (void)d; return TRUE; }
static unsigned long xgpu_texture_face_size(const struct xgpu_texture_description *d) { (void)d; return 1024; }
static unsigned long xgpu_texture_level_offset(const struct xgpu_texture_description *d,unsigned long l) { (void)d;(void)l; return 1024; }
static void glGenTextures(int n, GLuint *t) {
	int i, count = gen_single_mode ? 1 : n;
	gen_calls++;
	for (i = 0; i < count; i++) t[i] = (GLuint)++next_tex;
}
static void glDeleteTextures(int n, const GLuint *t) { (void)t; del_calls += (unsigned long)n; }
static void xgpu_gl_state_invalidate(void) {}
static long hud_hires_override_find(unsigned long a,unsigned long w,unsigned long h,unsigned long b) { (void)a;(void)w;(void)h;(void)b; return override_hit ? 0 : -1; }
static GLuint hud_hires_override_texture(long i,unsigned long *l) { (void)i;(void)l; return 0; }
static BOOL platform_is_contiguous(void *p) { (void)p; return TRUE; }
static unsigned char custom_edition_texels_order(unsigned long a) { (void)a; return 0; }
static void xgpu_statistics_texture_upload(unsigned long s) { (void)s; }
static void upload(GLuint t,GLenum g,const struct xgpu_texture_description *d,const unsigned char *b,const D3DCOLOR *p,unsigned char c) { (void)t;(void)g;(void)d;(void)b;(void)p;(void)c; }
""" + struct_slice + r"""
static GLuint texture_entry_result(struct texture_entry *e,GLenum *t,struct xgpu_texture_description *d) { *t=e->target; *d=e->description; return e->texture; }
""" + funcs + r"""
int main(void)
{
	GLenum tgt;
	struct xgpu_texture_description desc;
	unsigned long i;

	/* 1024 unique textures must take exactly 1 glGenTextures(1024) call */
	for (i = 0; i < 1024; i++) {
		DWORD r[5] = { 0, (DWORD)(0x10000000UL + i * 4096UL), 0, 0x0c, 0 };
		if (!xgpu_texture_get(r, NULL, &tgt, &desc)) return 1;
	}
	if (gen_calls != 1 || texture_name_pool_count != 0) return 2;

	/* Next texture refills a new batch of 1024 (leaving 1023 in pool) */
	{
		DWORD r[5] = { 0, 0x20000000UL, 0, 0x0c, 0 };
		if (!xgpu_texture_get(r, NULL, &tgt, &desc)) return 3;
	}
	if (gen_calls != 2 || texture_name_pool_count != 1023) return 4;

	/* Skipped HUD override during preupload recycles the texture name back to pool (0 glDeleteTextures) */
	override_hit = 1;
	for (i = 0; i < 20; i++) {
		DWORD r[5] = { 0, (DWORD)(0x30000000UL + i * 4096UL), 0, 0x0c, 0 };
		if (xgpu_texture_prepare(r, NULL) != 0) return 5;
	}
	if (del_calls != 0 || texture_name_pool_count != 1023 || gen_calls != 2) return 6;

	/* Single-element glGenTextures stub (like test_android_ce_texture_cache.py) still works cleanly */
	override_hit = 0;
	texture_name_pool_count = 0;
	gen_single_mode = 1;
	gen_calls = 0;
	for (i = 0; i < 5; i++) {
		DWORD r[5] = { 0, (DWORD)(0x40000000UL + i * 4096UL), 0, 0x0c, 0 };
		if (!xgpu_texture_get(r, NULL, &tgt, &desc)) return 7;
	}
	if (gen_calls != 5) return 8;
	return 0;
}
"""
    compile_and_run(harness, extra_flags=["-Wno-unused-variable", "-Wno-int-to-pointer-cast", "-Wno-int-to-void-pointer-cast", "-Wno-void-pointer-to-int-cast"])


def test_resident_gpu_lifetime():
    """Verify resident xbox_texture_cache entries survive 30s sweeps and drop on forget/flush."""
    src = (ROOT / "port/linux/src/xbox_textures.c").read_text(encoding="utf-8")
    defs = "\n".join(
        re.findall(r"^#define TEXTURE_\w+.*$", src, re.M)
        + re.findall(r"^static (?:unsigned long|Uint64) texture_(?:frame|drop_serial|sweep_\w+|next_sweep)\b.*;$", src, re.M)
    )
    funcs = "\n".join([
        extract_function(src, "bucket_index"),
        extract_function(src, "xgpu_texture_cache_set_resident_range"),
        extract_function(src, "xgpu_texture_cache_forget_header"),
        extract_function(src, "xgpu_texture_cache_flush_resident"),
        extract_function(src, "xgpu_texture_cache_begin_frame"),
    ])
    harness = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int BOOL;
typedef unsigned long DWORD;
typedef unsigned long long Uint64;
typedef unsigned int GLuint;
#define TRUE 1
#define FALSE 0
struct texture_entry {
	struct texture_entry *next;
	DWORD data, format_word, size_word;
	GLuint texture;
	struct { unsigned long width, height; } description;
	unsigned long address, generation, last_used_frame;
	GLuint hud_upscale;
};
""" + defs + r"""
static struct texture_entry *texture_buckets[TEXTURE_BUCKET_COUNT];
#define RECENT_TEXTURE_COUNT 512
static struct { struct texture_entry *entry; } recent_textures[RECENT_TEXTURE_COUNT];
static Uint64 clock_ms = 0;
static unsigned long deleted_count = 0;
static Uint64 SDL_GetTicks(void) { return clock_ms; }
static int xgpu_gl_ready(void) { return 1; }
static void glDeleteTextures(int n, const GLuint *t) { (void)t; deleted_count += (unsigned long)n; }
static void xgpu_gl_state_invalidate(void) {}
static unsigned long hud_hires_settings_changed(void) { return 0; }
static int hud_hires_bitmap_affected(unsigned long a, long w, long h, unsigned long c) { (void)a;(void)w;(void)h;(void)c; return 0; }
""" + funcs + r"""
static void add_entry(DWORD data, unsigned long addr, GLuint tex)
{
	unsigned long b = bucket_index(data, 0x0c, 0);
	struct texture_entry *e = calloc(1, sizeof(*e));
	e->data = data; e->format_word = 0x0c; e->size_word = 0;
	e->address = addr; e->texture = tex; e->last_used_frame = texture_frame;
	e->next = texture_buckets[b];
	texture_buckets[b] = e;
}

static int count_live(void)
{
	int n = 0; unsigned long i;
	for (i = 0; i < TEXTURE_BUCKET_COUNT; i++) {
		struct texture_entry *e;
		for (e = texture_buckets[i]; e; e = e->next) n++;
	}
	return n;
}

int main(void)
{
	DWORD hdr[5] = { 0, 0x10000000UL, 0, 0x0c, 0 };
	xgpu_texture_cache_set_resident_range((const void *)0x90000000UL, 0x01600000UL);
	add_entry(0x10000000UL, 0x90000000UL, 1); /* resident #1 */
	add_entry(0x10004000UL, 0x90004000UL, 2); /* resident #2 */
	add_entry(0x01000000UL, 0x81000000UL, 3); /* dynamic (outside resident range) */

	/* Advance 60 seconds without touching any entry */
	for (int s = 0; s <= 60; s++) {
		clock_ms = (Uint64)s * 1000;
		xgpu_texture_cache_begin_frame();
	}
	/* Dynamic entry dropped; both resident entries preserved! */
	if (count_live() != 2 || deleted_count != 1) return 1;

	/* O(1) eviction forget removes resident #1 only */
	xgpu_texture_cache_forget_header(hdr);
	if (count_live() != 1 || deleted_count != 2) return 2;

	/* Map unload flush removes remaining resident #2 */
	xgpu_texture_cache_flush_resident();
	if (count_live() != 0 || deleted_count != 3 || texture_drop_serial != 4) return 3;
	return 0;
}
"""
    compile_and_run(harness, extra_flags=["-Wno-int-to-pointer-cast", "-Wno-int-to-void-pointer-cast", "-Wno-void-pointer-to-int-cast"])


def test_loading_screen_state_machine():
    """Compile port/linux/game/loading_screen.c in gnu89 -Wall -Werror and verify defer/immediate/progress/teardown."""
    src_path = ROOT / "port/linux/game/loading_screen.c"
    hdr_dir = ROOT / "port/linux/game"
    cc = find_compiler()
    with tempfile.TemporaryDirectory(prefix="halo-loading-test-") as td:
        td_path = Path(td)
        (td_path / "interface").mkdir()
        (td_path / "rasterizer/xbox").mkdir(parents=True)
        (td_path / "cseries.h").write_text(
            "typedef float real;\ntypedef int boolean;\n#define TRUE 1\n#define FALSE 0\n",
            encoding="utf-8",
        )
        (td_path / "interface/progress_bar.h").write_text(
            "void progress_bar_eachframe(void); void progress_bar_begin(int capture); "
            "void progress_bar_display(real p); void progress_bar_end(void); int progress_bar_is_active(void);\n",
            encoding="utf-8",
        )
        (td_path / "xtl.h").write_text(
            "typedef unsigned long DWORD;\n"
            "typedef struct { unsigned long Width, Height; float MaxZ; } D3DVIEWPORT8;\n"
            "typedef struct { unsigned long Width, Height; } D3DSURFACE_DESC;\n"
            "typedef struct { int dummy; } IDirect3DSurface8;\n"
            "typedef struct { int dummy; } IDirect3DDevice8;\n"
            "DWORD GetTickCount(void);\n"
            "long IDirect3DDevice8_GetBackBuffer(IDirect3DDevice8 *d, int i, int t, IDirect3DSurface8 **s);\n"
            "long IDirect3DSurface8_GetDesc(IDirect3DSurface8 *s, D3DSURFACE_DESC *desc);\n"
            "void IDirect3DDevice8_SetRenderTarget(IDirect3DDevice8 *d, IDirect3DSurface8 *s, void *z);\n"
            "void IDirect3DSurface8_Release(IDirect3DSurface8 *s);\n"
            "void IDirect3DDevice8_SetViewport(IDirect3DDevice8 *d, D3DVIEWPORT8 *vp);\n"
            "void IDirect3DDevice8_BeginScene(IDirect3DDevice8 *d);\n"
            "void IDirect3DDevice8_EndScene(IDirect3DDevice8 *d);\n"
            "void IDirect3DDevice8_Present(IDirect3DDevice8 *d, void *a, void *b, void *c, void *e);\n",
            encoding="utf-8",
        )
        (td_path / "rasterizer/xbox/rasterizer_xbox.h").write_text(
            "extern IDirect3DDevice8 *global_d3d_device;\n",
            encoding="utf-8",
        )
        driver = td_path / "driver.c"
        driver.write_text(
            r"""
#include <stdio.h>
#include "cseries.h"
#include "xtl.h"
#include "loading_screen.h"

static IDirect3DDevice8 fake_dev;
static IDirect3DSurface8 fake_surf;
IDirect3DDevice8 *global_d3d_device = &fake_dev;

static DWORD tick_ms = 1000;
static int pb_active = 0, pb_begins = 0, pb_ends = 0, pb_displays = 0, pb_eachframes = 0, presents = 0;
static int last_begin_skip_capture = -1;
static float last_progress = -1.0f;

DWORD GetTickCount(void) { return tick_ms; }
int config_boolean(char const *name) { (void)name; return 0; }
int config_server_mode_enabled(void) { return 0; }
static int pulsing_depth = 0;
void halo_loading_screen_set_pulsing(int pulsing) { pulsing_depth = pulsing; }
void progress_bar_eachframe(void) { pb_eachframes++; }
void progress_bar_begin(int capture) { pb_active = 1; pb_begins++; last_begin_skip_capture = capture; }
void progress_bar_display(real p) { pb_displays++; last_progress = p; }
void progress_bar_end(void) { pb_active = 0; pb_ends++; }
int progress_bar_is_active(void) { return pb_active; }
long IDirect3DDevice8_GetBackBuffer(IDirect3DDevice8 *d, int i, int t, IDirect3DSurface8 **s) {
	(void)d; (void)i; (void)t; *s = &fake_surf; return 0;
}
long IDirect3DSurface8_GetDesc(IDirect3DSurface8 *s, D3DSURFACE_DESC *desc) {
	(void)s; desc->Width = 640; desc->Height = 480; return 0;
}
void IDirect3DDevice8_SetRenderTarget(IDirect3DDevice8 *d, IDirect3DSurface8 *s, void *z) { (void)d;(void)s;(void)z; }
void IDirect3DSurface8_Release(IDirect3DSurface8 *s) { (void)s; }
void IDirect3DDevice8_SetViewport(IDirect3DDevice8 *d, D3DVIEWPORT8 *vp) { (void)d;(void)vp; }
void IDirect3DDevice8_BeginScene(IDirect3DDevice8 *d) { (void)d; }
void IDirect3DDevice8_EndScene(IDirect3DDevice8 *d) { (void)d; }
void IDirect3DDevice8_Present(IDirect3DDevice8 *d, void *a, void *b, void *c, void *e) {
	(void)d;(void)a;(void)b;(void)c;(void)e; presents++;
}

int main(void)
{
	/* 1. Fast warm reload (<250 ms): never flashes progress_bar */
	if (loading_screen_begin(0) != 0) return 1;
	tick_ms += 100;
	loading_screen_set_progress(0.5f);
	tick_ms += 100;
	loading_screen_end(1);
	if (pb_begins != 0 || presents != 0 || loading_screen_is_active()) return 2;

	/* 2. Slow load (>=250 ms): shows, paces at 50 ms, monotone progress, finishes at 1.0 */
	loading_screen_begin(0);
	tick_ms += 260;
	loading_screen_set_progress(0.4f);
	if (pb_begins != 1 || presents != 1 || last_progress < 0.39f || pulsing_depth != 0) return 3;
	/* 10 ms later: throttled */
	tick_ms += 10;
	loading_screen_set_progress(0.2f); /* non-monotone ignored */
	if (presents != 1) return 4;
	/* 55 ms later: draws with kept 0.4f */
	tick_ms += 55;
	loading_screen_pulse();
	if (presents != 2 || last_progress < 0.39f) return 5;
	loading_screen_end(1);
	if (pb_ends != 1 || presents != 3 || last_progress < 0.99f || loading_screen_is_active()) return 6;

	/* 3. Precache handoff: note_precached + begin(0) within 1000 ms starts immediately,
	resets progress_bar state via eachframe(), and passes skip_frame_capture=TRUE. */
	tick_ms += 500;
	loading_screen_note_precached();
	tick_ms += 200;
	{
		int ef_before = pb_eachframes;
		if (loading_screen_begin(0) != 1 || pb_begins != 2 ||
			last_begin_skip_capture != 1 || pb_eachframes != ef_before + 1)
			return 7;
	}
	/* End(1) before any frame was presented must NOT draw progress=1.0f (prevents 0/0 NaN). */
	loading_screen_end(1);
	if (pb_ends != 2 || presents != 3 || pb_displays != 3 || loading_screen_is_active()) return 8;

	/* 4. Clamp set_progress(1.0f) to <= 0.99f so first draw never sets initial_progress == 1.0f. */
	loading_screen_begin(1);
	loading_screen_set_progress(1.0f);
	if (presents != 4 || last_progress > 0.991f) return 9;
	loading_screen_end(0);
	if (pb_ends != 3 || presents != 4 || pb_displays != 4 || loading_screen_is_active()) return 10;
	return 0;
}
""",
            encoding="utf-8",
        )
        exe = td_path / ("test.exe" if os.name == "nt" else "test")
        cmd = [
            cc, "-std=gnu89", "-O2", "-Wall", "-Werror",
            f"-I{td_path}", f"-I{hdr_dir}",
            str(src_path), str(driver), "-o", str(exe),
        ]
        res = subprocess.run(cmd, capture_output=True, text=True)
        assert res.returncode == 0, f"loading_screen gnu89 compile failed:\n{res.stdout}\n{res.stderr}"
        run = subprocess.run([str(exe)], capture_output=True, text=True)
        assert run.returncode == 0, f"loading_screen test failed (rc={run.returncode}):\n{run.stdout}\n{run.stderr}"


def test_upload_plan_desktop_android_web():
    """Verify upload_plan_build selects native compact formats, immutable storage, and WebGL 2 constraints."""
    src = (ROOT / "port/linux/src/xbox_textures.c").read_text(encoding="utf-8")
    plan_block = src[src.index("enum upload_pixel_format\n") : src.index("static void upload_begin_gl(")]
    common_hdr = r"""
#include <stdio.h>
#include <string.h>
typedef int BOOL;
typedef unsigned int DWORD;
typedef unsigned int GLenum;
typedef unsigned int GLuint;
#define TRUE 1
#define FALSE 0
#define GL_TEXTURE_2D 0x0de1
#define GL_TEXTURE_3D 0x806f
#define GL_TEXTURE_CUBE_MAP 0x8513
#define GL_RGBA8 0x8058
#define GL_RGB565 0x8d62
#define GL_R8 0x8229
#define GL_RG8 0x822b
#define GL_RGBA 0x1908
#define GL_RGB 0x1907
#define GL_RED 0x1903
#define GL_RG 0x8227
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83f1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83f2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83f3
#define GL_COMPRESSED_RGBA_ASTC_4x4_KHR 0x93b0
#define D3DTEXTURE_CUBEFACE_ALIGNMENT 128
#define _custom_edition_channels_xbox 0
#define _custom_edition_channels_multipurpose 1
struct xgpu_texture_description {
	DWORD format;
	unsigned long width, height, depth, levels;
	BOOL cube_map, linear, compressed;
	unsigned long pitch;
};
enum texel_kind {
	_texel_unknown,
	_texel_a8r8g8b8, _texel_x8r8g8b8, _texel_r5g6b5, _texel_a1r5g5b5, _texel_x1r5g5b5, _texel_a4r4g4b4,
	_texel_l8, _texel_al8, _texel_a8, _texel_a8l8, _texel_p8, _texel_g8b8, _texel_r8b8, _texel_r6g5b5,
	_texel_l16, _texel_v16u16, _texel_a8b8g8r8, _texel_b8g8r8a8, _texel_r8g8b8a8, _texel_r5g5b5a1,
	_texel_r4g4b4a4, _texel_yuy2, _texel_uyvy, _texel_d24s8, _texel_d16,
	_texel_dxt1, _texel_dxt3, _texel_dxt5,
};
struct format_information { unsigned char kind; unsigned char bytes; unsigned char linear; };
""" + extract_function(src, "format_information") + "\n" \
    + extract_function(src, "floor_log2") + "\n" \
    + extract_function(src, "level_dimension") + "\n" \
    + extract_function(src, "level_bytes") + "\n" \
    + extract_function(src, "xgpu_texture_level_offset") + "\n" \
    + extract_function(src, "xgpu_texture_face_size") + "\n" \
    + extract_function(src, "compressed_format") + "\n"

    # 1. Desktop GL 4.5
    desktop = common_hdr + plan_block + r"""
int main(void) {
	struct upload_plan p;
	struct xgpu_texture_description d = { 0 };
	/* DXT1 2D -> direct compressed + immutable storage */
	d.format = 0x0c; d.width = 256; d.height = 256; d.depth = 1; d.levels = 12; d.compressed = TRUE;
	upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (!p.direct_compressed || !p.use_storage || p.levels != 9 || p.internal_format != GL_COMPRESSED_RGBA_S3TC_DXT1_EXT) return 1;
	/* L8 -> native R8 + storage; A8L8 -> native RG8 + storage; R5G6B5 -> native RGB565 + storage */
	d.compressed = FALSE; d.levels = 4;
	d.format = 0x00; upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (p.internal_format != GL_R8 || p.bytes_per_texel != 1 || !p.use_storage) return 2;
	d.format = 0x1a; upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (p.internal_format != GL_RG8 || p.bytes_per_texel != 2 || !p.use_storage) return 3;
	d.format = 0x05; upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (p.internal_format != GL_RGB565 || p.bytes_per_texel != 2 || !p.use_storage) return 4;
	/* 3D DXT skips compressed storage */
	d.format = 0x0c; d.depth = 8; d.compressed = TRUE;
	upload_plan_build(&p, GL_TEXTURE_3D, &d, 0);
	if (!p.direct_compressed || p.use_storage) return 5;
	return 0;
}
"""
    compile_and_run(desktop)

    # 2. Android GLES (no S3TC, with ASTC)
    android = "#define HALO_GLES 1\n#define HALO_ANDROID 1\n" + common_hdr + r"""
struct xgpu_capabilities { BOOL s3tc; BOOL astc; };
static struct xgpu_capabilities xgpu_capabilities = { FALSE, TRUE };
static unsigned long config_changes(void) { return 1; }
static int config_boolean(const char *n) { (void)n; return 1; }
""" + plan_block + r"""
int main(void) {
	struct upload_plan p;
	struct xgpu_texture_description d = { 0 };
	d.format = 0x0c; d.width = 128; d.height = 128; d.depth = 1; d.levels = 8; d.compressed = TRUE;
	upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (!p.use_astc || p.direct_compressed || !p.use_storage || p.internal_format != GL_COMPRESSED_RGBA_ASTC_4x4_KHR) return 1;
	d.format = 0x0f; /* DXT5 -> CPU decode to RGBA8 + immutable storage */
	upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (!p.decode_compressed || p.use_astc || !p.use_storage || p.internal_format != GL_RGBA8) return 2;
	return 0;
}
"""
    compile_and_run(android)

    # 3. WebGL 2 (S3TC enabled, no texture swizzle, texStorage2D rejects S3TC)
    web = "#define HALO_GLES 1\n#define HALO_WEB 1\n" + common_hdr + r"""
struct xgpu_capabilities { BOOL s3tc; BOOL astc; };
static struct xgpu_capabilities xgpu_capabilities = { TRUE, FALSE };
""" + plan_block + r"""
int main(void) {
	struct upload_plan p;
	struct xgpu_texture_description d = { 0 };
	/* S3TC 2D on WebGL 2 MUST NOT use texStorage2D */
	d.format = 0x0c; d.width = 64; d.height = 64; d.depth = 1; d.levels = 7; d.compressed = TRUE;
	upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (!p.direct_compressed || p.use_storage) return 1;
	/* Non-Xbox CE channel order on WebGL 2 forces CPU decode + RGBA8 storage */
	upload_plan_build(&p, GL_TEXTURE_2D, &d, _custom_edition_channels_multipurpose);
	if (!p.decode_compressed || !p.use_storage || p.internal_format != GL_RGBA8) return 2;
	/* L8 on WebGL 2 stays RGBA8 (no texture swizzle), R5G6B5 Xbox-order uses RGB565 + storage */
	d.compressed = FALSE; d.format = 0x00;
	upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (p.internal_format != GL_RGBA8 || !p.use_storage) return 3;
	d.format = 0x05;
	upload_plan_build(&p, GL_TEXTURE_2D, &d, 0);
	if (p.internal_format != GL_RGB565 || !p.use_storage) return 4;
	return 0;
}
"""
    compile_and_run(web)


def test_rasterizer_swizzle_simd_exact():
    """Verify 4x4 cache-tiled SIMD swizzle2d (byte/word/long) matches scalar Morton swizzle bit-for-bit."""
    src = (ROOT / "source/rasterizer/rasterizer_swizzle.c").read_text(encoding="utf-8")
    vec_defs = src[src.index("#if defined(__clang__)\ntypedef unsigned char swiz_v16u8") : src.index("void rasterizer_xbox_bitmap_swizzle2d_byte")]
    funcs = "\n".join([
        vec_defs,
        extract_function(src, "compute_swizzle_masks"),
        extract_function(src, "rasterizer_xbox_bitmap_swizzle2d_byte"),
        extract_function(src, "rasterizer_xbox_bitmap_swizzle2d_word"),
        extract_function(src, "rasterizer_xbox_bitmap_swizzle2d_long"),
    ])
    harness = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char byte;
typedef unsigned short word;
#define match_assert(f, l, c) do { if (!(c)) exit(99); } while (0)
static unsigned long rasterizer_swizzle_z_mask;
static unsigned long rasterizer_swizzle_y_mask;
static unsigned long rasterizer_swizzle_x_mask;
""" + funcs + r"""
static void ref_swizzle(void *dst, const void *src, short w, short h, unsigned bpp)
{
	unsigned long xm, ym, xo = 0, yo = 0;
	short x, y;
	long idx = 0;
	compute_swizzle_masks(w, h, 1);
	(void)rasterizer_swizzle_z_mask;
	xm = rasterizer_swizzle_x_mask; ym = rasterizer_swizzle_y_mask;
	for (y = 0; y < h; y++) {
		xo = 0;
		for (x = 0; x < w; x++) {
			memcpy((byte *)dst + (yo | xo) * bpp, (const byte *)src + idx * bpp, bpp);
			idx++;
			xo = (xo - xm) & xm;
		}
		yo = (yo - ym) & ym;
	}
}

int main(void)
{
	short dims[][2] = { { 4, 4 }, { 16, 4 }, { 4, 16 }, { 32, 16 }, { 2, 2 }, { 8, 2 } };
	unsigned char src[32 * 16 * 8], got[32 * 16 * 8], ref[32 * 16 * 8];
	unsigned i, d;
	for (i = 0; i < sizeof(src); i++) src[i] = (unsigned char)((i * 97 + 13) & 0xff);
	for (d = 0; d < sizeof(dims)/sizeof(dims[0]); d++) {
		short w = dims[d][0], h = dims[d][1];
		memset(got, 0, sizeof(got)); memset(ref, 0, sizeof(ref));
		rasterizer_xbox_bitmap_swizzle2d_byte(got, src, w, h);
		ref_swizzle(ref, src, w, h, 1);
		if (memcmp(got, ref, (size_t)(w * h)) != 0) return 1;

		memset(got, 0, sizeof(got)); memset(ref, 0, sizeof(ref));
		rasterizer_xbox_bitmap_swizzle2d_word(got, src, w, h);
		ref_swizzle(ref, src, w, h, 2);
		if (memcmp(got, ref, (size_t)(w * h * 2)) != 0) return 2;

		memset(got, 0, sizeof(got)); memset(ref, 0, sizeof(ref));
		rasterizer_xbox_bitmap_swizzle2d_long(got, src, w, h);
		ref_swizzle(ref, src, w, h, sizeof(long));
		if (memcmp(got, ref, (size_t)(w * h) * sizeof(long)) != 0) return 3;
	}
	return 0;
}
"""
    compile_and_run(harness, extra_flags=["-std=gnu89"])


def main():
    tests = [
        test_dxt1_astc_fast_path_exact,
        test_decode_level_fast_paths_exact,
        test_dxt_decode_level_exact,
        test_rasterizer_swizzle_simd_exact,
        test_texture_name_pool_batching,
        test_resident_gpu_lifetime,
        test_loading_screen_state_machine,
        test_upload_plan_desktop_android_web,
    ]
    for fn in tests:
        fn()
        print(f"PASS {fn.__name__}")
    print(f"All {len(tests)}/{len(tests)} texture loading tests passed.")


if __name__ == "__main__":
    main()
