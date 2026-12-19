/* Shared declarations for the native Metal device, NV2A shader translators
 * and Xbox texture decoder. */
#ifndef __HALO_LINUX_XGPU_H
#define __HALO_LINUX_XGPU_H

#include "platform.h"
long metal_menu_find(unsigned long data);
void metal_menu_forget(long index);
const unsigned char *metal_menu_png(long index, unsigned long *size);
long metal_placeholder_asset(unsigned long data);
unsigned char *metal_art_pixels(long asset, unsigned long *width, unsigned long *height);
void xgpu_texture_lookups_changed(void);
void xgpu_static_buffer_remove(const void *resource, int indices);
void xgpu_mcc_texture_unbind(const DWORD *resource);
const void *metal_mcc_pixels(const DWORD *resource, unsigned long *size);
/* ---------- generated source text */

struct xgpu_text
{
	char *buffer;
	unsigned long length;
	unsigned long capacity;
};

void xgpu_text_append(struct xgpu_text *text, const char *format, ...) __attribute__((format(printf, 2, 3)));

/* ---------- vertex shaders */

#define XGPU_VERTEX_ATTRIBUTE_COUNT 16
#define XGPU_VERTEX_CONSTANT_COUNT 192
/* D3D constant register -96 is hardware register 0 */
#define XGPU_VERTEX_CONSTANT_BIAS 96

/* GLSL for an NV2A vertex program (the instruction words after the program
header). Attributes whose bit is set in packed_attribute_mask are fed as
NORMPACKED3 32-bit integers and unpacked in the shader. Returns a malloc'd
string. */
char *nv2a_vertex_shader_to_glsl(const DWORD *instructions, unsigned long instruction_count,
	unsigned long packed_attribute_mask);
/* Direct NV2A -> native Metal. NULL means unsupported/invalid instructions. */
char *nv2a_vertex_shader_to_msl(const DWORD *instructions, unsigned long instruction_count,
	unsigned long packed_attribute_mask);
char *nv2a_vertex_shader_to_msl_compact(const DWORD *instructions, unsigned long instruction_count,
	unsigned long packed_attribute_mask);

/* ---------- pixel shaders */

enum
{
	_xgpu_sampler_none = 0,
	_xgpu_sampler_2d,
	_xgpu_sampler_3d,
	_xgpu_sampler_cube,
};

/* everything a translated pixel shader depends on; the GLSL program cache
is keyed by these bytes */
struct nv2a_pixel_shader_key
{
	DWORD combiner_state[D3DRS_PS_MAX];
	/* D3DRS_PSTEXTUREMODES lies past D3DRS_PS_MAX */
	DWORD texture_modes;
	unsigned char sampler_type[4];
	unsigned char alpha_kill[4];
	/* D3DTSS_COLORSIGN: channels (bit 0 alpha ... bit 3 blue, as
	D3DTSIGN_*) that hold signed data in an unsigned texture format */
	unsigned char color_sign[4];
	/* GLES without texture_border_clamp: bit0/1 select U/V. Filtering0..3
	 * selects single-level linear min/magnification by bit0/1; filtering4
	 * selects the optional HUD's complete unbiased trilinear mip chain. */
	unsigned char border_axes[4];
	unsigned char border_filter[4];
	/* D3DCMP_* function for the alpha test, or 0 when disabled */
	unsigned long alpha_test_function;
	unsigned char fog_enable;
	unsigned char fog_table_mode;
	/* inside a visibility test: count the samples that pass (Android) */
	unsigned char count_samples;
	/* a high-res HUD meter (hud_hires.h) drawn with the meter's blend (the
	destination kept by the source's alpha): that alpha is eased to 1 by the
	coverage texture 0's green holds, so that the meter darkens what is
	behind it only where it covers it (the Xbox's point-sampled meters stop
	at their texels' edges; filtered ones have a fringe of faint texels) */
	unsigned char coverage_alpha;
	unsigned char channel_order[4];
};

/* A dependent bump or dot stage consumes the earlier texture as vector data,
   including on converted maps where it is no longer stored as P8. */
static inline int xgpu_texture_supplies_bump(unsigned stage, unsigned modes, unsigned inputs)
{
	for (unsigned next = stage + 1; next < 4; next++)
	{
		unsigned mode = (modes >> (5 * next)) & 31;
		unsigned source = next == 1 ? 0 : next == 2 ? (inputs >> 16) & 1 : (inputs >> 20) & 3;
		if (source == stage && ((mode >= 6 && mode <= 14) || mode == 17 || mode == 18))
			return 1;
	}
	return 0;
}

char *nv2a_pixel_shader_to_glsl(const struct nv2a_pixel_shader_key *key);
/* Direct register-combiner/texture-stage -> native Metal. Unsupported states
are rejected rather than silently replaced with approximate shading. */
char *nv2a_pixel_shader_to_msl(const struct nv2a_pixel_shader_key *key);

#ifdef HALO_ANDROID
/* ES samplers have no LOD bias of their own */
#define XGPU_PIXEL_UNIFORMS_ES "uniform vec4 texture_lod_bias;\n"
#else
#define XGPU_PIXEL_UNIFORMS_ES ""
#endif

/* the combiner registers that live in uniforms rather than in the program:
C0/C1 of each stage and the final combiner, and texture constants */
#define XGPU_PIXEL_UNIFORMS \
	"uniform vec4 ps_c0[8];\n" \
	"uniform vec4 ps_c1[8];\n" \
	"uniform vec4 ps_final_c0;\n" \
	"uniform vec4 ps_final_c1;\n" \
	"uniform vec4 fog_color;\n" \
	"uniform vec4 fog_parameters;\n" \
	"uniform float alpha_reference;\n" \
	"uniform vec4 bump_matrix[4];\n" \
	"uniform vec4 bump_luminance[4];\n" \
	"uniform vec4 texture_scale[4];\n" \
	"uniform vec4 texture_border_color[4];\n" \
	XGPU_PIXEL_UNIFORMS_ES

/* ---------- textures */

struct xgpu_texture_description
{
	DWORD format;       /* D3DFMT_* */
	unsigned long width, height, depth, levels;
	BOOL cube_map;
	BOOL linear;        /* not swizzled; addressed with texel coordinates */
	BOOL compressed;
	unsigned long pitch; /* linear textures */
	BOOL hires;         /* a high-res HUD texture drawn in the texture's place (hud_hires.h) */
	BOOL hires_coverage; /* ... whose green is its coverage (a meter's) */
};

void xgpu_texture_describe(DWORD format_word, DWORD size_word, struct xgpu_texture_description *description);
/* bytes of one face, mip levels included (cube faces are padded) */
unsigned long xgpu_texture_face_size(const struct xgpu_texture_description *description);
unsigned long xgpu_texture_level_offset(const struct xgpu_texture_description *description, unsigned long level);
unsigned long xgpu_texture_level_pitch(const struct xgpu_texture_description *description, unsigned long level);

/* CPU-only authored mip extraction. Compressed levels retain their original
blocks; other color formats are decoded into tightly packed byte channels.
Cube faces use the original +X,-X,+Y,-Y,+Z,-Z order and padded face chains. */
enum xgpu_texture_copy_order
{
	_xgpu_texture_copy_rgba, _xgpu_texture_copy_bgra,
};

enum xgpu_texture_copy_format
{
	_xgpu_texture_copy_rgba8 = 1, _xgpu_texture_copy_bgra8,
	_xgpu_texture_copy_bc1, _xgpu_texture_copy_bc2, _xgpu_texture_copy_bc3,
};

enum xgpu_texture_copy_status
{
	_xgpu_texture_copy_ok = 0, _xgpu_texture_copy_invalid = -1,
	_xgpu_texture_copy_unsupported = -2, _xgpu_texture_copy_bounds = -3,
};

struct xgpu_texture_mip_layout
{
	unsigned long texture_width, texture_height, levels, faces;
	unsigned long face, level, width, height;
	unsigned long source_face_pitch, source_total_size, source_offset, source_size, source_row_pitch;
	unsigned long output_row_pitch, output_size;
	enum xgpu_texture_copy_format format;
};

enum xgpu_texture_copy_status xgpu_texture_mip_layout(DWORD format_word, DWORD size_word,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	struct xgpu_texture_mip_layout *layout);
/* Source spans the entire authored allocation, including cube face padding.
P8 requires its current 256-entry ARGB32 palette. Destination must not overlap
source or palette. Failures clear *layout and never write destination bytes.
No GL calls, memory tracking, caching, allocation or mip generation occur. */
enum xgpu_texture_copy_status xgpu_texture_mip_copy(DWORD format_word, DWORD size_word,
	const void *source, unsigned long source_bytes, const D3DCOLOR *palette, unsigned long palette_entries,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	void *destination, unsigned long destination_bytes, struct xgpu_texture_mip_layout *layout);
/* The first mip level of a 2D texture that is neither palettized nor block
compressed, as RGBA rows, top first, in memory the caller frees; NULL for any
other texture or without memory. For the high-res HUD textures that are made
with their bitmap's own art (hud_hires.h). */
unsigned char *xgpu_texture_level0_rgba(DWORD format_word, DWORD size_word, const void *source,
	unsigned long source_bytes, unsigned long *width, unsigned long *height);

/* Separate volume API preserves the 2D/cube layout and rejection contract.
The source is a swizzled 3D allocation. source_image_pitch is its logical
plane size, not a contiguous Morton slice offset. Output slices are tightly
packed at output_image_pitch. Only uncompressed, normalized color is accepted. */
struct xgpu_texture_volume_mip_layout
{
	struct xgpu_texture_mip_layout mip;
	unsigned long texture_depth, depth, source_image_pitch, output_image_pitch;
};
enum xgpu_texture_copy_status xgpu_texture_volume_mip_layout(DWORD format_word, DWORD size_word,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	struct xgpu_texture_volume_mip_layout *layout);
/* The same bounds, palette, overlap and failure rules as mip_copy apply. */
enum xgpu_texture_copy_status xgpu_texture_volume_mip_copy(DWORD format_word, DWORD size_word,
	const void *source, unsigned long source_bytes, const D3DCOLOR *palette, unsigned long palette_entries,
	unsigned long face, unsigned long level, enum xgpu_texture_copy_order order,
	void *destination, unsigned long destination_bytes, struct xgpu_texture_volume_mip_layout *layout);

#endif
