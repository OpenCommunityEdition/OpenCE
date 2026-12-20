/*
CUSTOM_EDITION_LOAD.C

Record which transitions a refusal requests, without opening a window.
*/

#include "harness.h"
#include <wchar.h>

static char const *load_error;
static char dialog[128];
static int dedicated, ce, mcc, prompts, aborted, queued, loaded, credits, cleared, rejected;
#define csstrlen strlen
#define _strnicmp strncmp
#define error(...) ((void)0)
#define halo_server_mode() dedicated
struct server_entry { char level[64], rejected[80]; };
static struct
{
	int current_index, current_set, current_is_interposed, entry_applied, index, has_interposed;
	struct server_entry current, interposed;
	struct { int count; struct server_entry entries[2]; } rotation;
} server;
static int quitting;
#define server_log(...) (rejected++)
#define server_director_quit(...) (quitting++)
#define _stricmp strcmp
#define errors_clear() (cleared++)
#define network_game_abort() (aborted++)
#define main_goto_main_menu() (queued++)
#define main_menu_load() (loaded++)
#define game_end_credits_start() (credits++)
#define custom_edition_cache_tags_loaded() ce
#define mcc_main_map_completed() mcc

static void display_error_text_when_main_menu_loaded(wchar_t const *text)
{
	int i;

	prompts++;
	for (i = 0; i < sizeof(dialog); i++)
		if (!(dialog[i] = (char)text[i]))
			return;
	CHECK(FALSE, "unterminated prompt");
}

struct tag_block { long count; void *address, *definition; };
struct tag_schema_definition { int size; };
struct tag_schema_field { struct tag_schema_definition *definition; long maximum, flags; };
static struct { int custom_edition, local_placements; } tag_validate_globals;
#define region_contains(v, p, size) ((size) <= (v)->region_size)
#define claim(p, size) (1)
#define SHORT_MAX 32767
#define tag_validate_refuse(v, ...) ((v)->refused++)
struct hs_syntax_node { int type, source_offset, data, short_value; };
static struct hs_syntax_node node;
static struct scenario_object_name { int runtime_object_type; } named;
static struct { char *compiled_source, *error; char error_buffer[128]; int error_offset; } hs_compile_globals;
static short hs_object_type_masks[] = {1};
static char *hs_type_names[] = {"object"};
#define first_hs_object_name_type 0
#define hs_syntax_get(index) (&node)
#define scenario_object_name_index_from_string(s, name) 7
#define TAG_BLOCK_GET_ELEMENT(block, i, type) (&named)
#define csstrcmp strcmp
struct particle_system_type_state { short particle_creation_physics; };
struct particle_system_type { short initial_particle_creation_physics; struct tag_block type_states, physics_constants; };
static struct { struct custom_edition_jet *jets; } custom_edition_cache_globals;
struct tag_validation { int corrections, refused; unsigned long region_size; };
struct tag_reference { int index; };
struct bitmap_data { int type; };
struct bitmap_group { struct tag_block bitmaps; };
static struct bitmap_group textures;
#define _bitmap_type_cube_map 2
#define tag_validate_custom_edition(v) ce
#define tag_validate_tag_get(v, index, kind) (&textures)
#define tag_validate_correct(v, ...) ((v)->corrections++)

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	char const *map = "custom_maps\\alpha";
	struct particle_system_type_state state = {_particle_system_type_create_jet};
	struct particle_system_physics_constant original[] = {{4}, {2}, {1}};
	struct particle_system_type type = {0, {1, &state}, {2, original}};

	custom_edition_load_begin();
	CASE("solo")
	{
		CHECK(!custom_edition_load_refuse("original"), "refusal returned success");
		custom_edition_load_refuse("secondary");
		CHECK(!custom_edition_load_failed("mcc_maps\\alpha", FALSE) &&
			!custom_edition_load_failed("levels\\alpha", FALSE), "claimed another family");
		CHECK(custom_edition_load_failed(map, FALSE), "unhandled");
		CHECK(prompts == 1 && !strcmp(dialog, "CE alpha.map: original"), "wrong prompt %s", dialog);
		CHECK(cleared == 1 && queued == 1 && loaded == 1 && !aborted && !load_error, "solo cleanup");
		custom_edition_load_refuse("old");
		custom_edition_load_begin();
		custom_edition_load_failed(map, FALSE);
		CHECK(!strstr(dialog, "old") && strstr(dialog, "debug.txt"), "stale refusal");
	}
	CASE("network")
	{
		custom_edition_load_failed(map, TRUE);
		CHECK(prompts && aborted && queued && cleared && !loaded, "re-entered menu during receive");
	}
	CASE("server")
	{
		dedicated = 1;
		custom_edition_load_failed(map, TRUE);
		CHECK(rejected && aborted && !prompts && !loaded, "server tried to display a dialog");
	}
	CASE("resources")
	{
		int i;
		char const *files[] = {NULL, "bitmaps.map", "sounds.map", "loc.map"};

		for (i = 1; i < NUMBER_OF_RESOURCE_MAP_TYPES; i++)
		{
			custom_edition_cache_error(_cache_file_status_missing_resource_map, i);
			custom_edition_load_failed(map, FALSE);
			CHECK(strstr(dialog, files[i]), "missing resource name %s", dialog);
		}
	}
	CASE("statuses")
	{
		int i;

		for (i = 0; i < NUMBER_OF_CACHE_FILE_STATUSES; i++)
		{
			size_t length = strlen(cache_explanation(i, _resource_map_none));

			CHECK(length <= 80 && (length > 0) == (i != _cache_file_status_ok), "status %d", i);
		}
	}
	CASE("names")
	{
		custom_edition_load_failed("custom_maps\\a\tb\xff" "cdefghijklmnopqrstuvwxyz-1234567890", FALSE);
		CHECK(strstr(dialog, "a?b?cdefgh...4567890.map"), "label %s", dialog);
	}
	CASE("completion")
	{
		ce = 1;
		main_roll_credits();
		CHECK(queued && !credits && !loaded, "CE started credits");
		ce = 0;
		mcc = 1;
		main_roll_credits();
		CHECK(queued == 1 && !credits && !loaded, "MCC override lost");
		mcc = 0;
		main_roll_credits();
		CHECK(credits && loaded, "Xbox credits lost");
	}
	CASE("rotation")
	{
		server.current_set = server.entry_applied = 1;
		server.rotation.count = 2;
		server.index = 1;
		strcpy(server.current.level, map);
		server_director_map_refused(map, "reason");
		CHECK(!server.current_set && !server.entry_applied && !quitting, "abandoned rotation");
		CHECK(server_director_next() == &server.rotation.entries[1], "failed map retried");
		server.current_set = 1;
		server.current_index = 1;
		server_director_map_refused(map, "reason");
		CHECK(quitting && !server_director_next(), "empty rotation spun");
	}
	CASE("placements")
	{
		struct tag_schema_definition definition = {4};
		struct tag_schema_field field = {&definition, 128, FLAG(_tag_schema_local_placement_bit)};
		struct tag_validation validation = {0, 0, 624};
		struct tag_block block = {156, &definition};

		tag_validate_globals.custom_edition = TRUE;
		validate_block_extent(&validation, &block, &field);
		CHECK(block.count == 128 && !validation.refused, "network placement limit");
		tag_validate_globals.local_placements = TRUE;
		block.count = 156;
		validate_block_extent(&validation, &block, &field);
		CHECK(block.count == 156 && !validation.refused, "lost local placements");
		validation.region_size--;
		validate_block_extent(&validation, &block, &field);
		CHECK(validation.refused, "overran placement block");
	}
	CASE("orphan")
	{
		ce = 1;
		named.runtime_object_type = NONE;
		CHECK(hs_parse_object_name(0) && node.data == NONE, "shifted by a missing type");
		named.runtime_object_type = 0;
		CHECK(hs_parse_object_name(0) && node.short_value == 7, "lost valid name");
	}
	CASE("jet")
	{
		struct particle_system_physics_constant *copy;

		type.physics_constants.count = 1;
		CHECK(!custom_edition_particle_constants(&type), "invented jet spread");
		type.physics_constants.count = 2;
		CHECK(custom_edition_particle_constants(&type), "jet");
		copy = type.physics_constants.address;
		CHECK(type.physics_constants.count == 3 && copy != original && copy[0].k == 4 && copy[1].k == 2 &&
			!copy[2].k && original[2].k == 1, "overwrote adjacent data");
		free(custom_edition_cache_globals.jets);
	}
	CASE("explosion")
	{
		type.initial_particle_creation_physics = _particle_system_type_create_explosion;
		CHECK(!custom_edition_particle_constants(&type), "invented explosion intensity for mixed type");
		type.physics_constants.count = 3;
		CHECK(custom_edition_particle_constants(&type) && type.physics_constants.address == original, "complete");
	}
	CASE("reflection")
	{
		struct tag_validation validation = {0};
		struct tag_reference reflection = {12};
		struct bitmap_data bitmaps[] = {{0}, {_bitmap_type_cube_map}};

		textures.bitmaps.address = bitmaps;
		textures.bitmaps.count = 1;
		custom_edition_reflection_check(&validation, &reflection);
		CHECK(reflection.index == 12, "changed non-CE reflection");
		ce = 1;
		textures.bitmaps.count = 2;
		custom_edition_reflection_check(&validation, &reflection);
		CHECK(reflection.index == 12, "lost usable permutation");
		textures.bitmaps.count = 1;
		custom_edition_reflection_check(&validation, &reflection);
		CHECK(reflection.index == NONE && validation.corrections == 1, "no default");
	}
	return 0;
}
