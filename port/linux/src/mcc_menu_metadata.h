/* Local MCC metadata used by menu labels and images, independently of Steam. */
#ifndef MCC_MENU_METADATA_H
#define MCC_MENU_METADATA_H
#include "steam_workshop.h"
struct mcc_menu_metadata {
    char title[STEAM_WORKSHOP_TITLE_SIZE];
    int count;
    struct steam_workshop_map_text maps[STEAM_WORKSHOP_MAXIMUM_ITEM_MAPS];
};
int mcc_menu_metadata_load(const char *root, int campaign, struct mcc_menu_metadata *metadata);
/* An ambiguous basename returns NULL, never an arbitrary map's metadata. */
const struct steam_workshop_map_text *mcc_menu_metadata_find(const struct mcc_menu_metadata *metadata, const char *name);
/* MCC launches a level in the mode of the list its package names it in,
 * whatever its cache header says. listing[0] is the package's multiplayer
 * metadata and listing[1] its campaign's, as mcc_menu_metadata_load reads
 * them. Returns 0 (campaign) when the campaign names the level, else 1
 * (multiplayer) when MultiplayerMaps does, else header_type. The campaign
 * comes first, as in map sharing (mcc_share_metadata.c): a client receives
 * the campaign's metadata, and a multiplayer map's only when no campaign
 * mission matches, so host and client find the same list. */
short mcc_menu_metadata_listed_type(const struct mcc_menu_metadata listing[2], const char *name, short header_type);
/* The same for an mcc_maps\<package>\<map> level, reading its package. A
 * level without a package keeps header_type. */
short mcc_menu_metadata_level_type(const char *level, short header_type);
#endif
