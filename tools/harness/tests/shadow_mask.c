#include "harness.h"

typedef unsigned int GLuint, GLenum, DWORD, D3DCOLOR;
typedef int BOOL;
struct xgpu_texture_description { unsigned long width, height, depth, format, linear, cube_map, hires; };
enum { GL_NO_ERROR, GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_RED, GL_R8, GL_UNSIGNED_BYTE,
       GL_TEXTURE_MAX_LEVEL, GL_UNPACK_ALIGNMENT, D3DFMT_A8R8G8B8 };
static int generated, deleted, error, swizzle, base_only;
static const unsigned char coverage[] = {0, 127, 128, 254};
static int decode_level(const struct xgpu_texture_description *d, int level, const void *src,
	const void *palette, unsigned long *out)
{
	int i;
	CHECK(!level && !palette && src == coverage, "original immutable base level");
	for (i = 0; i < 4; i++) out[i] = ((unsigned long)coverage[i] << 24) | 0x123456;
	return TRUE;
}
static void glTexParameteri(int target, int name, int value)
{
	if (name == GL_TEXTURE_SWIZZLE_A) swizzle = value;
	if (name == GL_TEXTURE_MAX_LEVEL) base_only = value == 0;
}
static void glTexImage2D(int target, int level, int storage, int width, int height, int border,
	int channel, int type, const void *bytes)
{
	CHECK(target == GL_TEXTURE_2D && !level && storage == GL_R8 && width == 2 && height == 2 &&
		channel == GL_RED && type == GL_UNSIGNED_BYTE && swizzle == GL_RED && base_only,
		"normal alpha sampling from a single red channel");
	CHECK(!memcmp(bytes, coverage, sizeof(coverage)), "filter the exact alpha values, including both sides of the threshold");
}
static void glGenTextures(int n, GLuint *texture) { *texture = 10 + ++generated; }
static void glDeleteTextures(int n, GLuint *texture) { deleted += n; }
static int glGetError(void) { return error; }
static unsigned long mcc_texture_bucket(const void *resource) { return 0; }
#define glBindTexture(...) ((void)0)
#define glPixelStorei(...) ((void)0)
#define xgpu_gl_state_invalidate() ((void)0)
#define xgpu_texture_lookups_changed() ((void)0)
#define xgpu_mcc_texture_unbind(...) ((void)0)
static int decode_disposed;
static void xgpu_mcc_decode_dispose(void) { decode_disposed++; }
#include "under_test.inc"

int main(void)
{
	struct mcc_gpu_texture *entry = calloc(1, sizeof(*entry));
	DWORD copy[5] = {0};
	entry->target = GL_TEXTURE_2D;
	entry->texture = 7;
	entry->pixels = coverage;
	entry->bytes = 16;
	entry->description.width = entry->description.height = 2;
	entry->description.depth = 1;
	mcc_gpu_textures[0] = mcc_gpu_hardware[0] = entry;
	CHECK(xgpu_mcc_shadow_mask(entry->header, 7) == 7, "unsupported format");
	entry->description.format = D3DFMT_A8R8G8B8;
	CHECK(xgpu_mcc_shadow_mask(copy, 7) == 7 && xgpu_mcc_shadow_mask(entry->header, 8) == 8,
		"neither a copied header nor a substituted texture owns the pixels");
	CHECK(!xgpu_upload_shadow_mask(&entry->description, coverage, 15), "short input");
	shadow_mask_bytes = 16 * 1024 * 1024;
	CHECK(xgpu_mcc_shadow_mask(entry->header, 7) == 7 && !generated, "respect the map budget");
	shadow_mask_bytes = 0;
	entry->mask_checked = FALSE;
	error = 1;
	CHECK(xgpu_mcc_shadow_mask(entry->header, 7) == 7 && deleted == 1, "failed upload falls back");
	CHECK(xgpu_mcc_shadow_mask(entry->header, 7) == 7 && generated == 1, "no per-frame retry");
	error = 0;
	entry->mask_checked = FALSE;
	CHECK(xgpu_mcc_shadow_mask(entry->header, 7) == 12 && xgpu_mcc_shadow_mask(entry->header, 7) == 12 &&
		generated == 2 && shadow_mask_bytes == 4 && entry->texture == 7, "reuse a separate mask");
	mcc_texture_bridge_dispose();
	CHECK(decode_disposed == 1, "release the last frame's MCC decode buffer at map unload");
	CHECK(!shadow_mask_bytes && deleted == 3 && !mcc_gpu_hardware[0], "release both textures and reset on unload");
	return 0;
}
