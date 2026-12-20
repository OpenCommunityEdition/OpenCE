/* The MCC catalog sorts a level into campaign or multiplayer by its
package's lists (mcc_maps.c's mcc_maps_listed_types, with mcc_menu_metadata.c's
mcc_menu_metadata_listed_type), not by its cache header. Package "p" lists
"mission" and "both" in its campaign and "arena" and "both" in
MultiplayerMaps; package "q" has no metadata. */
#include <ctype.h>
#include "harness.h"

#define csstrcasecmp strcasecmp
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))
#include <strings.h>

struct steam_workshop_map_text { char name[64]; };
struct mcc_menu_metadata { int count; struct steam_workshop_map_text maps[4]; };
struct mcc_menu_map { char level_name[64]; boolean campaign; int descriptions; };

static int loads;

static boolean mcc_workshop_package_folder(char const *level, char package[64])
{
	char const *start = level + 9, *end = strchr(start, '\\');
	if (strncmp(level, "mcc_maps\\", 9) || !end) return FALSE;
	memcpy(package, start, (size_t)(end - start));
	package[end - start] = 0;
	return TRUE;
}
static int mcc_manifest_package_root(char const *level, char root[1024])
{
	return mcc_workshop_package_folder(level, root);
}
static int mcc_menu_metadata_load(char const *root, int campaign, struct mcc_menu_metadata *metadata)
{
	static char const *const lists[2][2] = { { "arena", "both" }, { "mission", "both" } };
	int index;
	loads++;
	memset(metadata, 0, sizeof(*metadata));
	if (strcmp(root, "p")) return 0;
	for (index = 0; index < 2; index++) strcpy(metadata->maps[metadata->count++].name, lists[campaign][index]);
	return 1;
}
static void mcc_map_description_read(struct mcc_menu_map *map)
{
	map->descriptions++;
}
#include "under_test.inc"

static struct mcc_menu_map maps[] = {
	{ "mcc_maps\\p\\mission", FALSE }, { "mcc_maps\\p\\arena", TRUE }, { "mcc_maps\\p\\both", FALSE },
	{ "mcc_maps\\p\\loose", FALSE }, { "mcc_maps\\q\\other", FALSE }, { "mcc_maps\\a10", TRUE },
};

int main(int argc, char **argv)
{
	static boolean const campaign[] = { TRUE, FALSE, TRUE, FALSE, FALSE, TRUE };
	static int const descriptions[] = { 1, 1, 1, 0, 0, 0 };
	short index;
	(void)argc; (void)argv;
	mcc_maps_listed_types(maps, (short)NUMBEROF(maps));
	for (index = 0; index < (short)NUMBEROF(maps); index++)
	{
		CHECK(maps[index].campaign == campaign[index], "%s: campaign %d", maps[index].level_name, maps[index].campaign);
		CHECK(maps[index].descriptions == descriptions[index], "%s: description read %d more times",
			maps[index].level_name, maps[index].descriptions);
	}
	CHECK(loads == 4, "read the two lists of each package %d times, not once", loads);
	return 0;
}
