/*
SHADOW_FILTER_KEY.C (test)

The shader cache outlives a map. A change of filter between maps must
reach each receiver even when every other draw state is identical.
*/
#include "harness.h"

typedef unsigned long DWORD;
typedef unsigned int GLuint;
typedef int BOOL;
#define D3DRS_PS_MAX 64
#define FRAGMENT_BUCKETS 8
#include "types.inc"

static struct fragment_entry *fragment_buckets[FRAGMENT_BUCKETS];
static struct { const char *dump_shaders; } debug_settings;
static int filter;
static GLuint compiled;
static int modern_shadows_filter(void) { return filter; }
static void *device_record_new(size_t bytes) { return calloc(1, bytes); }
static char *nv2a_pixel_shader_to_glsl(const struct nv2a_pixel_shader_key *key)
{
	return "shader";
}
static GLuint fragment_source_get(char *source) { return ++compiled; }
#include "under_test.inc"

int main(void)
{
	struct nv2a_pixel_shader_key key = {0};
	GLuint stock = fragment_shader_get(&key);
	int variant;

	for (variant = 1; variant <= 5; variant++)
	{
		GLuint hard, fast, pcss;

		key.modern_shadow = variant;
		filter = 0;
		hard = fragment_shader_get(&key);
		CHECK(!key.shadow_filter, "Hard used a soft filter");
		filter = 1;
		fast = fragment_shader_get(&key);
		filter = 2;
		pcss = fragment_shader_get(&key);
		if (variant == 4)
			CHECK(hard == fast && fast == pcss, "beam compiled point filters");
		else
		{
			CHECK(hard != fast && hard != pcss, "reused Hard on a Soft map");
			CHECK(fast != pcss && key.shadow_filter == 2, "receiver reused Fast for PCSS");
		}
		key.modern_shadow = 0;
		CHECK(fragment_shader_get(&key) == stock && !key.shadow_filter, "fallback kept the filter");
		key.modern_shadow = variant;
		filter = 1;
		CHECK(fragment_shader_get(&key) == fast, "lost the cached Fast program");
		if (variant != 4) CHECK(key.shadow_filter == 1, "receiver used the wrong Fast filter");
	}
	return 0;
}
