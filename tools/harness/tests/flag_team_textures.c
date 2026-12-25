/*
FLAG_TEAM_TEXTURES.C

The two flag objects share their definition and shader. Only the base
texture can change, including when the draw is queued for camouflage.
*/

#include "harness.h"

enum { _object_type_weapon = 2, _team_red = 0, _team_blue = 1, _bitmap_type_2d = 0 };
struct _object_datum { short type, owner_team_index, forced_shader_permutation_index; };
static struct { int game_engine_index; } variant;
static int running = 1;
#define game_engine_running() running
#define game_engine_get_variant() (&variant)
#define get_flag_definition_index() 42

struct bitmap_data { short type, width, height; };
struct bitmap_group { struct { long count; } bitmaps; };
struct mod_bitmap
{
	long tag_index, file;
	struct bitmap_group group;
	struct bitmap_data *bitmaps;
	boolean flag_team_permutations;
};
struct mod_bitmap_override { struct mod_bitmap *bitmap; };
static struct { int flag_team_permutations; } mods[2];
static struct { int mod; } files[2];
static struct { long file_count; typeof(mods[0]) *mods; typeof(files[0]) *files; } port_mods = { 2, mods, files };
static struct mod_bitmap_override overrides[2];
static struct { long override_count; struct mod_bitmap_override *overrides; } mod_bitmaps_globals = { 2, overrides };

/* (no Forge Monitor: port/linux/game/forge_hooks.c) */
static int forge_monitor_hides_player_view(void) { return 0; }
#include "under_test.inc"

static unsigned long geometry(unsigned long flags)
{
	struct { unsigned long geometry_flags; } model_parameters = {0};

#include "transfer.inc"
	return model_parameters.geometry_flags;
}

static void check_draws(unsigned long flags, short expected)
{
	enum { _rasterizer_geometry_first_person_bit = 7 };
	struct { unsigned long geometry_flags; short shader_permutation_index; } parameters = {flags, 0};
	typeof(parameters) *local_parameters = &parameters, *group = &parameters;
	struct maps { struct { long index; } base_map, detail_map, multipurpose_map, reflection_cube_map; };
	struct { struct maps model; } part = {0}, *shader_model = &part;
	short bitmap_index = 0, shader_permutation_index = 0, stage[4] = {-1,-1,-1,-1};

#define rasterizer_set_texture(s,t,u,tag,p) stage[s] = (p)
#include "model.inc"
	CHECK(stage[0] == expected && !stage[1] && !stage[2] && !stage[3], "base and other stages");
	{
		struct maps *model = &part.model;

		stage[0] = -1;
#include "shadow.inc"
		CHECK(stage[0] == expected, "shadow");
	}
	{
		typeof(part) *model = &part;

		stage[0] = -1;
#include "camo.inc"
		CHECK(stage[0] == expected, "full camouflage");
	}
#include "partial.inc"
	CHECK(parameters.geometry_flags == flags, "partial camouflage");
}

int main(int argc, char **argv)
{
	struct _object_datum red = { _object_type_weapon, _team_red, 0 }, blue = { _object_type_weapon, _team_blue, 0 };
	struct bitmap_data images[3] = { {0,64,64}, {0,64,64}, {0,64,64} };
	struct bitmap_group original = { {1} };
	struct mod_bitmap base = { 0, 0, { {3} }, images, FALSE };
	unsigned long r, b;
	char const *case_name = argv[1];

	variant.game_engine_index = game_engine_ctf;
	files[1].mod = 1;
	mods[0].flag_team_permutations = TRUE;
	overrides[0].bitmap = &base;
	base.flag_team_permutations = bitmap_has_flag_team_layout(&base, &original);
	r = geometry(model_flag_team_flags(42, &red));
	b = geometry(model_flag_team_flags(42, &blue));

	CASE("flags")
	{
		CHECK(model_base_map_permutation(r, 0, 0) == 1 && model_base_map_permutation(b, 0, 0) == 2, "shared bitmap");
		red.owner_team_index = _team_blue;
		CHECK(geometry(model_flag_team_flags(42, &red)) == b, "single flag changed sides");
		red.owner_team_index = NONE;
		CHECK(!model_flag_team_flags(42, &red), "unowned flag");
	}
	CASE("objects")
	{
		CHECK(!model_flag_team_flags(99, &red), "other weapon");
		red.type = 0;
		CHECK(!model_flag_team_flags(42, &red), "not a weapon");
		red.type = _object_type_weapon;
		running = 0;
		CHECK(!model_flag_team_flags(42, &blue), "no active game");
		running = 1;
		variant.game_engine_index = game_engine_oddball;
		CHECK(!model_flag_team_flags(42, &red) && !model_flag_team_flags(42, &blue), "ball numbers are not teams");
		variant.game_engine_index = game_engine_slayer;
		CHECK(!model_flag_team_flags(42, &blue), "skull");
	}
	CASE("priority")
	{
		CHECK(base.flag_team_permutations, "opted in");
		base.file = 1;
		CHECK(!bitmap_has_flag_team_layout(&base, &original), "another mod wins");
		mods[1].flag_team_permutations = TRUE;
		CHECK(bitmap_has_flag_team_layout(&base, &original), "manifest changed");
		overrides[0].bitmap = NULL;
		CHECK(!model_base_map_permutation(r, 0, 0), "map restored");
	}
	CASE("layout")
	{
		original.bitmaps.count = 3;
		CHECK(!bitmap_has_flag_team_layout(&base, &original), "map already uses permutations");
		original.bitmaps.count = 1;
		base.group.bitmaps.count = 4;
		CHECK(!bitmap_has_flag_team_layout(&base, &original), "four images");
		base.group.bitmaps.count = 2;
		CHECK(!bitmap_has_flag_team_layout(&base, &original), "missing blue");
		base.group.bitmaps.count = 3;
		images[2].type = 1;
		CHECK(!bitmap_has_flag_team_layout(&base, &original), "volume texture");
		images[2].type = 0;
		images[1].height++;
		CHECK(!bitmap_has_flag_team_layout(&base, &original), "different sizes");
	}
	CASE("bindings")
	{
		enum { _render_model_first_person_bit = 3 };
		struct { long definition_index; struct _object_datum object; } held = {42, blue}, *weapon = &held;
		unsigned long weapon_flags =
#include "weapon.inc"
			;
		unsigned long hand_flags =
#include "hands.inc"
			;

		CHECK(geometry(weapon_flags) == b && !geometry(hand_flags), "first-person flag only");
		CHECK(!model_base_map_permutation(b, 1, 0), "other part");
		CHECK(model_base_map_permutation(b, 0, 1) == 1, "shader's own permutation");
		blue.forced_shader_permutation_index = 1;
		CHECK(!model_flag_team_flags(42, &blue), "object's own permutation");
		check_draws(r, 1);
		check_draws(b, 2);
	}
	return 0;
}
