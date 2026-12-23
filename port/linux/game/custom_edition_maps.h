/*
CUSTOM_EDITION_MAPS.H

Custom Edition maps in the menus. With game.custom_edition on, the CE maps
of the custom_maps folder are listed: the multiplayer maps after the Xbox
levels in the multiplayer level list (ui_widget_event_handler_functions.c),
and both kinds in the map lists' CUSTOM SINGLEPLAYER and CUSTOM MULTIPLAYER
(port/linux/game/menu_functions.c). A CE map's level name is
custom_maps\<name> (custom_edition_cache.h).

The menus that show a level (ui_widget_game_data_input_functions.c) refer
to it by an index into their own tags' strings and frames. Maps that the
tags don't have get "display indices" past those, and text_group.c and
ui_widget.c ask this file for their names, descriptions and pictures.

	below 0x1000   Xbox multiplayer level (the tags' own index)
	0x3000 + n     stock campaign level n (co-op)
	0x4000 + n     CE multiplayer map
	0x6000 + n     CE campaign map (played alone or as co-op)
*/

#ifndef __CUSTOM_EDITION_MAPS_H
#define __CUSTOM_EDITION_MAPS_H

#include "../src/custom_edition_folders.h"

/* ---------- constants */

/* the most CE multiplayer maps the level list holds, which every map list
(the menus', the Map screen's) has room for: as many as their display
indices fit before the campaigns' (custom_edition_maps.c) */
#define CUSTOM_EDITION_MAPS_MAXIMUM 8192

/* ---------- structures */

struct bitmap_data;

/* The menu groups the flat level list. The first folder_count rows each
refer to a map in that folder, the remaining rows to playable maps. */
struct custom_edition_map_browser
{
	boolean campaign;
	short count, folder_count, chosen;
	short entries[CUSTOM_EDITION_MAPS_MAXIMUM];
	char folder[CUSTOM_EDITION_FOLDER_SIZE];
	char selected[CUSTOM_EDITION_FOLDER_SIZE];
};

void custom_edition_browser_open(struct custom_edition_map_browser *browser, boolean campaign, short last_map);
boolean custom_edition_browser_enter(struct custom_edition_map_browser *browser, short row);
boolean custom_edition_browser_back(struct custom_edition_map_browser *browser);
short custom_edition_browser_map(struct custom_edition_map_browser const *browser, short row);
void custom_edition_browser_text(struct custom_edition_map_browser const *browser, short row, wchar_t *text, short size);

/* ---------- prototypes/CUSTOM_EDITION_MAPS.C */

/* Returns the level list: the Xbox levels, then the CE multiplayer maps
sorted by name. *level_count gets the total. Scans for CE maps the first
time, and after custom_edition_maps_look_again. */
char **custom_edition_maps_level_list(
	char **xbox_levels,
	short xbox_level_count,
	short *level_count);

/* Has the next level list scan the maps folders again (a map list opening,
which shows maps added since). */
void custom_edition_maps_look_again(
	void);

/* Community Maps refreshes the list without queuing old downloads for renaming. */
void custom_edition_maps_browse(void);

/* the display index of an entry in the latest level list */
short custom_edition_maps_level_display_index(
	short level_index);

/* a listing has only the CE file's name, without a version or path */
short custom_edition_maps_find_name(
	char const *name);

/* The display index for a level name (a network game's map name): a stock
campaign level, a CE map (custom_maps\<name>) this machine has, or NONE.
Scans for maps the first time. */
short custom_edition_maps_display_index(
	char const *level_name);

/* whether the display index is a campaign level (stock or CE), i.e. co-op */
boolean custom_edition_maps_campaign(
	short display_index);

/* the stock campaign level (0 is the first) for a display index, or NONE */
short custom_edition_maps_campaign_level(
	short display_index);

/* whether a level name is a campaign level's, stock or CE: the game played
on it is a campaign, or network co-op */
boolean custom_edition_maps_level_campaign(
	char const *level_name);

/* The CE campaign maps (campaign TRUE) or multiplayer maps, sorted by name:
how many there are, and the display index of the one at `index` (NONE past
them). Scans for maps the first time. */
short custom_edition_maps_count(
	boolean campaign);
short custom_edition_maps_display_index_of(
	boolean campaign,
	short index);

/* the level name to load for a display index, or NULL */
boolean custom_edition_maps_sidecar_only(short display_index);
/* The folder of the copy in the CE menu, empty for loose maps.
TRUE for maps supplied by the separate Halo Custom Edition install. */
boolean custom_edition_maps_location(short display_index, char folder[CUSTOM_EDITION_FOLDER_SIZE],
	unsigned long *file_size, char const **version);
char const *custom_edition_maps_level_name(
	short display_index);

/* whether the display index is one of Halo PC's own multiplayer maps (Ice
Fields, Death Island and so on), which are listed as VANILLA */
boolean custom_edition_maps_download_name(char const *name);
boolean custom_edition_maps_room(boolean campaign);
boolean custom_edition_maps_stock(
	short display_index);

/* name and description for a display index, or NULL (text_group.c) */
wchar_t *custom_edition_maps_name(
	short display_index);
wchar_t const *custom_edition_maps_local_description(short display_index);
wchar_t *custom_edition_maps_description(
	short display_index);

/* Formats a summary with base map, placed object/AI counts, and gametype
compatibility badges if `<folder><name>` is an OpenCE Forge map (.txt sidecar).
Returns TRUE when populated. */
boolean custom_edition_map_format_forge_summary(
	char const *folder,
	char const *name,
	char *out_summary,
	unsigned int out_summary_size);

/* Called by ui_widget.c when a bitmap widget draws frame *frame_index of a
bitmap tag. If the tag is the level pictures and the frame is a display
index of ours, returns the picture to draw over the whole widget, and sets
*frame_index to the unknown level's frame (shown when NULL is returned).
For anything else it returns NULL and leaves the frame alone. */
struct bitmap_data *custom_edition_maps_picture(
	long bitmap_tag_index,
	short *frame_index);

#endif
