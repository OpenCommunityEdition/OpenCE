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

static void platform_translate_path(char const *xbox_path, char *out, unsigned long out_size)
{
	size_t i = 0;
	char normalized[256];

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
	snprintf(out, (size_t)out_size, "%s%s", s_harness_root, normalized);
}

#include "under_test.inc"
#include "sidecar_types.inc"
#include "sidecar_under_test.inc"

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
		snprintf(s_harness_root, sizeof(s_harness_root), "%sforge_prev_test\\", dir);
		harness_mkdir(s_harness_root);
		snprintf(sub_cm, sizeof(sub_cm), "%scustom_maps\\", s_harness_root);
		harness_mkdir(sub_cm);
		snprintf(primary_p, sizeof(primary_p), "%sarena_prev.txt", sub_cm);
		snprintf(prev_p, sizeof(prev_p), "%sarena_prev.txt.prev", sub_cm);

		write_temp_txt(primary_p, bad_v2);
		write_temp_txt(prev_p, valid_v2);
		loaded = load_verified_sidecar_for_leaf("arena_prev", &out_sz, &used_prev);
		CHECK(loaded != NULL && used_prev == 1, "corrupt primary must fall back to valid .prev");
		free(loaded);

		write_temp_txt(prev_p, bad_v2);
		loaded = load_verified_sidecar_for_leaf("arena_prev", &out_sz, &used_prev);
		CHECK(loaded == NULL, "both corrupt primary and corrupt .prev must reject cleanly");
		remove(primary_p);
		remove(prev_p);
	}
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
