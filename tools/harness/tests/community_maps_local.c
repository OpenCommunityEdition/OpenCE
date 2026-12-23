/*
COMMUNITY_MAPS_LOCAL.C

Opening Community Maps reads the same map headers as map selection.
Only normal map selection may ask map sharing to restore old names.
*/

#include "harness.h"

#define NUMBEROF(a) ((short)(sizeof(a) / sizeof((a)[0])))
#define CUSTOM_EDITION_FOLDER_SIZE 64
#define CUSTOM_EDITION_LEVEL_NAME_PREFIX "custom_maps\\"
#define CUSTOM_EDITION_MAPS_MAXIMUM 8
#define MAXIMUM_CUSTOM_EDITION_CAMPAIGNS 4
#define MAXIMUM_XBOX_LEVELS 16
#define MAXIMUM_FILENAME_LENGTH 128
#define MAXIMUM_MAP_NAME_LENGTH 51
#define MAXIMUM_DESCRIPTION_LENGTH 32
#define csstrlen(s) ((long)strlen(s))
#define csstrcasecmp strcmp
#define csstrcpy strcpy
#define csstrncpy strncpy
#define csmemset memset
#define csmemcpy memcpy
#define csprintf sprintf
#define error(...) ((void)0)

enum { _scenario_type_solo, _scenario_type_multiplayer, _scenario_type_main_menu };
struct cache_file_identity { short scenario_type, format; unsigned long file_size, checksum; };
enum { _cache_file_status_ok = 0, _cache_file_format_custom_edition_cache = 1 };
#define COMBINED_DECODED_OFFSET 0x30000000UL
struct custom_edition_file { struct cache_file_identity source; };
static struct cache_file_identity staged = { _scenario_type_multiplayer, _cache_file_format_custom_edition_cache,
	4000, 0xabcdef01 };
static short closed, refused;
#define custom_edition_file_open(file, path) ((file)->source = staged, TRUE)
#define custom_edition_file_close(file) (closed++)
#define cache_file_identify(source, result) (*(result) = *(source), refused)
struct custom_edition_folder_map { char *folder, *name; };
static struct custom_edition_folders
{
	short count;
	struct custom_edition_folder_map maps[2];
} folders = { 2, { { "Friday", "arena" }, { "Solo", "island" } } };
static short reads, queued;

static boolean custom_edition_cache_identify(char const *name, struct cache_file_identity *identity)
{
	reads++;
	identity->checksum = 0x123abc;
	identity->scenario_type = !strcmp(name, "island") ? _scenario_type_solo :
		!strcmp(name, "ui") ? _scenario_type_main_menu : _scenario_type_multiplayer;
	identity->file_size = !strcmp(name, "arena") ? 300 : 200;
	return strcmp(name, "unknown") != 0;
}

#define custom_edition_forge_sidecar(...) FALSE
#define halo_custom_edition_tag_cache() TRUE
#define custom_edition_install_present() TRUE
#define custom_edition_map_folders() (&folders)
#define display_name_make(...) ((void)0)
#define custom_edition_map_description_read(...) ((void)0)
#define map_share_map_found(folder, name) (queued++)
#define custom_edition_maps_look_again() ((void)0)
#define custom_edition_maps_forget() memset(&custom_edition_maps_globals, 0, sizeof(custom_edition_maps_globals))
#define custom_edition_maps_tell_versions_apart(...) ((void)0)
#define custom_edition_maps_stock_first() ((void)0)
#define custom_edition_map_get(i) (&custom_edition_maps_globals.maps[i])

static void custom_edition_maps_in_folder(char const *folder, boolean restore_names);

#include "under_test.inc"

static void custom_edition_maps_in_folder(char const *folder, boolean restore_names)
{
	if (!strcmp(folder, CUSTOM_EDITION_INSTALL_MAP_DIRECTORY))
		custom_edition_map_add(folder, "valley", "map", restore_names);
	else
	{
		custom_edition_map_add(folder, "loose", "map", restore_names);
		custom_edition_map_add(folder, "ui", "map", restore_names);
		custom_edition_map_add(folder, "unknown", "map", restore_names);
	}
}

int main(void)
{
	char folder[CUSTOM_EDITION_FOLDER_SIZE];
	unsigned long bytes;
	char const *version;
	boolean campaign;

	custom_edition_maps_browse();
	CHECK(reads == 6 && !queued, "repeated header reads or queued a rename");
	CHECK(custom_edition_maps_globals.map_count == 3 && custom_edition_maps_globals.campaign_count == 1, "types");
	CHECK(!custom_edition_maps_location(0, folder, &bytes, &version) && !strcmp(version, "00123ABC") && !strcmp(folder, "Friday") && bytes == 300, "folder");
	CHECK(!custom_edition_maps_location(1, folder, &bytes, &version) && !*folder && bytes == 200, "loose");
	CHECK(custom_edition_maps_location(2, folder, &bytes, &version) && !*folder, "install");
	custom_edition_maps_look_for(TRUE);
	CHECK(queued == 4, "lost normal map sharing maintenance");
	CHECK(custom_edition_download_valid("stage", 4000, 0xabcdef01, &campaign), "multiplayer");
	staged.scenario_type = _scenario_type_solo;
	CHECK(custom_edition_download_valid("stage", 4000, 0xabcdef01, &campaign) && campaign, "solo");
	custom_edition_maps_globals.campaign_count = MAXIMUM_CUSTOM_EDITION_CAMPAIGNS;
	CHECK(!custom_edition_maps_room(TRUE) && custom_edition_maps_room(FALSE), "campaign full");
	custom_edition_maps_globals.map_count = CUSTOM_EDITION_MAPS_MAXIMUM;
	CHECK(!custom_edition_maps_room(FALSE), "multiplayer full");
	CHECK(!custom_edition_download_valid("stage", 4001, 0xabcdef01, &campaign), "length");
	CHECK(!custom_edition_download_valid("stage", 4000, 0xabcdef02, &campaign), "version");
	refused = 1;
	CHECK(!custom_edition_download_valid("stage", 4000, 0xabcdef01, &campaign), "refused header");
	refused = 0;
	staged.format = 0;
	CHECK(!custom_edition_download_valid("stage", 4000, 0xabcdef01, &campaign), "non-CE");
	staged.format = _cache_file_format_custom_edition_cache;
	staged.scenario_type = _scenario_type_main_menu;
	CHECK(!custom_edition_download_valid("stage", 4000, 0xabcdef01, &campaign) && closed == 7, "UI or leaked handle");
	return 0;
}
