#include "harness.h"
#include <stdint.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define ABS(a) MAX((a),-(a))
#define PIN(x,lo,hi) MIN(MAX(x,lo),hi)
typedef uint32_t pixel32;
typedef struct { real red, green, blue; } real_rgb_color;
struct shader { struct { byte reserved[36]; short type, pad; } base; };
struct tag_reference { long group_tag; char *name; long length, index; };
typedef unsigned short word;
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define TAG_STRING_LENGTH 31
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 8
#define MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT 8
#define MAXIMUM_SHADERS_PER_MODEL 32
#define MAXIMUM_NODES_PER_MODEL 64
#define BITMAP_GROUP_TAG 'bitm'
#define SHADER_DEFINITION_TAG 'shdr'
#define MODELS_GROUP_TAG 'mode'

struct tag_block { long count; void *address, *definition; };
struct model { struct tag_block shaders, nodes; };
struct bitmap_group { struct tag_block bitmaps; };
struct bitmap_data { int width, height, depth, type, mipmap_count, format, flags, pixels_offset, pixels_size; };
struct game_globals { struct tag_block first_person_interface; };
struct game_globals_first_person_interface { struct tag_reference hands; };
#include "types.inc"

static struct object_definition biped;
static struct object_function_definition functions[2];
static struct game_globals_first_person_interface first_person = { .hands.index = 2 };
static struct game_globals game_globals = { {1, &first_person} };
static struct model_shader_reference body = { .shader.index = 3 }, hands = { .shader.index = 4 };
static struct model models[] = { {0}, {{1, &body}, {2}}, {{1, &hands}, {2}} };
static struct { struct shader shader; word flags; } materials[2];
static struct { struct shader shader; struct shader_transparent transparent; } light;
static struct bitmap_data volume = {32, 32, 32, 1, 5, 11, 0, 0, 149796};
static struct bitmap_group noise = { {1, &volume} };
static int reads, replacement, corrupt;
static unsigned long mod_scans;
static boolean allowed = TRUE;
static long const groups[] = {'spla', 'mode', 'mode', 'soso', 'soso', 'schi'};

#define scenario_get_game_globals() (&game_globals)
#define object_definition_get(i) (&biped)
#define model_definition_get(i) (&models[i])
#define shader_definition_get(i) ((i) == 5 ? &light.shader : &materials[(i) - 3].shader)
#define bitmap_group_get(i) (&noise)
#define tag_get_group_tag(i) groups[i]
#define cache_file_tag_cache_contains(p, n) ((p) != NULL && (n) > 0)
#define mod_bitmaps_contain(b) replacement
#define bitmap_verify(b, import) TRUE
#define bitmap_get_pixel_data_size(b) 149796
#define SwitchToThread() CHECK(FALSE, "unexpected pending read")
#define config_changes() 1
#define config_string(key) "classic_with_sprinkles"
#define port_mods_scans() mod_scans
#define network_shield_look_allowed() allowed
static void shield_arcs_dispose(void) {}

static boolean tag_index_is_group(long index, long tag)
{
	if (index == 42)
		return tag == BITMAP_GROUP_TAG;
	return (unsigned long)index < NUMBEROF(groups) && (groups[index] == tag ||
		((groups[index] == 'soso' || groups[index] == 'schi') && tag == SHADER_DEFINITION_TAG));
}

static void cache_file_read(long index, long offset, long size, byte *data, boolean *complete, boolean blocking)
{
	CHECK(index == 42 && !offset && size == 149796 && blocking, "wrong noise read");
	reads++;
	memset(data, 0, size);
	data[size - 1] = corrupt;
	*complete = TRUE;
}

typedef struct { real_point3d position; } real_matrix4x3;
struct build_sprite_data { int count; };
static int begins, ends, offsets;
static struct { struct { real_point3d position; } camera; } render;
#define shield_arcs_prepare() TRUE
#define vector_from_points3d(a, b, out) ((out)->i = 1.f)
#define normalize3d(v) ((v)->i)
#define point_from_line3d(a, v, d, p) ((p)->x += (d))
#define build_sprite_from_bitmap_group(group, data, mode, seq, frame, pos, dir, angle, scale, color, fade, flags) \
	do { CHECK((scale) > 0.f && (fade) > 0.f, "invisible sprite"); (data)->count++; } while (0)

static void build_sprites_begin(struct build_sprite_data *data, short count, long index, void *shader, long flags)
{
	CHECK(count == 2 && flags && begins == ends, "first-person projection");
	begins++;
	data->count = 0;
}

static real viewmodel_shield_offset_amount(real const *values, real amount)
{
	CHECK(begins == ends + 1, "offset outside the weapon projection");
	offsets++;
	return amount;
}

static void build_sprites_end(struct build_sprite_data *data)
{
	CHECK(data->count, "empty sprite batch");
	ends++;
}

enum { _build_sprites_first_person_bit };
static int global_shader_effect_additive;
enum { _object_type_biped, _object_dead_bit, _object_shield_over_charging_bit,
	_object_shield_charging_bit, _object_shield_depleted_bit };
static struct unit_datum
{
	long definition_index;
	struct { short type, damage_flags; real shield_vitality; struct { short size; } node_matrices; } object;
	struct { long player_index; real active_camouflage; } unit;
} test_unit;
struct render_model_effect
{
	struct shader *modifier_shader;
	struct { real const *values; } modifier_animation;
};
static struct { real game_time_sec; } global_frame_parameters;
#define object_try_and_get(index) (&test_unit)
static void *rasterizer_memory_alloc(void const *source, unsigned long size);
#include "look.inc"

static struct shader_transparent_plasma_definition queued;

static void *rasterizer_memory_alloc(void const *source, unsigned long size)
{
	CHECK(size == sizeof(queued), "wrong plasma size");
	return memcpy(&queued, source, size);
}

static void check_overshield(struct shader_transparent_plasma_definition *p)
{
	real values[] = {0.f, 1.f};
	real_matrix4x3 nodes[2] = {0};
	struct render_model_effect effect = { &p->shader, {values} };

	recharges[0].charging = TRUE;
	test_unit.object.damage_flags = FLAG(_object_shield_over_charging_bit) | FLAG(_object_shield_charging_bit);
	test_unit.object.shield_vitality = .5f;
	shield_look_apply(0, 1, nodes, &effect, FALSE);
	CHECK(effect.modifier_shader == &queued.shader && queued.offset_amount == .0125f &&
		queued.offset_exponent == .5f && !recharges[0].charging, "overshield rise used ordinary recharge");
	CHECK(effect.modifier_animation.values == values && queued.intensity_exponent_source == 2,
		"lost the overshield animation");
	test_unit.object.damage_flags = 0;
	test_unit.object.shield_vitality = 2.f;
	effect.modifier_shader = &p->shader;
	shield_look_apply(0, 1, nodes, &effect, FALSE);
	CHECK(effect.modifier_shader == &queued.shader && queued.offset_amount == .0125f, "wide overshield");
	effect.modifier_shader = &p->shader;
	shield_look_apply(0, 2, nodes, &effect, TRUE);
	CHECK(effect.modifier_shader == &p->shader && p->offset_amount == .03f, "changed arms or map shader");
}

static void check_stock(struct shader_transparent_plasma_definition *p)
{
	struct object_function_definition *hit = &functions[1];
	long model;

	biped.object.model.index = 1;
	biped.object.function_modes[0] = _object_function_recent_shield_damage;
	biped.object.function_modes[1] = _object_function_shield_vitality;
	biped.object.functions.count = 2;
	biped.object.functions.address = functions;
	hit->period = hit->upper_bound = 1.f;
	hit->turn_off_with_function_index = NONE;
	hit->scale_function_by_function_index = 1;
	hit->map_result_to_transition_function = 2;
	shield_look_update();
	CHECK(shield_stock(0, p, &model) && model == 2, "stock rejected");
	check_overshield(p);
	CHECK(shield_stock(1, p, &model) && reads == 1, "shared noise read twice");
	hit->square_wave_threshold = .25f;
	CHECK(!shield_stock(2, p, &model), "custom square-wave hit");
	hit->square_wave_threshold = 0.f;
	materials[1].flags = FLAG(_shader_model_alpha_blended_decal_bit);
	CHECK(!shield_stock(3, p, &model), "hands overlay");
	materials[1].flags = 0;
	materials[0].flags = FLAG(_shader_model_alpha_blended_decal_bit);
	CHECK(!shield_stock(4, p, &model), "body overlay");
	materials[0].flags = 0;
	body.shader.index = 5;
	light.transparent.flags = FLAG(_shader_transparent_flag_decal_bit);
	light.transparent.framebuffer_blend_function = _shader_framebuffer_blend_function_add;
	light.transparent.lens_flare.index = NONE;
	light.transparent.maps.count = 1;
	CHECK(shield_stock(5, p, &model), "additive generator light");
	light.transparent.extra_layers.count = 1;
	CHECK(!shield_stock(6, p, &model), "custom extra layer");
	body.shader.index = 3;
	replacement = TRUE;
	mod_scans++;
	shield_look_update();
	CHECK(!shield_stock(0, p, &model), "mod rescan kept stock noise");
	replacement = FALSE;
	corrupt = TRUE;
	shield_look_reset();
	CHECK(!shield_stock(0, p, &model) && reads == 2, "new map kept old noise");
	corrupt = FALSE;
	allowed = FALSE;
	shield_look_update();
	allowed = TRUE;
	shield_look_update();
	CHECK(shield_stock(0, p, &model) && reads == 3, "permission change kept stale definition");
	volume.pixels_size--;
	shield_look_reset();
	CHECK(!shield_stock(0, p, &model) && reads == 3, "short noise read");
}

static void check_arcs(void)
{
	static pixel32 sheet[SHIELD_ARC_SIZE][SHIELD_ARC_SIZE];
	static pixel32 previous[SHIELD_ARC_HEIGHT][SHIELD_ARC_WIDTH];
	int i, x, y, cores = 0, glow = 0, changed = 0, shared = 0;
	int total = SHIELD_ARC_WIDTH * SHIELD_ARC_HEIGHT * SHIELD_ARC_FRAMES;

	for (i = 0; i < SHIELD_ARC_FRAMES; i++)
	{
		int lit = 0, white = 0;
		memset(sheet, 0, sizeof(sheet));
		shield_arc_frame(&sheet[1][1], i);
		for (y = 0; y < SHIELD_ARC_SIZE; y++)
			for (x = 0; x < SHIELD_ARC_SIZE; x++)
				if (sheet[y][x])
				{
					pixel32 pixel = sheet[y][x];
					unsigned red = (pixel >> 16) & 255, green = (pixel >> 8) & 255, blue = pixel & 255;

					CHECK(x > 1 && x < SHIELD_ARC_WIDTH && y > 1 && y < SHIELD_ARC_HEIGHT,
						"frame %d bleeds into its neighbour", i);
					CHECK((pixel >> 24) == 255 && red >= green && green >= blue, "invalid spark color");
					lit++;
					if (blue > 150)
						white++;
					if (red > 64)
						glow++;
					if (i && previous[y][x])
						shared++;
					if (i && previous[y][x] != pixel)
						changed++;
				}
		CHECK(white && lit > 100 && lit < SHIELD_ARC_WIDTH * SHIELD_ARC_HEIGHT / 2,
			"frame %d missing core or halo", i);
		cores += white;
		for (y = 0; y < SHIELD_ARC_HEIGHT; y++)
			memcpy(previous[y], sheet[y], sizeof(previous[y]));
	}
	/* Across a cycle the bright cores occupy about 2.5% of the cell,
	   the brighter part of the glow about 9%. Leave room for tuning. */
	CHECK(cores > total / 60 && cores < total / 25, "white core coverage");
	CHECK(glow > total / 15 && glow < total / 8, "glow coverage");
	CHECK(shared > total / 12 && changed > total / 10, "arcs must move without jumping between frames");
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	CASE("arcs")
		check_arcs();
	else CASE("authored")
	{
		struct shader_transparent_plasma_definition p = {
			.shader.base.type = 10, .intensity_exponent_source = 2, .intensity_exponent = 1.f,
			.offset_exponent_source = 2, .offset_amount = .03f, .offset_exponent = 2.f,
			.perpendicular_alpha = 1.f, .perpendicular_color = {1.f, .545098f, .243137f},
			.parallel_alpha = 1.f, .parallel_color = {.0666667f, .0666667f, 1.f},
			.primary_noise_map_animation_period = 2.2f, .primary_noise_map_scale = 10.f,
			.primary_noise_map_animation_direction = {2.f, 0.f, -.3f},
			.secondary_noise_map_animation_period = 3.f, .secondary_noise_map_scale = 6.f,
			.secondary_noise_map_animation_direction = {0.f, 2.f, .5f},
			.primary_noise_map.index = 42, .secondary_noise_map.index = 42
		};
		check_stock(&p);
		p.intensity_exponent = .5f;
		CHECK(!shield_stock_plasma(&p), "custom intensity");
		p.intensity_exponent = 1.f;
		p.secondary_noise_map.index++;
		CHECK(!shield_stock_plasma(&p), "custom noise");
		p.secondary_noise_map.index--;
		p.parallel_color.green = .25f;
		CHECK(!shield_stock_plasma(&p), "custom color");
	}
	else CASE("batch")
	{
		real_matrix4x3 nodes[2] = {0};

		/* At tick 20 both hand arcs have expired for this object. */
		shield_arcs_draw(0xe1740000u, 2, nodes, 2, NULL, TRUE, 20.f / 30.f);
		CHECK(!begins && !ends, "expired arcs changed projection");
		shield_arcs_draw(0xe1740000u, 2, nodes, 2, NULL, TRUE, .1f);
		CHECK(begins == 1 && ends == 1 && offsets == 1, "one offset and projection per batch");
	}
	else CASE("recharge")
	{
		struct shield_recharge s = {0};
		CHECK(shield_recharge_fade(&s, 4, 0.f, .5f, TRUE) == 1.f, "recharging");
		CHECK(shield_recharge_fade(&s, 4, .1f, 1.f, FALSE) == 1.f, "starts retreat at full");
		CHECK(shield_recharge_fade(&s, 4, .35f, 1.f, FALSE) == .5f, "mid retreat");
		CHECK(!shield_recharge_fade(&s, 4, .61f, 1.f, FALSE), "retreat ended");
		shield_recharge_fade(&s, 4, 1.f, .5f, TRUE);
		CHECK(!shield_recharge_fade(&s, 5, 1.1f, 1.f, FALSE), "state carried to new unit");
		shield_recharge_fade(&s, 5, 2.f, .5f, TRUE);
		CHECK(!shield_recharge_fade(&s, 5, 0.f, 1.f, FALSE), "time moved backwards");
	}
	else
		return 2;
	return 0;
}
