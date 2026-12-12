/* Track the levels each GL generation call actually writes. */
#include <assert.h>
#include <limits.h>
typedef int GLint;
#define GL_TEXTURE_2D 1
#define GL_TEXTURE_BASE_LEVEL 2
#define GL_TEXTURE_MAX_LEVEL 3
struct render_target_entry {
    struct { unsigned int texture; } target;
    unsigned long levels, max_level, mip_rendered_mask, mip_valid_mask;
};
static int base, max_level, generations;
static int pixels[5] = {100, 0, 200, 0, 0};
static void glBindTexture(int target, unsigned int texture) {}
static void glTexParameteri(int target, int parameter, int value)
{
    if (parameter == GL_TEXTURE_BASE_LEVEL) base = value;
    else max_level = value;
}
static void glGenerateMipmap(int target)
{
    int level;
    generations++;
    for (level = base + 1; level <= max_level; level++) pixels[level] = pixels[base];
}
static void xgpu_gl_state_invalidate(void) {}
#include "render_target_mip_gaps.inc"

int main(void)
{
    struct render_target_entry entry = {{1}, 5, 4, 5, 5};
    render_target_prepare_mips(&entry, 5);
    assert(pixels[1] == 100 && pixels[2] == 200 && pixels[3] == 200 && pixels[4] == 200);
    assert(base == 0 && max_level == 4 && generations == 2);
    render_target_prepare_mips(&entry, 5);
    assert(generations == 2);
    render_target_prepare_mips(&entry, 2);
    assert(max_level == 1 && generations == 2);
    return 0;
}
