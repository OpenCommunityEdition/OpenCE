/*
TEXT_HIRES.H

The game's text drawn with fonts at the display's resolution, in place of
the bitmap fonts of the maps (port/assets/fonts, embedded by
tools/embed_assets.py). The game lays its text out as before, from its font
tags' character widths; each character is drawn from a glyph of the font
that stands for its tag (fonts.json), rasterized with stb_truetype at as
many pixels as the display gives the 480 lines, into an atlas that the game
binds as a placeholder bitmap (source/rasterizer/rasterizer_text.c).
*/

#ifndef TEXT_HIRES_H
#define TEXT_HIRES_H

/* an embedded font, and the font tag it draws (by name) */
struct text_hires_embedded
{
	const char *tag;
	const char *file;
	const unsigned int *data;
	unsigned int size;
};

extern const struct text_hires_embedded text_hires_embedded[];
extern const unsigned int text_hires_embedded_count;

/* a glyph: its quad, in units of the 480 lines from the pen on the baseline,
its texels in the atlas, in texels of the atlas's placeholder bitmap, and
the font's advance for it, in units */
struct text_hires_glyph
{
	float left, top, right, bottom;
	float u0, v0, u1, v1;
	float advance;
};

/* the letters a font is fitted to its tag by: A to Z, then a to z */
#define TEXT_HIRES_FIT_LETTERS 52

/* The committed setting; checked before looking up cached font choices. */
int text_hires_enabled(void);

/* the font standing for a font tag, sized so that its capitals are
cap_height units tall and narrowed where its letters are wider than the
tag's letter_widths (TEXT_HIRES_FIT_LETTERS of them, 0 for a letter the tag
has not), its glyphs rasterized with oversample times the display's pixels
(for text drawn scaled up); -1 if none, or display.high_res_text is off */
long text_hires_font(char const *tag_name, float cap_height, short const *letter_widths, float oversample);
/* whether the font has a glyph for the character (it draws a string only
if it has all of its characters) */
int text_hires_covers(long font, unsigned long code);
/* the glyph of a character (rasterized into the atlas if it is not yet);
0 if it has none */
int text_hires_glyph(long font, unsigned long code, struct text_hires_glyph *glyph);
/* the atlas's placeholder: the D3D texture of the bitmap the game binds,
and its size; NULL forgets it */
void text_hires_register_atlas(const unsigned long *texture, unsigned long width, unsigned long height);

/* the GL texture of the atlas when data (a D3D texture's Data) is its
placeholder's, its rasterized glyphs uploaded; 0 otherwise */
#ifdef HALO_MACOS_NATIVE_METAL
#include <stdint.h>
struct text_hires_atlas_pixels
{
    const unsigned char *rgba;
    unsigned long width, height;
    uint64_t revision;
    unsigned long dirty_top, dirty_bottom;
};
int text_hires_atlas_pixels_since(unsigned long data, uint64_t previous, struct text_hires_atlas_pixels *out);
#else
unsigned int text_hires_atlas_texture(unsigned long data);
#endif

/* a function called before the atlas is emptied, which draws what has been
batched from it (rasterizer_xbox_text.c's rasterizer_text_flush) */
void text_hires_set_reset_hook(void (*hook)(void));
/* d3d8_gl.c: the display's pixels for each of the 480 lines */
float halo_screen_pixel_scale(void);

#endif
