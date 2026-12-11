/*
SHADOW_FILTER_KEY.C (test)

The shader cache outlives a map. A change of filter between maps must
reach model receivers even when every other draw state is identical.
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
static int hard;
static GLuint compiled;
static int modern_shadows_hard_enabled(void) { return hard; }
static void *device_record_new(size_t bytes) { return calloc(1, bytes); }
static char *nv2a_pixel_shader_to_glsl(const struct nv2a_pixel_shader_key *key)
{
	return key->hard_model_shadow ? "hard" : "other";
}
static GLuint fragment_source_get(char *source) { return ++compiled; }
#include "under_test.inc"

int main(void)
{
	struct nv2a_pixel_shader_key key = {0};
	GLuint stock = fragment_shader_get(&key);
	int variant;

	for (variant = 3; variant <= 5; variant += 2)
	{
		GLuint soft, sharp;

		key.modern_shadow = variant;
		hard = 0;
		soft = fragment_shader_get(&key);
		CHECK(!key.hard_model_shadow, "soft map received the hard filter");
		hard = 1;
		sharp = fragment_shader_get(&key);
		CHECK(key.hard_model_shadow && sharp != soft, "reused the previous map's filter");
		key.modern_shadow = 0;
		CHECK(fragment_shader_get(&key) == stock && !key.hard_model_shadow, "fallback kept the model filter");
		key.modern_shadow = variant;
		hard = 0;
		CHECK(fragment_shader_get(&key) == soft, "lost the cached soft program");
	}
	return 0;
}
