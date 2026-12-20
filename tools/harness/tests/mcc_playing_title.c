/* A direct launch resolves a single MCC title before the browser opens. */
#include "harness.h"
#include <wchar.h>

static struct { boolean scanned; } mcc_menu_catalog;
static unsigned reads, metadata;
static int loaded = 1;
struct mcc_menu_map { char file_name[64]; wchar_t name[64]; int titled; };
static int mcc_cache_tags_loaded(void) { return loaded; }
static char const *mcc_identity_local_name(char const *name)
{
	return !strcmp(name, "session") ? "mcc_maps\\42\\arena" : name;
}
static boolean mcc_map_read(struct mcc_menu_map *map, char const *canonical)
{
	reads++;
	map->titled = FALSE;
	strcpy(map->file_name, canonical + 9);
	memcpy(map->name, L"Arena", sizeof(L"Arena"));
	return TRUE;
}
static boolean mcc_map_workshop_title(struct mcc_menu_map *map)
{
	if (strncmp(map->file_name, "42\\", 3)) return FALSE;
	memcpy(map->name, L"Workshop", sizeof(L"Workshop"));
	map->titled = TRUE;
	return TRUE;
}
static void mcc_maps_listed_types(struct mcc_menu_map *maps, short count)
{
	CHECK(count == 1, "listed more than the playing level");
	(void)maps;
}
static void mcc_maps_campaign_metadata(struct mcc_menu_map *maps, short count)
{
	CHECK(count == 1, "read the catalogue for one title");
	if (metadata) maps[0].name[0] = 'C';
}
static void mcc_maps_menu_metadata(struct mcc_menu_map *maps, short count)
{
	CHECK(count == 1, "unexpected package count");
	if (metadata) {
		CHECK(maps[0].name[0] == 'C', "lost the campaign title");
		memcpy(maps[0].name, L"Menu", sizeof(L"Menu"));
		maps[0].titled = TRUE;
	}
}
#include "under_test.inc"

int main(void)
{
	wchar_t title[64];
	CHECK(!mcc_maps_playing_title("mcc_maps/pack/arena", title, 64),
		"filename-derived title must use the directory spelling");
	CHECK(mcc_maps_playing_title("session", title, 64) &&
		!memcmp(title, L"Workshop", sizeof(L"Workshop")), "local Workshop identity");
	metadata = 1;
	title[3] = '!';
	CHECK(mcc_maps_playing_title("session", title, 3) &&
		!memcmp(title, L"Me", sizeof(L"Me")) && title[3] == '!', "bounded menu title");
	CHECK(!mcc_maps_playing_title("mcc_maps\\..\\arena", title, 64), "invalid name");
	CHECK(!mcc_maps_playing_title("custom_maps\\arena", title, 64), "CE title");
	CHECK(!mcc_maps_playing_title("session", title, 0), "empty buffer");
	loaded = 0;
	CHECK(!mcc_maps_playing_title("session", title, 64), "no active MCC map");
	loaded = 1;
	mcc_menu_catalog.scanned = TRUE;
	CHECK(!mcc_maps_playing_title("session", title, 64) && reads == 3, "bypassed the open catalogue");
	return 0;
}
