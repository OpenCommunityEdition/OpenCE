/*
XGPU_POST.C

The post-process passes of display.anti_aliasing (xgpu.h): FXAA and SMAA,
run on a render target in place, over the rectangle of a window's 3D view.
Each pass draws one triangle covering the rectangle (its corners from
gl_VertexID, with no vertex data) and finds its texels from gl_FragCoord: a
target's rows are the picture's from the top, as the passes' own textures'
are, so no coordinate is turned over. The target's pixels are copied first,
so that no pass reads what it writes, and only colour is written back: the
game keeps values of its own in destination alpha. The programs are built
when the setting is chosen (xgpu_post_prepare), not in the middle of a frame.

FXAA is written here, after Timothy Lottes' description: the direction of an
edge from the luma around a pixel, the edge's ends found by stepping along
it, and the pixel blended across it by where it lies between them, or by how
much it stands out from its neighbours. SMAA is port/third_party/smaa's,
compiled as GLSL at its HIGH preset: edges from luma, blending weights from
its lookup textures, then the blend. Android has FXAA only (d3d8_gl.c's
anti_aliasing_values).

display.hdr's passes are here too: the tone mapping of a window's 3D view in
the GL_RGBA16F back buffer, in place as the anti-aliasing is (and before
it), and the presentation of that back buffer into the window, which a blit
from a floating-point target would not make linear for an HDR display (nor,
on OpenGL ES, convert at all). The game's values are gamma encoded (the Xbox
sent them to the television as they were): the tone mapping takes them to
linear light (a power of 2.2), scales them by the exposure, brings what is
past white into the display's range with its curve, and encodes them again.
The default curve, "gt7", is Polyphony Digital's GT7 tone mapping operator
(port/third_party/gt7_tone_mapping, MIT licensed), in GLSL here.

The HDR calibration screen's patterns are drawn here too, into
display.hdr_output's window after the back buffer: rectangles and rings of
one colour each, in scRGB, which may be far brighter than the menus' white.
*/

#include "xgpu.h"

#include <stdlib.h>
#include <string.h>

#ifndef HALO_GLES
#include "zlib_prefixed.h"

/* port/third_party/smaa, embedded by tools/embed_assets.py: the shader's
text (ending in a NUL), and the lookup textures' bytes compressed with
zlib; each size 0 where the build had no such file */
extern const unsigned int xgpu_smaa_shader[];
extern const unsigned long xgpu_smaa_shader_size;
extern const unsigned int xgpu_smaa_area_texture[];
extern const unsigned long xgpu_smaa_area_texture_size;
extern const unsigned int xgpu_smaa_search_texture[];
extern const unsigned long xgpu_smaa_search_texture_size;
#endif

enum
{
	_post_program_fxaa,
	_post_program_smaa_edges,
	_post_program_smaa_weights,
	_post_program_smaa_blend,
	_post_program_tone_map,
	_post_program_present,
	_post_program_fill,
	_post_program_shadow_blur,
	_post_program_bloom_downsample,
	_post_program_bloom_extract,
	_post_program_bloom_blur,
	_post_program_bloom_composite,
	_post_program_hdr_bloom_scene,
	_post_program_hdr_bloom_extract,
	_post_program_hdr_bloom_tone_map,
	_post_program_surface_bloom_extract,
	_post_program_hdr_surface_bloom_extract,
	NUMBER_OF_POST_PROGRAMS
};

/* the sets of programs that build or fail together (post.failed) */
enum
{
	_post_set_fxaa,
	_post_set_smaa,
	_post_set_hdr,
	_post_set_fill,
	_post_set_shadow_blur,
	_post_set_bloom,
	_post_set_hdr_bloom,
	_post_set_surface_bloom,
	NUMBER_OF_POST_SETS
};

enum
{
	_bloom_scene,
	_bloom_highlights,
	_bloom_near_scratch,
	_bloom_wide,
	_bloom_wide_scratch,
	NUMBER_OF_BLOOM_TARGETS
};

static struct
{
	GLuint vertex_shader;
	GLuint programs[NUMBER_OF_POST_PROGRAMS];
	/* each program's metrics uniform, FXAA's bounds, the tone mapping's
	settings, the presentation's rectangle, scale and steps, and the
	fill's colour and ring */
	GLint metrics[NUMBER_OF_POST_PROGRAMS];
	GLint bounds;
	GLint tone, rectangle, scale, steps;
	GLint fill_color, fill_ring;
	/* the shadow blur's direction and scale (xgpu_post_shadow_blur) */
	GLint shadow_blur;
	/* each set's programs or textures could not be made */
	BOOL failed[NUMBER_OF_POST_SETS];
	/* the size of the textures below, and color's internal format */
	unsigned long width, height;
	GLenum color_format;
	/* the target's pixels before the pass, and SMAA's edges and blending
	weights */
	GLuint color, edges, weights;
	GLuint color_framebuffer, edges_framebuffer, weights_framebuffer;
	/* SMAA's lookup textures */
	GLuint area, search;
	/* the shadow blur's: a texture after the first pass, for each scale
(1, 2, 4, 8: by its log2), its framebuffer, and its width; a sampler, linear
and black past the map's edges, as the game's blur reads */
	GLuint shadow_textures[4], shadow_framebuffers[4];
	unsigned long shadow_widths[4];
	GLuint shadow_sampler;
	GLuint bloom_textures[NUMBER_OF_BLOOM_TARGETS], bloom_framebuffers[NUMBER_OF_BLOOM_TARGETS];
	GLint bloom_sigma, bloom_view, bloom_tone;
	GLenum bloom_format;
	GLsizei bloom_width, bloom_height;
	/* linear and clamped, as FXAA and SMAA sample */
	GLuint sampler;
	/* no attributes: the triangle comes from gl_VertexID */
	GLuint vertex_array;
} post;

static struct
{
	GLuint texture, multisample, resolve, framebuffer;
	GLsizei width, height;
	int samples;
	BOOL ready;
} surface_bloom;

/* ---------- programs */

static void shader_header(struct xgpu_text *text)
{
#ifdef HALO_GLES
	xgpu_text_append(text,
		"#version %s\n"
		"precision highp float;\n"
		"precision highp int;\n"
		"precision highp sampler2D;\n",
		xgpu_capabilities.shading_language);
#else
	xgpu_text_append(text, "#version 450 core\n");
#endif
}

/* one triangle over the whole viewport */
static const char vertex_source[] =
	"void main()\n"
	"{\n"
	"\tgl_Position = vec4(float((gl_VertexID & 1) << 2) - 1.0, float((gl_VertexID & 2) << 1) - 1.0, 0.0, 1.0);\n"
	"}\n";

static const char fxaa_source[] =
	"uniform sampler2D color_texture;\n"
	"/* 1 / width, 1 / height, width, height */\n"
	"uniform vec4 metrics;\n"
	"/* the rectangle's outermost texel centres, as texture coordinates */\n"
	"uniform vec4 bounds;\n"
	"out vec4 result;\n"
	"\n"
	"const float EDGE_THRESHOLD = 0.125;\n"
	"const float EDGE_THRESHOLD_MINIMUM = 0.0312;\n"
	"const float SUBPIXEL_QUALITY = 0.75;\n"
	"const int STEPS = 12;\n"
	"const float STEP_LENGTHS[12] = float[12](1.0, 1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0);\n"
	"\n"
	"vec3 color_at(vec2 position)\n"
	"{\n"
	"\treturn textureLod(color_texture, clamp(position, bounds.xy, bounds.zw), 0.0).rgb;\n"
	"}\n"
	"\n"
	"float luma_at(vec2 position)\n"
	"{\n"
	"\treturn dot(color_at(position), vec3(0.299, 0.587, 0.114));\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tvec2 position = gl_FragCoord.xy * metrics.xy;\n"
	"\tfloat luma = luma_at(position);\n"
	"\tfloat up = luma_at(position + vec2(0.0, -metrics.y));\n"
	"\tfloat down = luma_at(position + vec2(0.0, metrics.y));\n"
	"\tfloat left = luma_at(position + vec2(-metrics.x, 0.0));\n"
	"\tfloat right = luma_at(position + vec2(metrics.x, 0.0));\n"
	"\tfloat highest = max(luma, max(max(up, down), max(left, right)));\n"
	"\tfloat range = highest - min(luma, min(min(up, down), min(left, right)));\n"
	"\n"
	"\t/* no edge: the target has the pixel already */\n"
	"\tif (range < max(EDGE_THRESHOLD_MINIMUM, highest * EDGE_THRESHOLD))\n"
	"\t\tdiscard;\n"
	"\tfloat up_left = luma_at(position + vec2(-metrics.x, -metrics.y));\n"
	"\tfloat up_right = luma_at(position + vec2(metrics.x, -metrics.y));\n"
	"\tfloat down_left = luma_at(position + vec2(-metrics.x, metrics.y));\n"
	"\tfloat down_right = luma_at(position + vec2(metrics.x, metrics.y));\n"
	"\n"
	"\t/* how much the pixel stands out from its neighbourhood (a feature\n"
	"\tthinner than a pixel) */\n"
	"\tfloat average = (2.0 * (up + down + left + right) + up_left + up_right + down_left + down_right) / 12.0;\n"
	"\tfloat subpixel = smoothstep(0.0, 1.0, clamp(abs(average - luma) / range, 0.0, 1.0));\n"
	"\tsubpixel = subpixel * subpixel * SUBPIXEL_QUALITY;\n"
	"\n"
	"\t/* an edge along the rows where the luma changes more from row to row\n"
	"\tthan from column to column; across it, the side it changes more to */\n"
	"\tbool horizontal = abs(up_left + down_left - 2.0 * left) + 2.0 * abs(up + down - 2.0 * luma) +\n"
	"\t\tabs(up_right + down_right - 2.0 * right) >=\n"
	"\t\tabs(up_left + up_right - 2.0 * up) + 2.0 * abs(left + right - 2.0 * luma) +\n"
	"\t\tabs(down_left + down_right - 2.0 * down);\n"
	"\tfloat before = horizontal ? up : left;\n"
	"\tfloat after = horizontal ? down : right;\n"
	"\tbool before_steeper = abs(before - luma) >= abs(after - luma);\n"
	"\tfloat gradient = 0.25 * max(abs(before - luma), abs(after - luma));\n"
	"\tfloat edge_luma = 0.5 * ((before_steeper ? before : after) + luma);\n"
	"\tvec2 across = (horizontal ? vec2(0.0, metrics.y) : vec2(metrics.x, 0.0)) * (before_steeper ? -1.0 : 1.0);\n"
	"\tvec2 along = horizontal ? vec2(metrics.x, 0.0) : vec2(0.0, metrics.y);\n"
	"\n"
	"\t/* along the edge, half a pixel across, to where its luma ends either way */\n"
	"\tvec2 end_before = position + 0.5 * across - along;\n"
	"\tvec2 end_after = position + 0.5 * across + along;\n"
	"\tfloat luma_before = luma_at(end_before) - edge_luma;\n"
	"\tfloat luma_after = luma_at(end_after) - edge_luma;\n"
	"\tbool reached_before = abs(luma_before) >= gradient;\n"
	"\tbool reached_after = abs(luma_after) >= gradient;\n"
	"\tfor (int index = 1; index < STEPS && !(reached_before && reached_after); index++)\n"
	"\t{\n"
	"\t\tif (!reached_before)\n"
	"\t\t{\n"
	"\t\t\tend_before -= along * STEP_LENGTHS[index];\n"
	"\t\t\tluma_before = luma_at(end_before) - edge_luma;\n"
	"\t\t\treached_before = abs(luma_before) >= gradient;\n"
	"\t\t}\n"
	"\t\tif (!reached_after)\n"
	"\t\t{\n"
	"\t\t\tend_after += along * STEP_LENGTHS[index];\n"
	"\t\t\tluma_after = luma_at(end_after) - edge_luma;\n"
	"\t\t\treached_after = abs(luma_after) >= gradient;\n"
	"\t\t}\n"
	"\t}\n"
	"\n"
	"\t/* blended across the edge the more, the nearer the pixel is to an end;\n"
	"\tonly where the luma at that end changes the way the pixel's does */\n"
	"\tfloat distance_before = horizontal ? position.x - end_before.x : position.y - end_before.y;\n"
	"\tfloat distance_after = horizontal ? end_after.x - position.x : end_after.y - position.y;\n"
	"\tfloat pixel_offset = 0.5 - min(distance_before, distance_after) / (distance_before + distance_after);\n"
	"\tbool varies = ((distance_before < distance_after ? luma_before : luma_after) < 0.0) != (luma < edge_luma);\n"
	"\tresult = vec4(color_at(position + max(varies ? pixel_offset : 0.0, subpixel) * across), 1.0);\n"
	"}\n";

/* a floating-point buffer's channel as light can be: a blend can leave one
that is not a number, or infinite, which a curve would show as a hole and
bloom's blur would spread over the screen (no comparison holds for what is
not a number) */
static const char usable_light[] =
	"float usable(float value)\n"
	"{\n"
	"\treturn value >= 0.0 ? min(value, 65504.0) : 0.0;\n"
	"}\n";

/* display.hdr's tone mapping. "neutral" (the default) leaves the picture as
it is drawn up to KNEE of the peak and rolls off only what is brighter, by
the largest channel (so that a colour keeps its hue), along an extended
Reinhard curve that meets the line below it at the same slope and reaches
the peak at WHITE times it; the more the roll-off took, the more the colour
fades to white, as in Khronos' PBR Neutral, so that a fire's or a plasma
bolt's heart is not one flat colour. "aces" is Krzysztof Narkowicz's fit
of the ACES filmic curve (more contrast; white itself comes out at 0.8),
"reinhard" the extended Reinhard curve on luminance (softer, and darker
throughout). "gt7" is Gran Turismo 7's: the colour in Rec.2020 at its
brightness in nits (1.0 at paper white, from display.hdr_paper_white or
Windows'), each channel along GT7's curve to the display's peak, blended
with that curve's brightness at the colour's own hue in ICtCp, whose
chroma fades out as the colour nears the peak: the brightest light goes
to white, as film and the eye take it, and as the Xbox's 8 bits clipped
it, in place of staying saturated. Without an HDR display, as GT7's SDR:
250 nits white, 1.0 at it. */
/* HDR bloom is added in linear scene light. Exposure, the display peak and
the selected tone curve then apply to the lamp and its halo together. */
static const char hdr_bloom_composite[] =
	"uniform sampler2D near_texture, wide_texture;\n"
	"uniform float bloom_gain;\n"
	"uniform vec4 bloom_view;\n"
	"vec3 add_bloom(vec3 scene) {\n"
	"    vec2 p = (gl_FragCoord.xy - bloom_view.xy) * 0.25;\n"
	"    vec2 near_uv = clamp(p, vec2(0.5), bloom_view.zw - 0.5) / vec2(textureSize(near_texture, 0));\n"
	"    vec2 wide_uv = clamp(p * 0.25, vec2(0.5), ceil(bloom_view.zw * 0.25) - 0.5) / vec2(textureSize(wide_texture, 0));\n"
	"    vec4 local = texture(near_texture, near_uv);\n"
	"    vec3 glow = mix(local.rgb, texture(wide_texture, wide_uv).rgb, 0.75);\n"
	"    float room = 1.0 - smoothstep(0.015, 0.45, brightness(scene));\n"
	"    return scene + bloom_gain * room * glow + 4.0 * bloom_gain * local.a * scene;\n"
	"}\n";

static const char tone_map_source[] =
	"uniform sampler2D color_texture;\n"
	"/* the curve (xgpu.h), the exposure, the peak, and with an HDR display\n"
	"GT7's unit (100 nits) in paper whites */\n"
	"uniform vec4 tone;\n"
	"out vec4 result;\n"
	"\n"
	"const float GAMMA = 2.2;\n"
	"const float KNEE = 0.8;\n"
	"const float WHITE = 8.0;\n"
	"const float FADE = 0.15;\n"
	"\n"
	"float extended_reinhard(float value, float white)\n"
	"{\n"
	"\treturn value * (1.0 + value / (white * white)) / (1.0 + value);\n"
	"}\n"
	"\n"
	"/* neutral: the largest channel past the knee, rolled off to the peak */\n"
	"float neutral_rolled(float largest, float peak)\n"
	"{\n"
	"\tfloat knee = KNEE * peak;\n"
	"\tfloat range = peak - knee;\n"
	"\n"
	"\treturn min(knee + range * extended_reinhard((largest - knee) / range, (WHITE * peak - knee) / range), peak);\n"
	"}\n"
	"\n"
	"/* and how much of the colour is white there */\n"
	"float neutral_fade(float largest, float rolled, float peak)\n"
	"{\n"
	"\treturn 1.0 - 1.0 / (FADE * (largest - rolled) / peak + 1.0);\n"
	"}\n"
	"\n"
	"/* GT7's tone mapping (port/third_party/gt7_tone_mapping, MIT, Polyphony\n"
	"Digital): linear Rec.2020, 1.0 = 100 nits */\n"
	"const float PQ_M1 = 0.1593017578125;\n"
	"const float PQ_M2 = 78.84375;\n"
	"const float PQ_C1 = 0.8359375;\n"
	"const float PQ_C2 = 18.8515625;\n"
	"const float PQ_C3 = 18.6875;\n"
	"\n"
	"float pq_encode(float value)\n"
	"{\n"
	"\tfloat y = pow(max(value, 0.0) / 100.0, PQ_M1);\n"
	"\n"
	"\treturn exp2(PQ_M2 * (log2(PQ_C1 + PQ_C2 * y) - log2(1.0 + PQ_C3 * y)));\n"
	"}\n"
	"\n"
	"float pq_decode(float signal)\n"
	"{\n"
	"\tfloat p = pow(clamp(signal, 0.0, 1.0), 1.0 / PQ_M2);\n"
	"\n"
	"\treturn pow(max(p - PQ_C1, 0.0) / (PQ_C2 - PQ_C3 * p), 1.0 / PQ_M1) * 100.0;\n"
	"}\n"
	"\n"
	"vec3 rgb_to_ictcp(vec3 rgb)\n"
	"{\n"
	"\tvec3 lms = vec3(dot(rgb, vec3(1688.0, 2146.0, 262.0)), dot(rgb, vec3(683.0, 2951.0, 462.0)),\n"
	"\t\tdot(rgb, vec3(99.0, 309.0, 3688.0))) / 4096.0;\n"
	"\tvec3 pq = vec3(pq_encode(lms.x), pq_encode(lms.y), pq_encode(lms.z));\n"
	"\n"
	"\treturn vec3(dot(pq, vec3(2048.0, 2048.0, 0.0)), dot(pq, vec3(6610.0, -13613.0, 7003.0)),\n"
	"\t\tdot(pq, vec3(17933.0, -17390.0, -543.0))) / 4096.0;\n"
	"}\n"
	"\n"
	"vec3 ictcp_to_rgb(vec3 ictcp)\n"
	"{\n"
	"\tvec3 pq = vec3(dot(ictcp, vec3(1.0, 0.00860904, 0.11103)), dot(ictcp, vec3(1.0, -0.00860904, -0.11103)),\n"
	"\t\tdot(ictcp, vec3(1.0, 0.560031, -0.320627)));\n"
	"\tvec3 lms = vec3(pq_decode(pq.x), pq_decode(pq.y), pq_decode(pq.z));\n"
	"\n"
	"\treturn max(vec3(dot(lms, vec3(3.43661, -2.50645, 0.0698454)), dot(lms, vec3(-0.79133, 1.9836, -0.192271)),\n"
	"\t\tdot(lms, vec3(-0.0259499, -0.0989137, 1.12486))), vec3(0.0));\n"
	"}\n"
	"\n"
	"/* GT Tone Mapping's curve, with a convergent shoulder, to peak */\n"
	"float gt_curve(float x, float peak)\n"
	"{\n"
	"\tconst float ALPHA = 0.25, MID_POINT = 0.538, LINEAR_SECTION = 0.444, TOE_STRENGTH = 1.280;\n"
	"\tfloat k = (LINEAR_SECTION - 1.0) / (ALPHA - 1.0);\n"
	"\n"
	"\tif (x < 0.0)\n"
	"\t\treturn 0.0;\n"
	"\tif (x < LINEAR_SECTION * peak)\n"
	"\t{\n"
	"\t\tfloat linear_weight = smoothstep(0.0, MID_POINT, x);\n"
	"\n"
	"\t\treturn (1.0 - linear_weight) * MID_POINT * pow(x / MID_POINT, TOE_STRENGTH) + linear_weight * x;\n"
	"\t}\n"
	"\treturn peak * (LINEAR_SECTION + k) - peak * k * exp(LINEAR_SECTION / k) * exp(-x / (k * peak));\n"
	"}\n"
	"\n"
	"/* each channel along the curve, blended with the curve's luminance at the\n"
	"colour's hue, whose chroma fades as the colour nears the target */\n"
	"vec3 gt7(vec3 rgb, float target)\n"
	"{\n"
	"\tvec3 ucs = rgb_to_ictcp(rgb);\n"
	"\tvec3 skewed = vec3(gt_curve(rgb.r, target), gt_curve(rgb.g, target), gt_curve(rgb.b, target));\n"
	"\tfloat chroma = 1.0 - smoothstep(0.98, 1.16, ucs.x / rgb_to_ictcp(vec3(target)).x);\n"
	"\tvec3 scaled = ictcp_to_rgb(vec3(rgb_to_ictcp(skewed).x, ucs.yz * chroma));\n"
	"\n"
	"\treturn min(mix(skewed, scaled, 0.6), vec3(target));\n"
	"}\n"
	"\n"

	"void main()\n"
	"{\n"
	"\tvec3 encoded = texelFetch(color_texture, ivec2(gl_FragCoord.xy), 0).rgb;\n"
	"\tvec3 color = pow(vec3(usable(encoded.r), usable(encoded.g), usable(encoded.b)), vec3(GAMMA));\n"
	"#ifdef HDR_BLOOM\n"
	"    color = add_bloom(color);\n"
	"#endif\n"
	"    color *= tone.y;\n"
	"\tfloat peak = tone.z;\n"
	"\n"
	"\tif (tone.x < 0.5)\n"
	"\t{\n"
	"\t\tfloat largest = max(color.r, max(color.g, color.b));\n"
	"\n"
	"\t\tif (largest > KNEE * peak)\n"
	"\t\t{\n"
	"\t\t\tfloat rolled = neutral_rolled(largest, peak);\n"
	"\n"
	"\t\t\tcolor = mix(color * (rolled / largest), vec3(rolled), neutral_fade(largest, rolled, peak));\n"
	"\t\t}\n"
	"\t}\n"
	"\telse if (tone.x < 1.5)\n"
	"\t{\n"
	"\t\tvec3 x = color / peak;\n"
	"\n"
	"\t\tcolor = peak * clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);\n"
	"\t}\n"
	"\telse if (tone.x < 2.5)\n"
	"\t{\n"
	"\t\tfloat luminance = dot(color, vec3(0.2126, 0.7152, 0.0722)) / peak;\n"
	"\n"
	"\t\tif (luminance > 0.0)\n"
	"\t\t\tcolor *= extended_reinhard(luminance, WHITE) / luminance;\n"
	"\t}\n"
	"\telse\n"
	"\t{\n"
	"\t\t/* (Rec.709 to Rec.2020, in GT7's units: an HDR display's paper white,\n"
	"\t\telse GT7's SDR white, 250 nits, and its SDR target, 1.0 at 250) */\n"
	"\t\tfloat unit = tone.w > 0.0 ? tone.w : 2.5;\n"
	"\t\tfloat target = tone.w > 0.0 ? max(peak * unit, 2.5) : 2.5;\n"
	"\t\tvec3 wide = vec3(dot(color, vec3(0.627404, 0.329283, 0.043313)), dot(color, vec3(0.069097, 0.919540, 0.011362)),\n"
	"\t\t\tdot(color, vec3(0.016391, 0.088013, 0.895595))) * unit;\n"
	"\t\tvec3 mapped = gt7(wide, target) / unit;\n"
	"\n"
	"\t\tcolor = max(vec3(dot(mapped, vec3(1.660491, -0.587641, -0.072850)),\n"
	"\t\t\tdot(mapped, vec3(-0.124550, 1.132900, -0.008349)), dot(mapped, vec3(-0.018151, -0.100579, 1.118730))),\n"
	"\t\t\tvec3(0.0));\n"
	"\t}\n"
	"\tresult = vec4(pow(min(color, vec3(peak)), vec3(1.0 / GAMMA)), 1.0);\n"
	"}\n";

/* the back buffer into the window: the window's rows are from the bottom */
static const char present_source[] =
	"uniform sampler2D color_texture;\n"
	"/* the window's rectangle: x, y, 1 / width, 1 / height */\n"
	"uniform vec4 rectangle;\n"
	"/* more than 0: linear, times this (scRGB) */\n"
	"uniform float scale;\n"
	"/* more than 0: dithered to the window's steps a channel */\n"
	"uniform float steps;\n"
	"out vec4 result;\n"
	"\n"
	"/* the step below or above a value, by interleaved gradient noise\n"
	"(Jimenez, 2014), so that an area's mean is the value. The noise stops\n"
	"short of a whole step: what is on a step already (the HUD, text, black\n"
	"and white) stays there */\n"
	"float dithered(float value, float x, float y)\n"
	"{\n"
	"\tfloat noise = fract(52.9829189 * fract(0.06711056 * x + 0.00583715 * y));\n"
	"\n"
	"\treturn floor(value * steps + 0.015625 + 0.96875 * noise) / steps;\n"
	"}\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tvec2 position = (gl_FragCoord.xy - rectangle.xy) * rectangle.zw;\n"
	"\tvec3 color = max(textureLod(color_texture, vec2(position.x, 1.0 - position.y), 0.0).rgb, vec3(0.0));\n"
	"\n"
	"\tresult = vec4(scale > 0.0 ? pow(color, vec3(2.2)) * scale : min(color, vec3(1.0)), 1.0);\n"
	"\t/* (each channel's noise from another place, so that it is fainter) */\n"
	"\tif (steps > 0.0)\n"
	"\t\tresult.rgb = vec3(dithered(result.r, gl_FragCoord.x, gl_FragCoord.y),\n"
	"\t\t\tdithered(result.g, gl_FragCoord.x + 47.0, gl_FragCoord.y + 17.0),\n"
	"\t\t\tdithered(result.b, gl_FragCoord.x + 13.0, gl_FragCoord.y + 71.0));\n"
	"}\n";

/* the viewport in one colour, or only a ring of it */
static const char fill_source[] =
	"/* linear (scRGB) */\n"
	"uniform vec4 color;\n"
	"/* the ring's centre, and its outer and inner radius, in the window's\n"
	"pixels; an outer radius of 0: the whole viewport */\n"
	"uniform vec4 ring;\n"
	"out vec4 result;\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tfloat from_centre = distance(gl_FragCoord.xy, ring.xy);\n"
	"\n"
	"\tif (ring.z > 0.0 && (from_centre > ring.z || from_centre < ring.w))\n"
	"\t\tdiscard;\n"
	"\tresult = vec4(color.rgb, 1.0);\n"
	"}\n";

/* the blur of a shadow map scale times the Xbox's 128 texels each way
(rasterizer_xbox_shadows.c), along blur.xy (a texel's step): the game's
passes weigh the texels 2 * scale - |d| for |d| up to 2 * scale - 1 texels
away each way, which this takes along one way at a time. Each tap averages
two texels by the linear filter, at the point between them where their
weights put it; past the map's edges it reads black, as the game's taps
read its border. */
static const char shadow_blur_source[] =
	"uniform sampler2D color_texture;\n"
	"uniform vec4 metrics;\n"
	"/* the step to the next texel, and the scale */\n"
	"uniform vec4 blur;\n"
	"out vec4 result;\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tvec2 texcoord = gl_FragCoord.xy * metrics.xy;\n"
	"\tfloat width = 2.0 * blur.z;\n"
	"\tvec3 sum = texture(color_texture, texcoord).rgb * width;\n"
	"\tint pair;\n"
	"\n"
	"\tfor (pair = 0; pair < int(blur.z); pair++)\n"
	"\t{\n"
	"\t\tfloat step1 = float(2 * pair + 1);\n"
	"\t\tfloat weight1 = width - step1;\n"
	"\t\tfloat weight2 = max(width - step1 - 1.0, 0.0);\n"
	"\t\tfloat weight = weight1 + weight2;\n"
	"\t\tvec2 offset = blur.xy * (step1 + weight2 / weight);\n"
	"\n"
	"\t\tsum += (texture(color_texture, texcoord + offset).rgb +\n"
	"\t\t\ttexture(color_texture, texcoord - offset).rgb) * weight;\n"
	"\t}\n"
	"\tresult = vec4(sum / (width * width), 1.0);\n"
	"}\n";

#ifndef HALO_GLES
/* the main functions of SMAA's passes, after SMAA.hlsl; its vertex
functions' offsets are found for each pixel */
static const char *const smaa_mains[] =
{
	/* edges */
	"uniform sampler2D color_texture;\n"
	"out vec4 result;\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tvec2 texcoord = gl_FragCoord.xy * metrics.xy;\n"
	"\tvec4 offset[3];\n"
	"\tSMAAEdgeDetectionVS(texcoord, offset);\n"
	"\tresult = vec4(SMAALumaEdgeDetectionPS(texcoord, offset, color_texture), 0.0, 0.0);\n"
	"}\n",
	/* weights */
	"uniform sampler2D edges_texture;\n"
	"uniform sampler2D area_texture;\n"
	"uniform sampler2D search_texture;\n"
	"out vec4 result;\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tvec2 texcoord = gl_FragCoord.xy * metrics.xy;\n"
	"\tvec2 pixcoord;\n"
	"\tvec4 offset[3];\n"
	"\tSMAABlendingWeightCalculationVS(texcoord, pixcoord, offset);\n"
	"\tresult = SMAABlendingWeightCalculationPS(texcoord, pixcoord, offset, edges_texture, area_texture,\n"
	"\t\tsearch_texture, vec4(0.0));\n"
	"}\n",
	/* blend */
	"uniform sampler2D color_texture;\n"
	"uniform sampler2D weights_texture;\n"
	"out vec4 result;\n"
	"\n"
	"void main()\n"
	"{\n"
	"\tvec2 texcoord = gl_FragCoord.xy * metrics.xy;\n"
	"\tvec4 offset;\n"
	"\tSMAANeighborhoodBlendingVS(texcoord, offset);\n"
	"\tresult = SMAANeighborhoodBlendingPS(texcoord, offset, color_texture, weights_texture);\n"
	"}\n",
};
#endif

/* SDR brightness retains some of the strongest channel so coloured fixtures
and plasma can contribute even when their luma is low. */
static const char *const bloom_brightness =
	"float brightness(vec3 c) {\n"
	"    return mix(dot(c, vec3(0.2126, 0.7152, 0.0722)), max(c.r, max(c.g, c.b)), 0.35);\n"
	"}\n";

/* Limit the light a very hot pixel lends to the halo. The original
floating-point pixel still reaches the tone mapper at full brightness. */
static const char hdr_bloom_source_light[] =
	"vec3 source_light(vec3 encoded) {\n"
	"    vec3 light = pow(vec3(usable(encoded.r), usable(encoded.g), usable(encoded.b)), vec3(2.2));\n"
	"    float peak = max(light.r, max(light.g, light.b));\n"
	"    return light / (1.0 + 0.75 * max(peak - 1.0, 0.0));\n"
	"}\n";

static const char *const bloom_sources[] =
{
	"uniform sampler2D color_texture;\n"
	"uniform vec4 metrics;\n"
	"out vec4 result;\n"
	"void main() {\n"
	"    ivec2 start = ivec2(metrics.xy) + 4 * ivec2(gl_FragCoord.xy);\n"
	"    vec3 sum = vec3(0.0);\n"
	"    for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {\n"
	"        ivec2 p = min(start + ivec2(x,y), ivec2(metrics.zw) - 1);\n"
	"        vec3 c = texelFetch(color_texture, p, 0).rgb;\n"
	"#ifdef HDR_BLOOM\n"
	"        c = source_light(c);\n"
	"#endif\n"
	"        sum += c;\n"
	"    }\n"
	"    result = vec4(sum / 16.0, 1.0);\n"
	"}\n",
	"uniform sampler2D color_texture, wide_texture;\n"
	"#ifdef SURFACE_BLOOM\n"
	"uniform sampler2D surface_texture;\n"
	"#endif\n"
	"uniform vec4 metrics;\n"
	"out vec4 result;\n"
	"void main() {\n"
	"    ivec2 start = ivec2(metrics.xy) + 4 * ivec2(gl_FragCoord.xy);\n"
	"    vec2 size = ceil((metrics.zw - metrics.xy) / 16.0);\n"
	"    vec2 p = clamp(gl_FragCoord.xy * 0.25, vec2(0.5), size - 0.5);\n"
	"    float surround = brightness(texture(wide_texture, p / vec2(textureSize(wide_texture, 0))).rgb);\n"
	"    vec3 sum = vec3(0.0);\n"
	"    float sand = 0.0;\n"
	"    for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {\n"
	"        ivec2 pixel = min(start + ivec2(x,y), ivec2(metrics.zw) - 1);\n"
	"        vec3 c = texelFetch(color_texture, pixel, 0).rgb;\n"
	"#ifdef HDR_BLOOM\n"
	"        c = source_light(c);\n"
	"        float b = brightness(c);\n"
	"        float highlight = smoothstep(0.07, 0.80, b);\n"
	"        float contrast = smoothstep(0.015, 0.32, b - surround);\n"
	"#else\n"
	"        float b = brightness(c);\n"
	"        float highlight = smoothstep(0.30, 0.90, b);\n"
	"        float contrast = smoothstep(0.06, 0.41, b - surround);\n"
	"#endif\n"
	/* A sunlit patch can be as bright as its surroundings. Carry its light
	in the near blur's alpha so the contrast and room limits still apply
	only to ordinary bloom. */
	"#ifdef SURFACE_BLOOM\n"
	"        float light = texelFetch(surface_texture, pixel, 0).r;\n"
	"        sand += light * highlight;\n"
	"#endif\n"
	"        sum += c * highlight * contrast;\n"
	"    }\n"
	"    result = vec4(sum, sand) / 16.0;\n"
	"}\n",
	"uniform sampler2D color_texture;\n"
	"uniform vec4 metrics;\n"
	"uniform float sigma;\n"
	"out vec4 result;\n"
	"void main() {\n"
	"    ivec2 p = ivec2(gl_FragCoord.xy), step_texel = ivec2(metrics.xy);\n"
	"    ivec2 last = ivec2(metrics.zw) - 1;\n"
	"    vec4 sum = texelFetch(color_texture, p, 0);\n"
	"    float total = 1.0;\n"
	"    for (int i = 1; i <= int(ceil(3.0 * sigma)); ++i) {\n"
	"        float d = float(i) / sigma;\n"
	"        float w = exp(-0.5 * d * d);\n"
	"        sum += w * (texelFetch(color_texture, max(p - i * step_texel, ivec2(0)), 0)\n"
	"                  + texelFetch(color_texture, min(p + i * step_texel, last), 0));\n"
	"        total += 2.0 * w;\n"
	"    }\n"
	"    result = sum / total;\n"
	"}\n",
	"uniform float bloom_gain;\n"
	"uniform sampler2D color_texture, wide_texture, scene_texture;\n"
	"uniform vec4 metrics;\n"
	"out vec4 result;\n"
	"void main() {\n"
	"    vec2 p = (gl_FragCoord.xy - metrics.xy) * 0.25;\n"
	"    vec2 near_uv = clamp(p, vec2(0.5), metrics.zw - 0.5) / vec2(textureSize(color_texture, 0));\n"
	"    vec2 wide_uv = clamp(p * 0.25, vec2(0.5), ceil(metrics.zw * 0.25) - 0.5) / vec2(textureSize(wide_texture, 0));\n"
	"    vec4 local = texture(color_texture, near_uv);\n"
	"    vec3 glow = mix(local.rgb, texture(wide_texture, wide_uv).rgb, 0.75);\n"
	"    vec3 scene = texture(scene_texture, near_uv).rgb;\n"
	"    float room = 1.0 - smoothstep(0.14, 0.69, brightness(scene));\n"
	"    result = vec4(bloom_gain * room * glow, 1.0);\n"
	/* Use the local colour for the tint. Roll off bright sand before the
	blend so its grain remains visible even at the highest gain. */
	"    if (local.a > 0.0) {\n"
	"        vec3 sand = 4.0 * bloom_gain * local.a * scene * scene;\n"
	"        result.rgb += sand / (1.0 + sand);\n"
	"    }\n"
	"}\n"
};

/* a program, its samplers given their texture units; 0 if it does not
build */
static GLuint program_build(int which)
{
	static const char *const names[NUMBER_OF_POST_PROGRAMS] =
	{
		"FXAA", "SMAA edge detection", "SMAA blending weight", "SMAA neighborhood blending",
		"HDR tone mapping", "HDR presentation", "HDR calibration", "shadow blur",
		"bloom downsample", "bloom highlights", "bloom blur", "bloom composite",
		"HDR bloom scene", "HDR bloom highlights", "HDR bloom tone mapping",
		"surface bloom highlights", "HDR surface bloom highlights"
	};
	static const struct
	{
		const char *name;
		GLint unit;
	} units[] =
	{
		{ "color_texture", 0 }, { "edges_texture", 0 }, { "area_texture", 1 },
		{ "search_texture", 2 }, { "weights_texture", 1 },
		{ "near_texture", 2 }, { "wide_texture", 1 }, { "scene_texture", 2 },
		{ "surface_texture", 2 },
	};
	struct xgpu_text text = { 0 };
	GLuint fragment_shader, program;
	unsigned long index;

	if (!post.vertex_shader)
	{
		shader_header(&text);
		xgpu_text_append(&text, "%s", vertex_source);
		post.vertex_shader = xgpu_compile_shader(GL_VERTEX_SHADER, text.buffer, "post-process");
		text.length = 0;
	}
	shader_header(&text);
	if (which == _post_program_fxaa)
	{
		xgpu_text_append(&text, "%s", fxaa_source);
	}
	else if (which == _post_program_tone_map || which == _post_program_hdr_bloom_tone_map)
	{
		if (which == _post_program_hdr_bloom_tone_map)
			xgpu_text_append(&text, "#define HDR_BLOOM\n%s%s", bloom_brightness, hdr_bloom_composite);
		xgpu_text_append(&text, "%s%s", usable_light, tone_map_source);
	}
	else if (which == _post_program_present)
	{
		xgpu_text_append(&text, "%s", present_source);
	}
	else if (which == _post_program_fill)
	{
		xgpu_text_append(&text, "%s", fill_source);
	}
	else if (which == _post_program_shadow_blur)
	{
		xgpu_text_append(&text, "%s", shadow_blur_source);
	}
	else if (which == _post_program_surface_bloom_extract || which == _post_program_hdr_surface_bloom_extract)
	{
		xgpu_text_append(&text, "#define SURFACE_BLOOM\n%s", bloom_brightness);
		if (which == _post_program_hdr_surface_bloom_extract)
			xgpu_text_append(&text, "#define HDR_BLOOM\n%s%s", usable_light, hdr_bloom_source_light);
		xgpu_text_append(&text, "%s", bloom_sources[_post_program_bloom_extract - _post_program_bloom_downsample]);
	}
	else if (which == _post_program_hdr_bloom_scene || which == _post_program_hdr_bloom_extract)
	{
		int source = which == _post_program_hdr_bloom_scene ? _post_program_bloom_downsample : _post_program_bloom_extract;
		xgpu_text_append(&text, "#define HDR_BLOOM\n%s%s%s%s", bloom_brightness, usable_light, hdr_bloom_source_light,
			bloom_sources[source - _post_program_bloom_downsample]);
	}
	else if (which >= _post_program_bloom_downsample && which <= _post_program_bloom_composite)
	{
		xgpu_text_append(&text, "%s", bloom_brightness);
		xgpu_text_append(&text, "%s", bloom_sources[which - _post_program_bloom_downsample]);
	}
#ifndef HALO_GLES
	else if (xgpu_smaa_shader_size)
	{
		xgpu_text_append(&text,
			"#define SMAA_GLSL_4 1\n"
			"uniform vec4 metrics;\n"
			"#define SMAA_RT_METRICS metrics\n"
			"#define SMAA_PRESET_HIGH 1\n"
			"%s\n%s",
			(const char *)xgpu_smaa_shader, smaa_mains[which - _post_program_smaa_edges]);
	}
#endif
	else
	{
		platform_log("anti-aliasing: the build has no SMAA");
		free(text.buffer);
		return 0;
	}
	fragment_shader = post.vertex_shader ?
		xgpu_compile_shader(GL_FRAGMENT_SHADER, text.buffer, names[which]) :
		0;
	free(text.buffer);
	if (!fragment_shader)
		return 0;
	program = xgpu_link_program(post.vertex_shader, fragment_shader, names[which]);
	glDeleteShader(fragment_shader);
	if (!program)
		return 0;
	glUseProgram(program);
	/* (a name the program does not have is location -1, which is ignored) */
	for (index = 0; index < sizeof(units) / sizeof(units[0]); index++)
		glUniform1i(glGetUniformLocation(program, units[index].name), units[index].unit);
	post.metrics[which] = glGetUniformLocation(program, "metrics");
	if (which == _post_program_bloom_blur)
		post.bloom_sigma = glGetUniformLocation(program, "sigma");
	if (which == _post_program_fxaa)
		post.bounds = glGetUniformLocation(program, "bounds");
	else if (which == _post_program_tone_map)
		post.tone = glGetUniformLocation(program, "tone");
	else if (which == _post_program_hdr_bloom_tone_map)
	{
		post.bloom_tone = glGetUniformLocation(program, "tone");
		post.bloom_view = glGetUniformLocation(program, "bloom_view");
	}
	else if (which == _post_program_present)
	{
		post.rectangle = glGetUniformLocation(program, "rectangle");
		post.scale = glGetUniformLocation(program, "scale");
		post.steps = glGetUniformLocation(program, "steps");
	}
	else if (which == _post_program_fill)
	{
		post.fill_color = glGetUniformLocation(program, "color");
		post.fill_ring = glGetUniformLocation(program, "ring");
	}
	else if (which == _post_program_shadow_blur)
	{
		post.shadow_blur = glGetUniformLocation(program, "blur");
	}
	return program;
}

/* ---------- textures */

static GLuint texture_new(GLenum format, unsigned long width, unsigned long height, GLenum data_format,
	const void *data)
{
	GLuint texture;

	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
	/* (OpenGL ES takes a half float format's texels only as half floats) */
	glTexImage2D(GL_TEXTURE_2D, 0, (GLint)format, (GLsizei)width, (GLsizei)height, 0, data_format,
		format == GL_RGBA16F ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE, data);
	return texture;
}

static GLuint framebuffer_new(GLuint texture)
{
	GLuint framebuffer;
	GLenum draw_buffer = GL_COLOR_ATTACHMENT0;

	glGenFramebuffers(1, &framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
	glDrawBuffers(1, &draw_buffer);
	return framebuffer;
}

/* the passes' textures, of the target's size (SMAA's only for SMAA); color
is the target's format, so that the copy is exact */
static void textures_fit(BOOL smaa, GLenum format, unsigned long width, unsigned long height)
{
	if (post.width != width || post.height != height || post.color_format != format)
	{
		GLuint textures[3] = { post.color, post.edges, post.weights };
		GLuint framebuffers[3] = { post.color_framebuffer, post.edges_framebuffer, post.weights_framebuffer };

		glDeleteFramebuffers(3, framebuffers);
		glDeleteTextures(3, textures);
		post.color = post.edges = post.weights = 0;
		post.width = width;
		post.height = height;
		post.color_format = format;
		post.color = texture_new(format, width, height, GL_RGBA, NULL);
		post.color_framebuffer = framebuffer_new(post.color);
	}
	if (smaa && !post.edges)
	{
		post.edges = texture_new(GL_RG8, width, height, GL_RG, NULL);
		post.weights = texture_new(GL_RGBA8, width, height, GL_RGBA, NULL);
		post.edges_framebuffer = framebuffer_new(post.edges);
		post.weights_framebuffer = framebuffer_new(post.weights);
	}
}

#ifndef HALO_GLES
/* a lookup texture of SMAA's from its zlib stream; 0 if it does not
inflate */
static GLuint lookup_texture(const unsigned int *stream, unsigned long stream_size, GLenum format,
	GLenum data_format, unsigned long width, unsigned long height, unsigned long texel_size)
{
	uLongf size = (uLongf)(width * height * texel_size);
	unsigned char *texels = malloc(size);
	GLuint texture = 0;
	int result;

	if (!texels)
		return 0;
	result = uncompress(texels, &size, (const Bytef *)stream, (uLong)stream_size);
	/* (the size says whether it is whole, as with the game's zlib 1.1,
	which could stop short of saying the stream had ended) */
	if ((result == Z_OK || result == Z_BUF_ERROR) && size == (uLongf)(width * height * texel_size))
	{
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		texture = texture_new(format, width, height, data_format, texels);
	}
	free(texels);
	return texture;
}
#endif

/* ---------- the passes */

static void texture_bind(GLuint unit, GLuint texture)
{
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(GL_TEXTURE_2D, texture);
	glBindSampler(unit, post.sampler);
}

/* a program's triangle drawn into a framebuffer over the rectangle;
color_only keeps the framebuffer's alpha */
static void pass_draw(int which, GLuint framebuffer, const GLint corners[4], BOOL color_only)
{
	float metrics[4];

	metrics[0] = 1.0f / (float)post.width;
	metrics[1] = 1.0f / (float)post.height;
	metrics[2] = (float)post.width;
	metrics[3] = (float)post.height;
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glViewport(corners[0], corners[1], corners[2] - corners[0], corners[3] - corners[1]);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, color_only ? GL_FALSE : GL_TRUE);
	glUseProgram(post.programs[which]);
	glUniform4fv(post.metrics[which], 1, metrics);
	glDrawArrays(GL_TRIANGLES, 0, 3);
}

/* an intermediate emptied, all of it, so that no edge of another window's
pass is found: SMAA's passes write only where there is an edge */
static void intermediate_clear(GLuint framebuffer)
{
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	glClear(GL_COLOR_BUFFER_BIT);
}

/* the sampler and the vertex array every pass uses */
static void common_prepare(void)
{
	if (!post.sampler)
	{
		glGenSamplers(1, &post.sampler);
		glSamplerParameteri(post.sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glSamplerParameteri(post.sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glSamplerParameteri(post.sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glSamplerParameteri(post.sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glGenVertexArrays(1, &post.vertex_array);
	}
}

/* a set's programs, built if they are not; FALSE (and the set failed) if one
does not build */
static BOOL programs_prepare(int set, int first, int last)
{
	int which;

	if (post.failed[set])
		return FALSE;
	for (which = first; which <= last; which++)
	{
		if (!post.programs[which] && !(post.programs[which] = program_build(which)))
		{
			post.failed[set] = TRUE;
			return FALSE;
		}
	}
	common_prepare();
	return TRUE;
}

/* the state a pass draws in, whatever the game's was */
static void pass_state(void)
{
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);
	glDisable(GL_POLYGON_OFFSET_FILL);
#ifndef HALO_GLES
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif
	glBindVertexArray(post.vertex_array);
}

/* the target's pixels over the rectangle into color, read while the target
is drawn into */
static void color_copy(GLuint framebuffer, const GLint corners[4])
{
	glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, post.color_framebuffer);
	glBlitFramebuffer(corners[0], corners[1], corners[2], corners[3], corners[0], corners[1], corners[2], corners[3],
		GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

BOOL xgpu_post_prepare(BOOL smaa)
{
	if (!(smaa ?
		programs_prepare(_post_set_smaa, _post_program_smaa_edges, _post_program_smaa_blend) :
		programs_prepare(_post_set_fxaa, _post_program_fxaa, _post_program_fxaa)))
	{
		return FALSE;
	}
#ifndef HALO_GLES
	if (smaa && !post.area)
	{
		post.area = lookup_texture(xgpu_smaa_area_texture, xgpu_smaa_area_texture_size, GL_RG8, GL_RG,
			160, 560, 2);
		post.search = lookup_texture(xgpu_smaa_search_texture, xgpu_smaa_search_texture_size, GL_R8, GL_RED,
			64, 16, 1);
		if (!post.area || !post.search)
		{
			platform_log("anti-aliasing: cannot inflate SMAA's lookup textures");
			post.failed[_post_set_smaa] = TRUE;
			return FALSE;
		}
	}
#endif
	return TRUE;
}

BOOL xgpu_post_prepare_hdr(void)
{
	return programs_prepare(_post_set_hdr, _post_program_tone_map, _post_program_present);
}

void xgpu_post_surface_bloom_dispose(void)
{
	if (surface_bloom.texture)
	{
		glDeleteFramebuffers(1, &surface_bloom.resolve);
		glDeleteRenderbuffers(1, &surface_bloom.multisample);
		glDeleteTextures(1, &surface_bloom.texture);
		memset(&surface_bloom, 0, sizeof(surface_bloom));
	}
}

BOOL xgpu_post_prepare_surface_bloom(BOOL hdr)
{
	int extract = hdr ? _post_program_hdr_surface_bloom_extract : _post_program_surface_bloom_extract;

	return programs_prepare(_post_set_surface_bloom, extract, extract);
}

/* The lightmap pass writes colour and depth without blending. Its second
output gets the same depth test, cutouts and sample coverage as the world. */
BOOL xgpu_post_surface_bloom_begin(GLuint framebuffer, GLsizei width, GLsizei height, int samples)
{
	GLenum buffers[2] = { GL_NONE, GL_COLOR_ATTACHMENT1 };

	if (surface_bloom.width != width || surface_bloom.height != height || surface_bloom.samples != samples)
	{
		xgpu_post_surface_bloom_dispose();
		surface_bloom.texture = texture_new(GL_R8, width, height, GL_RED, NULL);
		if (!surface_bloom.texture)
			goto failed;
		if (samples)
		{
			surface_bloom.resolve = framebuffer_new(surface_bloom.texture);
			if (!surface_bloom.resolve || glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
				goto failed;
			glGenRenderbuffers(1, &surface_bloom.multisample);
			if (!surface_bloom.multisample)
				goto failed;
			glBindRenderbuffer(GL_RENDERBUFFER, surface_bloom.multisample);
			glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_R8, width, height);
			glBindRenderbuffer(GL_RENDERBUFFER, 0);
		}
		surface_bloom.width = width;
		surface_bloom.height = height;
		surface_bloom.samples = samples;
	}
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	if (samples)
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, surface_bloom.multisample);
	else
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, surface_bloom.texture, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, 0);
		goto failed;
	}
	surface_bloom.framebuffer = framebuffer;
	glDrawBuffers(2, buffers);
	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT);
	buffers[0] = GL_COLOR_ATTACHMENT0;
	glDrawBuffers(2, buffers);
	return TRUE;

failed:
	platform_log("surface bloom: cannot allocate %dx%d mask with %d samples", width, height, samples);
	xgpu_post_surface_bloom_dispose();
	return FALSE;
}

void xgpu_post_surface_bloom_end(BOOL keep)
{
	GLenum color = GL_COLOR_ATTACHMENT0;

	glBindFramebuffer(GL_FRAMEBUFFER, surface_bloom.framebuffer);
	glDrawBuffers(1, &color);
	if (keep && surface_bloom.samples)
	{
		GLsizei w = surface_bloom.width, h = surface_bloom.height;

		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, surface_bloom.resolve);
		glReadBuffer(GL_COLOR_ATTACHMENT1);
		glDisable(GL_SCISSOR_TEST);
		glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		glReadBuffer(GL_COLOR_ATTACHMENT0);
		glBindFramebuffer(GL_FRAMEBUFFER, surface_bloom.framebuffer);
	}
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, 0);
	surface_bloom.ready = keep;
}

BOOL xgpu_post_prepare_bloom(BOOL hdr, float strength)
{
	GLuint program;
	BOOL ready;

	if (hdr)
		ready = programs_prepare(_post_set_hdr_bloom, _post_program_bloom_downsample, _post_program_bloom_downsample) &&
			programs_prepare(_post_set_hdr_bloom, _post_program_bloom_blur, _post_program_bloom_blur) &&
			programs_prepare(_post_set_hdr_bloom, _post_program_hdr_bloom_scene, _post_program_hdr_bloom_tone_map);
	else
		ready = programs_prepare(_post_set_bloom, _post_program_bloom_downsample, _post_program_bloom_composite);
	if (!ready)
		return FALSE;
	program = post.programs[hdr ? _post_program_hdr_bloom_tone_map : _post_program_bloom_composite];
	glUseProgram(program);
	glUniform1f(glGetUniformLocation(program, "bloom_gain"), (hdr ? 0.18f : 0.95f) * strength);
	return TRUE;
}

static void bloom_draw(int which, GLuint texture, GLuint framebuffer, float x, float y, float z, float w)
{
	float metrics[4] = { x, y, z, w };

	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	texture_bind(0, texture);
	glUseProgram(post.programs[which]);
	glUniform4fv(post.metrics[which], 1, metrics);
	glDrawArrays(GL_TRIANGLES, 0, 3);
}

static void bloom_blur(int target, int scratch, GLsizei width, GLsizei height, float sigma)
{
	glUseProgram(post.programs[_post_program_bloom_blur]);
	glUniform1f(post.bloom_sigma, sigma);
	bloom_draw(_post_program_bloom_blur, post.bloom_textures[target], post.bloom_framebuffers[scratch], 1, 0, width, height);
	bloom_draw(_post_program_bloom_blur, post.bloom_textures[scratch], post.bloom_framebuffers[target], 0, 1, width, height);
}

BOOL xgpu_post_bloom(GLuint source_texture, GLuint destination, GLsizei width, GLsizei height, const GLint corners[4],
	GLenum format, BOOL hdr)
{
	GLsizei across = (corners[2] - corners[0] + 3) / 4;
	GLsizei down = (corners[3] - corners[1] + 3) / 4;
	GLsizei wide_width = (across + 3) / 4, wide_height = (down + 3) / 4;
	int i;
	int extract = hdr ? _post_program_hdr_bloom_extract : _post_program_bloom_extract;
	int set = hdr ? _post_set_hdr_bloom : _post_set_bloom;

	/* Each view consumes its own mask, including when the next has no sand. */
	BOOL surface = surface_bloom.ready && surface_bloom.width == width && surface_bloom.height == height;

	surface_bloom.ready = FALSE;
	if (post.failed[set])
		return FALSE;
	if (corners[2] <= corners[0] || corners[3] <= corners[1])
		return TRUE;
	/* size the scratch textures to the back buffer once for all the player views */
	width = (width + 3) / 4;
	height = (height + 3) / 4;
	if (width != post.bloom_width || height != post.bloom_height || format != post.bloom_format)
	{
		glDeleteFramebuffers(NUMBER_OF_BLOOM_TARGETS, post.bloom_framebuffers);
		glDeleteTextures(NUMBER_OF_BLOOM_TARGETS, post.bloom_textures);
		memset(post.bloom_framebuffers, 0, sizeof(post.bloom_framebuffers));
		memset(post.bloom_textures, 0, sizeof(post.bloom_textures));
		for (i = 0; i < NUMBER_OF_BLOOM_TARGETS; i++)
		{
			GLsizei w = i >= _bloom_wide ? (width + 3) / 4 : width;
			GLsizei h = i >= _bloom_wide ? (height + 3) / 4 : height;
			post.bloom_textures[i] = texture_new(format, w, h, GL_RGBA, NULL);
			post.bloom_framebuffers[i] = framebuffer_new(post.bloom_textures[i]);
			if (!post.bloom_framebuffers[i] || glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
			{
				platform_log("bloom: cannot allocate %dx%d render target", w, h);
				glDeleteFramebuffers(NUMBER_OF_BLOOM_TARGETS, post.bloom_framebuffers);
				glDeleteTextures(NUMBER_OF_BLOOM_TARGETS, post.bloom_textures);
				memset(post.bloom_framebuffers, 0, sizeof(post.bloom_framebuffers));
				memset(post.bloom_textures, 0, sizeof(post.bloom_textures));
				post.bloom_format = 0;
				post.failed[set] = TRUE;
				return FALSE;
			}
		}
		post.bloom_format = format;
		post.bloom_width = width;
		post.bloom_height = height;
	}
	pass_state();
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glViewport(0, 0, across, down);
	bloom_draw(hdr ? _post_program_hdr_bloom_scene : _post_program_bloom_downsample, source_texture, post.bloom_framebuffers[_bloom_scene],
		corners[0], corners[1], corners[2], corners[3]);
	/* Compare the highlight with its surroundings so pale walls and snow
	contribute less than an isolated fixture. Both broad blurs use the
	smaller targets; their radii follow the height of this player's view. */
	glViewport(0, 0, wide_width, wide_height);
	bloom_draw(_post_program_bloom_downsample, post.bloom_textures[_bloom_scene], post.bloom_framebuffers[_bloom_wide],
		0, 0, across, down);
	bloom_blur(_bloom_wide, _bloom_wide_scratch, wide_width, wide_height, 0.040f * down / 4.0f);
	glViewport(0, 0, across, down);
	texture_bind(1, post.bloom_textures[_bloom_wide]);
	if (surface)
	{
		texture_bind(2, surface_bloom.texture);
		extract = hdr ? _post_program_hdr_surface_bloom_extract : _post_program_surface_bloom_extract;
	}
	bloom_draw(extract, source_texture, post.bloom_framebuffers[_bloom_highlights],
		corners[0], corners[1], corners[2], corners[3]);
	glViewport(0, 0, wide_width, wide_height);
	bloom_draw(_post_program_bloom_downsample, post.bloom_textures[_bloom_highlights], post.bloom_framebuffers[_bloom_wide],
		0, 0, across, down);
	bloom_blur(_bloom_wide, _bloom_wide_scratch, wide_width, wide_height, 0.030f * down / 4.0f);
	glViewport(0, 0, across, down);
	bloom_blur(_bloom_highlights, _bloom_near_scratch, across, down, 0.009f * down);
	/* HDR combines these two textures with the scene inside tone mapping. */
	if (hdr)
		return TRUE;
	/* the light uses each channel's remaining SDR headroom; blending into
	the original target also preserves the individual samples with MSAA */
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
	glViewport(corners[0], corners[1], corners[2] - corners[0], corners[3] - corners[1]);
	glEnable(GL_BLEND);
	glBlendEquation(GL_FUNC_ADD);
	glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE);
	texture_bind(1, post.bloom_textures[_bloom_wide]);
	texture_bind(2, post.bloom_textures[_bloom_scene]);
	bloom_draw(_post_program_bloom_composite, post.bloom_textures[_bloom_highlights], destination, corners[0], corners[1], across, down);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	return TRUE;
}

BOOL xgpu_post_anti_alias(BOOL smaa, GLuint framebuffer, GLenum format, unsigned long width,
	unsigned long height, const GLint corners[4])
{
	/* (made already, as the setting was chosen) */
	if (!xgpu_post_prepare(smaa))
		return FALSE;
	textures_fit(smaa, format, width, height);
	pass_state();
	color_copy(framebuffer, corners);

	if (!smaa)
	{
		float bounds[4];

		/* (split screen: no texel of the next window is read) */
		bounds[0] = ((float)corners[0] + 0.5f) / (float)width;
		bounds[1] = ((float)corners[1] + 0.5f) / (float)height;
		bounds[2] = ((float)corners[2] - 0.5f) / (float)width;
		bounds[3] = ((float)corners[3] - 0.5f) / (float)height;
		texture_bind(0, post.color);
		glUseProgram(post.programs[_post_program_fxaa]);
		glUniform4fv(post.bounds, 1, bounds);
		pass_draw(_post_program_fxaa, framebuffer, corners, TRUE);
	}
	else
	{
		intermediate_clear(post.edges_framebuffer);
		texture_bind(0, post.color);
		pass_draw(_post_program_smaa_edges, post.edges_framebuffer, corners, FALSE);

		intermediate_clear(post.weights_framebuffer);
		texture_bind(0, post.edges);
		texture_bind(1, post.area);
		texture_bind(2, post.search);
		pass_draw(_post_program_smaa_weights, post.weights_framebuffer, corners, FALSE);

		texture_bind(0, post.color);
		texture_bind(1, post.weights);
		pass_draw(_post_program_smaa_blend, framebuffer, corners, TRUE);
	}
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	return TRUE;
}

BOOL xgpu_post_tone_map(GLuint source, GLuint source_texture, GLuint destination, unsigned long width, unsigned long height,
	const GLint corners[4], const struct xgpu_tone_mapping *tone_mapping, BOOL bloom)
{
	int program = bloom ? _post_program_hdr_bloom_tone_map : _post_program_tone_map;
	float tone[4];

	if (!xgpu_post_prepare_hdr())
		return FALSE;
	textures_fit(FALSE, GL_RGBA16F, width, height);
	pass_state();
	if (destination == source)
	{
		/* (a pass cannot read the texture it draws into) */
		color_copy(source, corners);
		source_texture = post.color;
	}

	tone[0] = (float)tone_mapping->curve;
	tone[1] = tone_mapping->exposure;
	tone[2] = tone_mapping->peak;
	tone[3] = tone_mapping->paper;
	texture_bind(0, source_texture);
	glUseProgram(post.programs[program]);
	if (bloom)
	{
		float view[4] = { corners[0], corners[1], (corners[2] - corners[0] + 3) / 4, (corners[3] - corners[1] + 3) / 4 };

		texture_bind(1, post.bloom_textures[_bloom_wide]);
		texture_bind(2, post.bloom_textures[_bloom_highlights]);
		glUniform4fv(post.bloom_view, 1, view);
	}
	glUniform4fv(bloom ? post.bloom_tone : post.tone, 1, tone);
	pass_draw(program, destination, corners, TRUE);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	return TRUE;
}

BOOL xgpu_post_present(GLuint texture, int x, int y, int width, int height, float scale, float steps)
{
	float rectangle[4];

	if (!xgpu_post_prepare_hdr() || width <= 0 || height <= 0)
		return FALSE;
	pass_state();
	rectangle[0] = (float)x;
	rectangle[1] = (float)y;
	rectangle[2] = 1.0f / (float)width;
	rectangle[3] = 1.0f / (float)height;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(x, y, width, height);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	texture_bind(0, texture);
	glUseProgram(post.programs[_post_program_present]);
	glUniform4fv(post.rectangle, 1, rectangle);
	glUniform1f(post.scale, scale);
	glUniform1f(post.steps, steps);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	return TRUE;
}

BOOL xgpu_post_fill(const GLint corners[4], const float color[3], const float ring[4])
{
	float values[4];

	if (!programs_prepare(_post_set_fill, _post_program_fill, _post_program_fill))
		return FALSE;
	if (corners[2] <= corners[0] || corners[3] <= corners[1])
		return TRUE;
	pass_state();
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(corners[0], corners[1], corners[2] - corners[0], corners[3] - corners[1]);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glUseProgram(post.programs[_post_program_fill]);
	values[0] = color[0];
	values[1] = color[1];
	values[2] = color[2];
	values[3] = 1.0f;
	glUniform4fv(post.fill_color, 1, values);
	glUniform4fv(post.fill_ring, 1, ring);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	return TRUE;
}

#ifndef HALO_GLES
BOOL xgpu_post_shadow_blur(GLuint source_texture, unsigned long source_width, GLuint destination_texture,
	GLuint destination, unsigned long width, unsigned long height, long scale)
{
	static const float border[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float metrics[4];
	float blur[4];
	int slot = 0;

	if (scale < 2 || scale > 8 || (source_width != width && source_width != 2 * width) ||
		!programs_prepare(_post_set_shadow_blur, _post_program_shadow_blur, _post_program_shadow_blur))
	{
		return FALSE;
	}
	while ((1L << slot) < scale)
		slot++;
	if (!post.shadow_sampler)
	{
		glGenSamplers(1, &post.shadow_sampler);
		glSamplerParameteri(post.shadow_sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glSamplerParameteri(post.shadow_sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glSamplerParameteri(post.shadow_sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
		glSamplerParameteri(post.shadow_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
		glSamplerParameterfv(post.shadow_sampler, GL_TEXTURE_BORDER_COLOR, border);
	}
	if (post.shadow_widths[slot] != width)
	{
		glDeleteFramebuffers(1, &post.shadow_framebuffers[slot]);
		glDeleteTextures(1, &post.shadow_textures[slot]);
		post.shadow_textures[slot] = texture_new(GL_RGBA8, width, height, GL_RGBA, NULL);
		post.shadow_framebuffers[slot] = framebuffer_new(post.shadow_textures[slot]);
		post.shadow_widths[slot] = width;
	}
	pass_state();
	/* (the maps' alpha is left as it is, as the game's blur leaves it) */
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
	glUseProgram(post.programs[_post_program_shadow_blur]);
	metrics[0] = 1.0f / (float)width;
	metrics[1] = 1.0f / (float)height;
	metrics[2] = (float)width;
	metrics[3] = (float)height;
	glUniform4fv(post.metrics[_post_program_shadow_blur], 1, metrics);
	glViewport(0, 0, (GLsizei)width, (GLsizei)height);
	glActiveTexture(GL_TEXTURE0);
	glBindSampler(0, post.shadow_sampler);

	/* a source twice the size averaged down into the destination: a scale
	of a half is the one tap, at each destination texel's middle, between
	four of the source's, which the linear filter averages */
	if (source_width != width)
	{
		blur[0] = 0.0f;
		blur[1] = 0.0f;
		blur[2] = 0.5f;
		blur[3] = 0.0f;
		glUniform4fv(post.shadow_blur, 1, blur);
		glBindTexture(GL_TEXTURE_2D, source_texture);
		glBindFramebuffer(GL_FRAMEBUFFER, destination);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		source_texture = destination_texture;
	}

	/* across, into the pass's texture */
	blur[0] = metrics[0];
	blur[1] = 0.0f;
	blur[2] = (float)scale;
	blur[3] = 0.0f;
	glUniform4fv(post.shadow_blur, 1, blur);
	glBindTexture(GL_TEXTURE_2D, source_texture);
	glBindFramebuffer(GL_FRAMEBUFFER, post.shadow_framebuffers[slot]);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	/* down, into the destination */
	blur[0] = 0.0f;
	blur[1] = metrics[1];
	glUniform4fv(post.shadow_blur, 1, blur);
	glBindTexture(GL_TEXTURE_2D, post.shadow_textures[slot]);
	glBindFramebuffer(GL_FRAMEBUFFER, destination);
	glDrawArrays(GL_TRIANGLES, 0, 3);

	glBindSampler(0, 0);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	return TRUE;
}
#endif
