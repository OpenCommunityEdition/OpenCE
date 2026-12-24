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
static struct network_game
{
	struct { char name[64]; } map;
	struct { int game_objects_loaded; } local_data;
} session_game;
static int menu_scene, queues_started;
static struct { int client_started, quickstart_local, abort_menu_requested; } bss_004566dc;
static struct network_game *global_network_game_client, *global_network_game_server;
#define server_game() global_network_game_server
#define network_game_client_get_game(client) (client)
#define network_game_server_get_game(server) (server)
#define csmemset memset
#define game_time_menu_scene() menu_scene
#define main_load_ui_scenario(precache) (loaded++)
#define main_menu_ensure_player_queues_exist() (queues_started++)
#define game_connection_set(connection) ((void)0)
#define network_game_client_dispose(client) (aborted++)
#define network_game_server_dispose(server) ((void)0)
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

static int sound_open, texture_open;
static char cache_file_loaded_name[64];
static struct cache_header { void *tag_instances; long tag_count, scenario_tag_index; } header;
static struct { struct cache_header *tag_header; struct { char name[64]; } header; int tags_loaded; } cache_file_globals;
static void *global_tag_instances;
static long global_tag_count;
#define tag_name_strip_path(name) (name)
#define csstrncpy strncpy
#define texture_cache_open() (texture_open++)
#define sound_cache_open() (sound_open++)
#define texture_cache_close() (texture_open--)
#define sound_cache_close() (sound_open--)
#define mcc_level_name(name) FALSE
#define mcc_cache_tags_load(...) NULL
#define mcc_pause_runtime_load() TRUE
#define scenario_tags_unload() abort()
#define custom_edition_structure_bsp_proc_set(proc) ((void)0)
#define custom_edition_cache_tags_load(...) (ce ? &header : NULL)
void menu_tags_loaded(char const *name) {}
void mods_tags_loaded(char const *name) {}
void hud_hires_tags_loaded(long index) {}
void program_cache_map_loaded(char const *name) {}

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
struct particle_system_type { short initial_particle_creation_physics; struct tag_block type_states, physics_constants; long flags; };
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

static long global_scenario_index, lookup_index;
static struct scenario { struct tag_block structure_bsp_references; } scenario, *global_scenario;
static long global_game_globals, unloaded;
#define check_memory_status(...) ((void)0)
#define scenario_definition_get(index) (&scenario)
#define tag_loaded(group, name) lookup_index
#define game_globals_definition_get(index) ((index) == NONE ? (abort(), 0) : (index))
#define scenario_switch_structure_bsp(index) TRUE
#define mcc_cache_tags_loaded() mcc
#define scenario_unload() (unloaded++)
#define GAME_GLOBALS_TAG 1
boolean tag_index_is_group(long index, long group) { return index == 5; }
boolean custom_edition_load_refuse(char const *reason);

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	char const *map = "custom_maps\\alpha";
	struct particle_system_type_state state = {_particle_system_type_create_jet};
	struct particle_system_physics_constant original[] = {{4}, {2}, {1}};
	struct particle_system_type type = {0, {1, &state}, {2, original}};

	custom_edition_load_begin();
	CASE("caches")
	{
		long instances[2] = {0};

		header.tag_instances = instances;
		header.tag_count = 2;
		CHECK(scenario_tags_load(map) == NONE && !texture_open && !sound_open, "leaked caches on refusal");
		CHECK(!global_tag_instances && !global_tag_count && !cache_file_globals.tags_loaded, "published refused tags");
		ce = 1;
		CHECK(scenario_tags_load(map) == 0 && texture_open == 1 && sound_open == 1, "closed live caches");
		CHECK(global_tag_instances == instances && global_tag_count == 2 && cache_file_globals.tags_loaded,
			"retry did not publish its tag table");
	}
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
	CASE("globals")
	{
		ce = 1;
		scenario.structure_bsp_references.count = 1;
		lookup_index = NONE;
		CHECK(!scenario_load(map) && unloaded == 1 && load_error, "accepted missing globals");
		lookup_index = 3;
		CHECK(!scenario_load(map) && unloaded == 2, "accepted empty globals");
		lookup_index = 5;
		CHECK(scenario_load(map) && unloaded == 2 && global_game_globals == 5, "lost valid globals");
	}
	CASE("network")
	{
		global_network_game_client = &session_game;
		custom_edition_load_failed(map, TRUE);
		CHECK(prompts && !aborted && queued && cleared && !loaded, "re-entered menu during receive");
		main_menu_load();
		CHECK(network_game_client_start_frame() && aborted && queued == 1, "second menu closed the dialog");
		CHECK(!queues_started, "started queues without a menu scene");
		session_game.local_data.game_objects_loaded = TRUE;
		global_network_game_client = &session_game;
		network_game_abort();
		CHECK(network_game_client_start_frame() && queued == 2, "lost ordinary disconnect");
		CHECK(loaded == 2 && !queues_started && !session_game.local_data.game_objects_loaded,
			"disconnect in a game should load the menu once");
	}
	CASE("lobby")
	{
		menu_scene = TRUE;
		global_network_game_client = &session_game;
		network_game_abort();
		CHECK(network_game_client_start_frame() && aborted && queued, "lost lobby disconnect");
		CHECK(queues_started == 1 && !loaded, "local tick resumed without the lobby's player queues");
	}
	CASE("server")
	{
		dedicated = 1;
		custom_edition_load_failed(map, TRUE);
		CHECK(rejected && bss_004566dc.client_started && !prompts && !loaded, "server tried to display a dialog");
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
		CHECK(queued == 2 && !credits && !loaded, "Xbox completion started credits or reloaded the menu");
	}
	CASE("rotation")
	{
		server.current_set = server.entry_applied = 1;
		server.rotation.count = 2;
		server.index = 1;
		strcpy(server.current.level, "custom_maps\\alpha_01234567");
		global_network_game_server = &session_game;
		strcpy(session_game.map.name, map);
		server_director_map_refused("custom_maps\\other", "reason");
		CHECK(server.current_set, "rejected unrelated map");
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
		type.flags = FLAG(_particle_system_type_disabled_bit);
		CHECK(custom_edition_particle_constants(&type) && type.physics_constants.count == 2, "refused disabled effect");
		type.flags = 0;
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
