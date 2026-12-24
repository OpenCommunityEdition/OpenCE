/*
CUSTOM_EDITION_FOLDERS.C (test)

Real folder listings, with version numbers in place of hashing whole maps.
The loose and installed files are switched on separately.
*/

#include "harness.h"
#include "custom_edition_folders.h"

#ifdef _WIN32
#define csstrcasecmp _stricmp
#else
#include <strings.h>
#define csstrcasecmp strcasecmp
#define _strnicmp strncasecmp
#endif
#define CUSTOM_EDITION_MAP_DIRECTORY "d:\\custom_maps\\"
#define CUSTOM_EDITION_INSTALL_MAP_DIRECTORY "h:\\maps\\"
#define MAXIMUM_MAP_NAME_LENGTH 51
#define NUMBEROF(a) (sizeof(a) / sizeof(*(a)))
static struct { const char *file; } const stock_maps[] = { { "bloodgulch" } };
#define MAP_FILE_EXTENSION ".map"
#define MAP_SHARE_NAME_DIGITS 8
#define MAP_PATH_SIZE 256
#define MAP_SHARE_PATH_SIZE 256
#define DOWNLOADED_MAPS_FILE "downloaded_maps.txt"
#define csstrlen strlen
#define csstrcmp strcmp
#define csprintf sprintf
#define error(...) ((void)0)
static boolean read_only, moved;
#define GetFileAttributesA(path) (!strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY DOWNLOADED_MAPS_FILE) ? 0 : (unsigned long)-1)
#define MoveFileA(from, to) (moved = TRUE)
#define csmemcpy memcpy
#define csstrncpy strncpy
#define tag_name_strip_path(name) (strrchr(name, '\\') + 1)
#define custom_edition_install_present() TRUE
#define custom_edition_map_file_named(name, path) map_by_name(name, 0, path)

/* No loose files with a hash suffix. */
typedef struct { char cFileName[256]; int dwFileAttributes; } WIN32_FIND_DATAA;
typedef int HANDLE;
#define FILE_ATTRIBUTE_DIRECTORY 16
#define INVALID_HANDLE_VALUE (-1)
#define FindFirstFileA(pattern,data) INVALID_HANDLE_VALUE
#define FindNextFileA(find,data) FALSE
#define CloseHandle(find) ((void)0)

static boolean loose, map_folders_read;
static struct custom_edition_folders map_folders;
static struct { unsigned long looked_at; } custom_edition_version_lookup;

void platform_translate_path(const char *path, char *out, unsigned long size)
{
	CHECK(!strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY), "unexpected scan of %s", path);
	strcpy(out, ".");
}

static boolean file_path_exists(const char *path)
{
	if (!strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY "arena.map"))
		return loose;
	return !strcmp(path, CUSTOM_EDITION_INSTALL_MAP_DIRECTORY "arena.map") ||
		!strcmp(path, CUSTOM_EDITION_INSTALL_MAP_DIRECTORY "installed.map") ||
		!strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY "variant.txt") ||
		strstr(path, "\\Alpha Pack\\") || strstr(path, "\\Zulu\\");
}

static boolean map_share_map_version(const char *path, unsigned long *version)
{
	/* A misleading suffix must not be enough for a match. */
	*version = strstr(path, "other_") ? 4 : strstr(path, "Zulu") ? 3 : strstr(path, "Alpha Pack") ? 2 : 1;
	return TRUE;
}

static FILE *open_list(const char *path, const char *mode)
{
	if (read_only && !strcmp(mode, "ab"))
		return NULL;
	if (!strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY "Zulu\\" DOWNLOADED_MAPS_FILE))
		return fopen("Zulu/" DOWNLOADED_MAPS_FILE, mode);
	return !strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY DOWNLOADED_MAPS_FILE) ? fopen(DOWNLOADED_MAPS_FILE, mode) : NULL;
}

#define fopen open_list
#include "under_test.inc"
#undef fopen

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	char path[256];
	const struct custom_edition_folders *folders = custom_edition_map_folders();

	CASE("precedence")
	{
		CHECK(map_by_name("arena", 0, path) && strstr(path, "Alpha Pack"), "folder before install");
		loose = TRUE;
		CHECK(map_by_name("arena", 0, path) && !strcmp(path, CUSTOM_EDITION_MAP_DIRECTORY "arena.map"), "loose");
	}
	CASE("versions")
	{
		loose = TRUE;
		CHECK(custom_edition_map_find_version("custom_maps\\arena", 3, path) && strstr(path, "Zulu"), "other copy");
		CHECK(custom_edition_map_find_version("custom_maps\\other", 4, path) && strstr(path, "_00000004"), "suffix");
		CHECK(!custom_edition_map_find_version("custom_maps\\other", 9, path), "trusted suffix alone");
		CHECK(!map_by_hash("other", 0, path), "ambiguous unversioned choice");
	}
	CASE("relocated")
	{
		CHECK(downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "sorted.map") &&
			downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "Alpha Pack\\sorted.map"), "moved download");
	}
	CASE("restrictions")
	{
		CHECK(!custom_edition_download_available("bloodgulch_00000001.map"), "stock with suffix");
		CHECK(downloaded_maps_mark(CUSTOM_EDITION_MAP_DIRECTORY "Zulu\\sorted.map"), "browser markers");
		CHECK(downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "Zulu\\arena.map"), "lost script restrictions");
		CHECK(!downloaded_maps_listed(CUSTOM_EDITION_INSTALL_MAP_DIRECTORY "arena.map"), "affected installation");
		CHECK(!downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "Zulu\\other.map"), "unlisted file");
	}
	CASE("rename")
	{
		CHECK(rename_beside(CUSTOM_EDITION_MAP_DIRECTORY, "other_12345678", "other", ".map"), "restore name");
		CHECK(downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "other.map"), "lost marker");
		CHECK(downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "other_12345678.map"), "old marker lost");
		CHECK(rename_beside(CUSTOM_EDITION_MAP_DIRECTORY, "own_12345678", "own", ".map"), "local map");
		CHECK(!downloaded_maps_listed(CUSTOM_EDITION_MAP_DIRECTORY "own.map"), "restricted local map");
	}
	CASE("read-only")
	{
		read_only = TRUE;
		CHECK(!rename_beside(CUSTOM_EDITION_MAP_DIRECTORY, "other_12345678", "other", ".map") && !moved,
			"renamed despite failed marker");
	}
	CASE("download")
	{
		CHECK(custom_edition_download_available("new.map"), "new map refused");
		CHECK(!custom_edition_download_available("installed.map"), "would hide the CE installation");
		CHECK(!custom_edition_download_available("variant.map"), "would hide a Forge variant");
		CHECK(!custom_edition_download_available("arena.map"), "would hide another folder's map");
		CHECK(!custom_edition_download_available("CON.map") && !custom_edition_download_available("..\\new.map"),
			"unsafe name");
		CHECK(!rename("Alpha Pack/arena.map", "Alpha Pack/new.map"), "move fixture");
		CHECK(!custom_edition_download_available("new.map"), "did not recheck before publication");
	}
	CASE("lobby")
	{
		char name[128] = CUSTOM_EDITION_LEVEL_NAME_PREFIX "''Arena'' (2) + Friends!";
		static char const *const invalid[] =
		{
			"", "..", "..\\other", "folder\\arena", "a/b", "C:arena", "arena.", "arena ", "a\nb", "NUL.x", "COM1",
		};
		size_t index;
		char message[128];

		join_map_message(message, sizeof(message), "''Arena''", "Missing map", "Copy to custom_maps.");
		CHECK(!strcmp(message, "Missing map\r''Arena''.map\rCopy to custom_maps."), "missing map layout");
		join_map_message(message, sizeof(message), "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "Missing map", "Copy to custom_maps.");
		CHECK(!strcmp(message, "Missing map\rABCDEFG...UVWXYZ.map\rCopy to custom_maps."), "long name layout");
		CHECK(custom_edition_download_available("''Arena'' (2) + Friends!.map"), "browser refused a valid map");
		CHECK(network_game_client_map_name_is_valid(name, sizeof(name)), "lobby refused a browser download");
		CHECK(!network_game_client_map_name_is_valid(name, (long)strlen(name)), "unterminated settings field");
		for (index = 0; index < NUMBEROF(invalid); index++)
		{
			strcpy(name + sizeof(CUSTOM_EDITION_LEVEL_NAME_PREFIX) - 1, invalid[index]);
			CHECK(!network_game_client_map_name_is_valid(name, sizeof(name)), "unsafe level: %s", name);
		}
		memset(name + sizeof(CUSTOM_EDITION_LEVEL_NAME_PREFIX) - 1, 'a', MAXIMUM_MAP_NAME_LENGTH + 1);
		name[CUSTOM_EDITION_MAXIMUM_LEVEL_NAME_LENGTH + 1] = 0;
		CHECK(!network_game_client_map_name_is_valid(name, sizeof(name)), "level would be truncated");
		name[CUSTOM_EDITION_MAXIMUM_LEVEL_NAME_LENGTH] = 0;
		CHECK(network_game_client_map_name_is_valid(name, sizeof(name)), "longest level refused");
		strcpy(name, "levels\\test\\carousel\\carousel");
		CHECK(network_game_client_map_name_is_valid(name, sizeof(name)), "Xbox path refused");
		strcpy(name, "levels\\test\\''Arena''");
		CHECK(!network_game_client_map_name_is_valid(name, sizeof(name)), "relaxed scenario path rules");
	}
	CASE("rescan")
	{
		CHECK(!rename("Alpha Pack/arena.map", "Alpha Pack/new.map"), "move fixture");
		CHECK(custom_edition_folder_find(folders, "new") < 0, "unexpected rescan");
		custom_edition_map_paths_forget();
		CHECK(custom_edition_folder_find(custom_edition_map_folders(), "new") >= 0, "stale listing");
	}
	CASE("limits")
	{
		CHECK(folders->count == 6, "overlong, resource or nested entry admitted (%d)", folders->count);
		CHECK(custom_edition_folder_find(folders, "wide") < 0 && custom_edition_folder_find(folders, "deep") < 0 &&
			custom_edition_folder_find(folders, "loc") < 0, "folder limits");
	}
	CASE("links")
		CHECK(folders->count == 6, "followed folder or file link");
	custom_edition_map_paths_forget();
	return 0;
}
