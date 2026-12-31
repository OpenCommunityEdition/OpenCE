/*
FORGE_SIDECAR.C (test)

Tests custom_edition_map_format_forge_summary from port/linux/game/custom_edition_maps.c
against synthetic `.txt` Forge sidecar files in a temporary directory.
*/

#include "harness.h"

#include <stdint.h>

#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

#define MAXIMUM_FILENAME_LENGTH 256
#define DESCRIPTION_EXTENSION ".txt"
#define csprintf sprintf
#define csstrcpy(dst, src) strcpy((dst), (src))
#define csmemcpy memcpy

static int map_share_name_hashed(char const *name)
{
	(void)name;
	return 0;
}

static size_t map_share_name_base_length(char const *name)
{
	return strlen(name);
}

#ifdef _WIN32
#include <direct.h>
#define harness_mkdir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define harness_mkdir(p) mkdir((p), 0755)
#endif

static char s_harness_root[256];
static int s_install_present;

static FILE *sidecar_test_fopen(char const *xbox_path, char const *mode)
{
	size_t i = 0;
	char normalized[256], path[512];

	int installed = !strncmp(xbox_path, "h:\\", 3);
	if (!installed && strncmp(xbox_path, "d:\\", 3))
		return NULL;
	xbox_path += 3;

	while (xbox_path[i] && i + 1u < sizeof(normalized))
	{
#ifdef _WIN32
		normalized[i] = xbox_path[i];
#else
		normalized[i] = (xbox_path[i] == '\\') ? '/' : xbox_path[i];
#endif
		i++;
	}
	normalized[i] = '\0';
	snprintf(path, sizeof(path), "%s%s%s", s_harness_root, installed ? "installed/" : "", normalized);
	return fopen(path, mode);
}

#include "under_test.inc"
#include "sidecar_types.inc"
#define FORGE_SIDECAR_MAX_SPAWNS 256
#define FORGE_SIDECAR_MAX_FLAGS 128
static struct forge_sidecar_spawn s_spawns[FORGE_SIDECAR_MAX_SPAWNS];
static struct forge_sidecar_netgame_flag s_flags[FORGE_SIDECAR_MAX_FLAGS];
static int s_spawn_count, s_flag_count;
#define CUSTOM_EDITION_MAP_DIRECTORY "d:\\custom_maps\\"
#define CUSTOM_EDITION_INSTALL_MAP_DIRECTORY "h:\\maps\\"
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define custom_edition_install_present() s_install_present
#define custom_edition_level_name(name) (!strncmp(name, "custom_maps\\", 12))
static char const *grouped_path;
static boolean custom_edition_map_file_named(char const *leaf, char *path)
{
	if (!grouped_path)
		return FALSE;
	strcpy(path, grouped_path);
	return TRUE;
}
#define fopen sidecar_test_fopen
#include "sidecar_under_test.inc"
#undef fopen

static void write_temp_txt(char const *path, char const *content)
{
	FILE *f = fopen(path, "wb");
	CHECK(f != NULL, "failed to create temporary sidecar file");
	fwrite(content, 1, strlen(content), f);
	fclose(f);
}

static void build_tmp_prefix(char *dir_out, size_t dir_sz, char *full_out, size_t full_sz, char const *leaf)
{
#ifdef _WIN32
	char const *tmp = getenv("TEMP");
	if (!tmp || !tmp[0]) tmp = ".";
	snprintf(dir_out, dir_sz, "%s\\", tmp);
#else
	snprintf(dir_out, dir_sz, "/tmp/");
#endif
	snprintf(full_out, full_sz, "%s%s.txt", dir_out, leaf);
}

#define VALID_INDEX(i, n) ((unsigned)(i) < (unsigned)(n))
#define TAG_BLOCK_GET_ELEMENT(b, i, t) (&((t *)(b)->address)[i])
enum { _team_red, _team_blue };
enum { game_engine_ctf = 1, game_engine_race = 5, _netgame_flag_ctf_flag = 0 };
enum { _game_connection_local, _game_connection_network_client, _game_connection_network_server };
struct tag_block { int count; void *address; };
struct scenario { struct tag_block players, netgame_flags, netgame_equipment; };
struct player_starting_location { real_point3d position; float facing; short team_index, game_types[4]; };
struct scenario_netgame_flag { real_point3d position; float facing; short team_index, type; };
struct scenario_netgame_equipment { real_point3d position; float facing; };
static struct scenario scenario;
static struct tag_block s_original_spawns, s_original_flags, s_original_equipment;
static struct scenario_netgame_equipment *s_round_equipment;
static char s_selected_base[256], s_selected_sidecar_leaf[128], *s_round_text;
static int s_prespawn_active, s_prespawn_clear_stock, s_parsed_def_count;
static struct forge_default_object_edit s_parsed_defs[FORGE_MAX_DEFAULT_OBJECT_EDITS];
static int connection, server, split, selected_level, errors;
static struct { int game_engine_index; } variant = { game_engine_ctf };
static char const *const maps[] = { "levels\\test\\arena", "custom_maps\\arena", "custom_maps\\variant" };
#define game_connection() connection
#define global_network_game_server_get() server
#define network_game_is_splitscreen_local() split
#define global_scenario_try_and_get() (&scenario)
#define game_engine_has_teams() TRUE
#define game_engine_running() TRUE
#define game_engine_get_variant() (&variant)
#define custom_edition_maps_level_display_index(i) ((i) ? 0x4000 + (i) : 0)
#define custom_edition_maps_level_name(i) ((i) ? maps[(i) - 0x4000] : NULL)
#define custom_edition_maps_sidecar_only(i) ((i) == 0x4002)
#define mcc_level_name(s) (!_strnicmp(s, "mcc_maps\\", 9))
#define mcc_maps_find(s) (!_stricmp(s, "mcc_maps\\arena") ? 7 : NONE)
#define mcc_maps_level_name(i) ((i) == 7 ? "mcc_maps\\arena" : NULL)
#define ui_widget_port_mcc_multiplayer_map_choose(name) (selected_level = 7, TRUE)
#define ui_widget_port_multiplayer_maps(names, last) (*(names) = maps, 3)
#define ui_widget_port_multiplayer_map_choose(i) (selected_level = (i), TRUE)
#define display_error_text_deferred(text, player) (++errors)
static void reset_sidecar_runtime(void)
{
	s_spawn_count = s_flag_count = s_prespawn_active = s_prespawn_clear_stock = s_parsed_def_count = 0;
}

/* Browser listing names are independent of the wire version and game kind. */
#define P2P_LISTING_NAME_SIZE 31
struct p2p_listing { int network_version, kind; char name[32], gametype[32]; int master; };
static void text_to_wide(char const *s, wchar_t *out, size_t cap) { mbstowcs(out, s, cap); }
static int player_name_clean(wchar_t *s, size_t cap) { return !!*s; }
static struct forge_sidecar_tag_instance tags[2];
static void *cache_files_tag_instances(long *count) { *count = NUMBEROF(tags); return tags; }
static unsigned long tag_get_group_tag(long index) { return tags[index].group_tag; }
static char const *tag_get_name(long index) { return tags[index].name; }

enum { _particle_system_active_bit = 0 };
struct particle_system_datum { int flags; long object_index; };
static struct particle_system_datum particles;
#define particle_system_get(index) (&particles)
#define SET_FLAG(flags, bit, value) ((flags) = ((flags) & ~(1 << (bit))) | ((!!(value)) << (bit)))
static int forge_runtime_owns_sidecar(void) { return 0; }
static int forge_runtime_uses_team_starts(void) { return 0; }
static void forge_prespawn_load_for_map(char const *map_name) { (void)map_name; }
static int forge_should_skip_scenario_object(void const *so, void const *pal) { (void)so; (void)pal; return 0; }
static int forge_prespawn_should_skip_netgame_equipment_index(long idx) { (void)idx; return 0; }
#include "round.inc"

static void check_round(void)
{
	struct scenario_netgame_flag flags[2] = {0};
	struct player_starting_location original = {0}, *starts;
	struct p2p_listing games[] = {{44, 0, "Ordinary", "Forge", 1}, {44, 0xc6, "Editor", "", 0},
		{0x4635, 0, "Old", "", 0}, {0x4636, 0, "New", "", 0}};
	char dir[256], path[512], folder[512];
	struct scenario_netgame_equipment stock_items[2] = {{{10, 20, 1}, 0}, {{10, 20, 1}, 0}};
	char const *variant_text = "Base Map: mcc_maps/arena\n[ForgeState]\n"
		"SPAWN|4|0|0|0|-1|3\nSPAWN|8|0|0|0|1|31\n"
		"NETGAME_FLAG|12|0|0|0|0|0\n"
		"DEFAULT_EDIT|1935893870|1|10|20|1|10|20|1|0|0|0|rock\n"
		"DEFAULT_EDIT|2003132784|1|10|20|1|10|20|1|0|0|0|pickup\n"
		"DEFAULT_INDEX|1|2|1\n"
		"DEFAULT_EDIT|2003132784|0|10|20|1|40|50|1|0|0|0|pickup\n"
		"DEFAULT_INDEX|2|2|0\n";
	build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_round");
	snprintf(s_harness_root, sizeof(s_harness_root), "%sforge_round/", dir);
	harness_mkdir(s_harness_root);
	snprintf(folder, sizeof(folder), "%scustom_maps/", s_harness_root);
	harness_mkdir(folder);
	snprintf(path, sizeof(path), "%svariant.txt", folder);
	write_temp_txt(path, variant_text);
	CHECK(forge_sidecar_choose_multiplayer_map(2) && selected_level == 7, "namespaced MCC base lost to same-leaf map");
	flags[1].team_index = 1;
	flags[1].position.x = 20;
	scenario.netgame_flags.count = 2;
	scenario.netgame_flags.address = flags;
	scenario.players.count = 1;
	scenario.players.address = &original;
	scenario.netgame_equipment.address = stock_items;
	scenario.netgame_equipment.count = 2;
	server = split = 1;
	connection = _game_connection_network_server;
	forge_sidecar_prepare_map("mcc_maps\\arena");
	starts = scenario.players.address;
	CHECK(scenario.players.count == 3 && starts[0].team_index == 0 && starts[1].team_index == 1 &&
		starts[0].game_types[0] == 1 && starts[0].game_types[1] == 2 &&
		starts[2].game_types[0] == 12 && starts[2].team_index == 1, "team or gametype lost");
	CHECK(scenario.netgame_flags.count == 2 &&
		TAG_BLOCK_GET_ELEMENT(&scenario.netgame_flags, 0, struct scenario_netgame_flag)->position.x == 12 &&
		TAG_BLOCK_GET_ELEMENT(&scenario.netgame_flags, 1, struct scenario_netgame_flag)->position.x == 20,
		"CTF must see the authored base and retain the other team as soon as the round starts");
	CHECK(!forge_sidecar_should_skip_netgame_equipment_spawn(0), "scenery suppressed nearby equipment");
	CHECK(forge_sidecar_should_skip_netgame_equipment_spawn(1), "deleted equipment still spawned");
	CHECK(((struct scenario_netgame_equipment *)scenario.netgame_equipment.address)[0].position.x == 40 &&
		stock_items[0].position.x == 10, "a moved pickup must spawn at its new position without altering the map");
	forge_sidecar_dispose_map();
	CHECK(scenario.players.address == &original && scenario.netgame_flags.address == flags, "stock blocks lost");
	forge_sidecar_prepare_map("mcc_maps\\arena");
	CHECK(scenario.players.count == 3, "local round restart forgot the variant");
	forge_sidecar_dispose_map();
	split = 0;
	CHECK(!forge_sidecar_choose_multiplayer_map(2), "online host selected a local variant");
	forge_sidecar_prepare_map("custom_maps\\variant");
	CHECK(!s_prespawn_active && scenario.players.address == &original, "online host auto-applied a sidecar");
	connection = _game_connection_network_client;
	CHECK(!forge_sidecar_local(), "network client allowed through");
	server = 0;
	connection = _game_connection_local;
	write_temp_txt(path, "Base Map: mcc_maps/missing\n[ForgeState]\n");
	CHECK(!forge_sidecar_choose_multiplayer_map(2), "missing MCC base accepted");
	CHECK(find_mp_level_index(maps, 3, "arena") == 0 &&
		find_mp_level_index(maps, 3, "custom_maps\\arena") == 1 &&
		find_mp_level_index(maps, 3, "custom_maps\\variant") == NONE, "base map identity");
	CHECK(lobby_browser_valid_games(games, 4, _master_listings_both) == 1 && !strcmp(games[0].name, "Ordinary"), "browser identity");
	CHECK(lobby_browser_valid_games(games, 1, _master_listings_masters) == 1, "master listing");
	CHECK(!lobby_browser_valid_games(games, 1, _master_listings_brokers), "no broker listing");
	games[0].master = 0;
	CHECK(!lobby_browser_valid_games(games, 1, _master_listings_masters), "no master listing");
	CHECK(lobby_browser_valid_games(games, 1, _master_listings_brokers) == 1, "broker listing");
	remove(path);
}

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	char dir[256], path[256], summary[512];

	CASE("basic")
	{
		build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_test_basic");
		write_temp_txt(path,
			"[OpenCE Forge Map]\r\n"
			"Map Name: forge_test_basic\r\n"
			"Base Map: bloodgulch\r\n"
			"Objects Placed: 4\r\n");
		CHECK(custom_edition_map_format_forge_summary(dir, "forge_test_basic", summary, sizeof(summary)),
			"header-only Forge sidecar should parse");
		remove(path);
		CHECK(strstr(summary, "Forge (Base: bloodgulch)") != NULL, "summary should name base map");
		CHECK(strstr(summary, "Objects Placed: 4") != NULL, "header object count should be preserved");
		CHECK(strstr(summary, "Modes: All Modes") != NULL, "default multiplayer map supports All Modes");
	}
	else CASE("modes")
	{
		build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_test_modes");
		write_temp_txt(path,
			"[OpenCE Forge Map]\r\n"
			"Base Map: levels\\test\\sidewinder\\sidewinder\r\n"
			"[ForgeState]\r\n"
			"OBJECT|1935893870|3|0|0|0|0|0|0|0|0|scenery\\rock\\rock\r\n"
			"OBJECT_GAMETYPE|1\r\n"
			"REPLACE_NETGAME_FLAGS|1\r\n"
			"NETGAME_FLAG|0|0|0|0|0|0\r\n"
			"NETGAME_FLAG|1|0|0|0|0|1\r\n"
			"NETGAME_FLAG|2|0|0|0|8|0\r\n");
		CHECK(custom_edition_map_format_forge_summary(dir, "forge_test_modes", summary, sizeof(summary)),
			"ForgeState sidecar should parse");
		remove(path);
		CHECK(strstr(summary, "Base: sidewinder") != NULL, "directory prefix stripped from Base Map");
		CHECK(strstr(summary, "Objects Placed: 1") != NULL, "counted OBJECT| line");
		CHECK(strstr(summary, "Slayer, CTF, KOTH") != NULL && strstr(summary, "Oddball") == NULL,
			"detected Slayer + CTF + KOTH only");
	}
	else CASE("sp_default")
	{
		build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_test_sp");
		write_temp_txt(path,
			"[OpenCE Forge Map]\r\n"
			"Base Map: a10\r\n"
			"[ForgeState]\r\n");
		CHECK(custom_edition_map_format_forge_summary(dir, "forge_test_sp", summary, sizeof(summary)),
			"single-player base map sidecar should parse");
		remove(path);
		CHECK(strstr(summary, "Modes: Slayer") != NULL && strstr(summary, "CTF") == NULL,
			"single-player base map defaults to Slayer unless objective flags exist");
	}
	else CASE("invalid")
	{
		build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_test_invalid");
		write_temp_txt(path, "Just a plain text file without Forge headers.\r\n");
		CHECK(!custom_edition_map_format_forge_summary(dir, "forge_test_invalid", summary, sizeof(summary)),
			"non-Forge text file must be rejected");
		remove(path);
	}
	else CASE("leaf_validation")
	{
		CHECK(forge_validate_map_leaf("bloodgulch_arena"), "normal leaf should pass");
		CHECK(forge_validate_map_leaf("my-map_2.1"), "leaf with dots in middle should pass");
		CHECK(!forge_validate_map_leaf(NULL), "NULL leaf must fail");
		CHECK(!forge_validate_map_leaf(""), "empty leaf must fail");
		CHECK(!forge_validate_map_leaf(" bad"), "leading space must fail");
		CHECK(!forge_validate_map_leaf("bad "), "trailing space must fail");
		CHECK(!forge_validate_map_leaf(".bad"), "leading dot must fail");
		CHECK(!forge_validate_map_leaf("bad."), "trailing dot must fail");
		CHECK(!forge_validate_map_leaf("../evil"), "path traversal must fail");
		CHECK(!forge_validate_map_leaf("a/b"), "forward slash must fail");
		CHECK(!forge_validate_map_leaf("a\\b"), "backslash must fail");
		CHECK(!forge_validate_map_leaf("C:bad"), "colon must fail");
		CHECK(!forge_validate_map_leaf("CON"), "CON must fail");
		CHECK(!forge_validate_map_leaf("nul"), "nul must fail");
		CHECK(!forge_validate_map_leaf("COM1"), "COM1 must fail");
		CHECK(!forge_validate_map_leaf("LPT9"), "LPT9 must fail");
		CHECK(!forge_validate_map_leaf("con.txt"), "con.txt must fail");
	}
	else CASE("finite_and_clamp")
	{
		uint32_t grp = 0;
		float x, y, z, yaw, pitch, roll;
		int team = 0;
		char tpath[256];
		struct forge_default_object_edit def_ed;
		struct forge_sidecar_spawn sp;
		struct forge_sidecar_netgame_flag nf;

		CHECK(forge_sidecar_parse_object_line(
				"OBJECT|1935893870|0|0|10.5|-20.0|3.25|1.0|0.0|0.0|99|scenery\\rock\\rock",
				&grp, &x, &y, &z, &yaw, &pitch, &roll, &team, tpath, sizeof(tpath)),
			"valid OBJECT line must parse");
		CHECK(team == 15, "team must clamp to <= 15");

		CHECK(!forge_sidecar_parse_object_line(
				"OBJECT|1935893870|0|0|nan|0|0|0|0|0|0|scenery\\rock\\rock",
				&grp, &x, &y, &z, &yaw, &pitch, &roll, &team, tpath, sizeof(tpath)),
			"NaN coord in OBJECT must be rejected");
		CHECK(!forge_sidecar_parse_object_line(
				"OBJECT|1935893870|0|0|60000.0|0|0|0|0|0|0|scenery\\rock\\rock",
				&grp, &x, &y, &z, &yaw, &pitch, &roll, &team, tpath, sizeof(tpath)),
			"out-of-range coord in OBJECT must be rejected");
		CHECK(!forge_sidecar_parse_object_line(
				"OBJECT|1935893870|0|0|0|0|0|inf|0|0|0|scenery\\rock\\rock",
				&grp, &x, &y, &z, &yaw, &pitch, &roll, &team, tpath, sizeof(tpath)),
			"Inf angle in OBJECT must be rejected");

		CHECK(!forge_sidecar_parse_default_edit_line(
				"DEFAULT_EDIT|1935893870|0|0|0|0|-60000.0|0|0|0|0|0|scenery\\rock\\rock",
				&def_ed),
			"out-of-range DEFAULT_EDIT must be rejected");
		CHECK(!forge_sidecar_parse_spawn_line(
				"SPAWN|0|nan|0|0|0|0", &sp),
			"NaN SPAWN must be rejected");
		CHECK(!forge_sidecar_parse_flag_line(
				"NETGAME_FLAG|0|0|90000.0|0|0|0", &nf),
			"out-of-range NETGAME_FLAG must be rejected");
		CHECK(forge_sidecar_parse_flag_line(
				"NETGAME_FLAG|1.0|2.0|3.0|0.5|99|40", &nf),
			"valid NETGAME_FLAG with extreme enums must clamp safely");
		CHECK(nf.type == 12 && nf.team_designator == 15, "flag type and team must clamp");
	}
	else CASE("checksum_and_prev")
	{
		static char const body_lf[] = "[ForgeState]\nEND\n";
		static char const body_crlf[] = "[ForgeState]\r\nEND\r\n";
		uint32_t crc_lf = forge_crc32_skip_cr(body_lf, strlen(body_lf));
		uint32_t crc_crlf = forge_crc32_skip_cr(body_crlf, strlen(body_crlf));
		char valid_v2[256], bad_v2[256];
		static char const legacy_v1[] = "[OpenCEForge]\nBaseMap=bloodgulch\n\n[ForgeState]\nEND\n";
		char sub_cm[320], primary_p[360], prev_p[360];
		size_t out_sz = 0;
		int used_prev = 0;
		char *loaded = NULL;

		CHECK(crc_lf == crc_crlf && crc_lf != 0u, "CRC32 must be CRLF-invariant and non-zero");
		snprintf(valid_v2, sizeof(valid_v2),
			"[OpenCEForge]\nFormatVersion=2\nChecksum=%08x\n\n%s",
			(unsigned)crc_lf, body_lf);
		snprintf(bad_v2, sizeof(bad_v2),
			"[OpenCEForge]\nFormatVersion=2\nChecksum=%08x\n\n[ForgeState]\nTAMPERED\nEND\n",
			(unsigned)crc_lf);
		CHECK(forge_sidecar_verify_checksum(valid_v2, strlen(valid_v2)), "matching v2 checksum must pass");
		CHECK(!forge_sidecar_verify_checksum(bad_v2, strlen(bad_v2)), "tampered v2 body must fail checksum");
		CHECK(forge_sidecar_verify_checksum(legacy_v1, strlen(legacy_v1)), "legacy v1 without Checksum= must pass");

		build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_prev_root");
		snprintf(s_harness_root, sizeof(s_harness_root), "%sforge_prev_test/", dir);
		harness_mkdir(s_harness_root);
		snprintf(sub_cm, sizeof(sub_cm), "%scustom_maps/", s_harness_root);
		harness_mkdir(sub_cm);
		snprintf(primary_p, sizeof(primary_p), "%sarena_prev.txt", sub_cm);
		snprintf(prev_p, sizeof(prev_p), "%sarena_prev.txt.prev", sub_cm);

		write_temp_txt(primary_p, bad_v2);
		write_temp_txt(prev_p, valid_v2);
		loaded = load_verified_sidecar_for_leaf("arena_prev", TRUE, &out_sz, &used_prev);
		CHECK(loaded != NULL && used_prev == 1, "corrupt primary must fall back to valid .prev");
		free(loaded);

		write_temp_txt(prev_p, bad_v2);
		loaded = load_verified_sidecar_for_leaf("arena_prev", TRUE, &out_sz, &used_prev);
		CHECK(loaded == NULL, "both corrupt primary and corrupt .prev must reject cleanly");
		remove(primary_p);
		remove(prev_p);
	}
	else CASE("installed_sidecar")
	{
		char folder[512], install_map[560], stock_map[560];
		char *text;
		build_tmp_prefix(dir, sizeof(dir), path, sizeof(path), "forge_install");
		snprintf(s_harness_root, sizeof(s_harness_root), "%sforge_install/", dir);
		harness_mkdir(s_harness_root);
		snprintf(folder, sizeof(folder), "%sinstalled", s_harness_root);
		harness_mkdir(folder);
		snprintf(folder, sizeof(folder), "%sinstalled/maps", s_harness_root);
		harness_mkdir(folder);
		snprintf(install_map, sizeof(install_map), "%s/shared.txt", folder);
		snprintf(folder, sizeof(folder), "%smaps", s_harness_root);
		harness_mkdir(folder);
		snprintf(stock_map, sizeof(stock_map), "%s/shared.txt", folder);
		write_temp_txt(install_map, "[ForgeState]\ninstalled\n");
		write_temp_txt(stock_map, "[ForgeState]\nstock\n");
		s_install_present = 1;
		text = load_verified_sidecar_for_leaf("shared", TRUE, NULL, NULL);
		CHECK(text && strstr(text, "installed"), "the installed sidecar shown in the catalog must win");
		free(text);
		s_install_present = 0;
		text = load_verified_sidecar_for_leaf("shared", TRUE, NULL, NULL);
		CHECK(text && strstr(text, "stock"), "stock sidecar missing without a CE install");
		free(text);
		snprintf(folder, sizeof(folder), "%scustom_maps", s_harness_root);
		harness_mkdir(folder);
		snprintf(folder, sizeof(folder), "%scustom_maps/Pack", s_harness_root);
		harness_mkdir(folder);
		snprintf(path, sizeof(path), "%s/shared.txt", folder);
		grouped_path = "d:\\custom_maps\\Pack\\shared.map";
		CHECK(!load_verified_sidecar_for_leaf("shared", TRUE, NULL, NULL), "borrowed an unrelated sidecar");
		write_temp_txt(path, "[ForgeState]\ngrouped\n");
		text = load_verified_sidecar_for_leaf("shared", TRUE, NULL, NULL);
		CHECK(text && strstr(text, "grouped"), "grouped map did not find its own sidecar");
		free(text);
		remove(path);
		remove(install_map);
		remove(stock_map);
	}
	else CASE("tag_identity")
	{
		char const *path = "objects\\\\shared";
		tags[0].group_tag = 'scen';
		tags[0].name = path;
		tags[0].tag_index = 0;
		tags[0].base_address = &tags[0];
		CHECK(resolve_active_map_object_tag('weap', path) == NONE, "scenery substituted for a missing weapon");
		CHECK(!forge_edit_matches_tag(0, 'weap', path), "weapon edit accepted a scenery definition");
		tags[1] = tags[0];
		tags[1].group_tag = 'weap';
		tags[1].tag_index = 1;
		CHECK(resolve_active_map_object_tag('weap', path) == 1 && forge_edit_matches_tag(1, 'weap', path),
			"same-path scenery hid a loaded weapon");
		tags[1].name = NULL;
		CHECK(resolve_active_map_object_tag('weap', path) == NONE, "unnamed tag accepted");
	}
	else CASE("orphan_particles")
	{
		particles.flags = 3;
		particles.object_index = 12;
		particle_system_orphan(0);
		CHECK(particles.flags == 2 && particles.object_index == NONE, "orphan kept emitting or retained its owner");
	}
	else CASE("local_round")
		check_round();
	else CASE("prespawn_index_and_clear")
	{
		static struct forge_default_object_edit defs[8];
		int clear_stock = 0, def_count = 0;
		static char const txt[] =
			"[OpenCEForge]\n"
			"FormatVersion=2\n"
			"ClearStockObjects=1\n\n"
			"[ForgeState]\n"
			"DEFAULT_EDIT|1935893870|1|10.0|20.0|1.0|10.0|20.0|1.0|0.0|0.0|0.0|scenery\\rock\\rock\n"
			"DEFAULT_INDEX|0|0|7\n"
			"DEFAULT_EDIT|1935893870|0|30.0|40.0|2.0|35.0|45.0|2.0|1.5|0.0|0.0|scenery\\tree\\tree\n"
			"DEFAULT_INDEX|1|0|12\n"
			"DEFAULT_PROPS|1|2|9999|1\n"
			"DEFAULT_EDIT|1935893870|1|50.0|60.0|3.0|50.0|60.0|3.0|0.0|0.0|0.0|scenery\\bush\\bush\n"
			"END\n";

		CHECK(forge_sidecar_parse_prespawn_data(txt, &clear_stock, defs, 8, &def_count),
			"prespawn parser must succeed");
		CHECK(clear_stock == 1, "ClearStockObjects=1 must be captured");
		CHECK(def_count == 3, "expected 3 DEFAULT_EDIT entries");
		CHECK(defs[0].deleted == 1 && defs[0].scenario_category == 0 && defs[0].scenario_block_index == 7,
			"first DEFAULT_EDIT must attach DEFAULT_INDEX 0|7");
		CHECK(defs[1].deleted == 0 && defs[1].scenario_category == 0 && defs[1].scenario_block_index == 12 &&
			defs[1].physics_mode == 2 && defs[1].respawn_timer_sec == 3600,
			"second DEFAULT_EDIT must attach index 0|12 and clamped props");
		CHECK(defs[2].scenario_category == -1 && defs[2].scenario_block_index == -1,
			"legacy entry without DEFAULT_INDEX must stay -1");
	}
	return 0;
}
