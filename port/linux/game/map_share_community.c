/*
MAP_SHARE_COMMUNITY.C

The host names the game and offers the hashes. Only the signed catalogue
can supply a repository URL. The downloaded file must satisfy both.
*/

#include "cseries.h"
#include "interface/ui_widget.h"
#include "tag_files/tag_groups.h"
#include "custom_edition_cache.h"
#include "custom_edition_maps.h"
#include "map_share.h"
#include "map_share_community.h"
#include "../src/port_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef free

void ui_widget_port_go_back(struct widget_instance *widget);

static struct
{
	struct widget_instance *screen;
	struct map_catalog *catalog;
	struct map_listing const *listing;
	struct community_join_view view;
	short action;
	boolean checking;
} prompt;

struct community_join_view const *map_share_community_view(void)
{
	return &prompt.view;
}

void map_share_community_action(short action)
{
	if (action == COMMUNITY_JOIN_CANCEL || (!prompt.view.transfer &&
		(action == COMMUNITY_JOIN_HOST || (action == COMMUNITY_JOIN_DOWNLOAD && prompt.view.available))))
		prompt.action = action;
}

void map_share_community_closed(void)
{
	prompt.screen = NULL;
	prompt.action = COMMUNITY_JOIN_CANCEL;
}

void map_share_community_end(void)
{
	if (prompt.view.transfer)
		map_download_cancel();
	if (prompt.checking)
		map_repository_close();
	free(prompt.catalog);
	if (prompt.screen)
		ui_widget_port_go_back(prompt.screen);
	memset(&prompt, 0, sizeof(prompt));
}

/* An offer's short version also describes other files. Match all the
bytes of its sharing hash. The local file must resolve by the level name. */
static struct map_listing const *offered_map(struct map_catalog const *catalog,
	char const *filename, unsigned long bytes, byte const *hash)
{
	char digits[MAP_SHARE_HASH_BYTES * 2 + 1];
	int i;

	if (!catalog || !catalog->authenticated)
		return NULL;
	for (i = 0; i < MAP_SHARE_HASH_BYTES; i++)
		sprintf(digits + 2 * i, "%02x", (unsigned int)hash[i]);
	for (i = 0; i < catalog->count; i++)
	{
		struct map_listing const *map = &catalog->maps[i];

		if (map->bytes == bytes && !strcmp(map->share, digits) && !csstrcasecmp(map->filename, filename) &&
			map_repository_has_source(map))
			return map;
	}
	return NULL;
}

static void check_catalogue(byte const *hash)
{
	int state;
	struct map_catalog *catalog = map_repository_take(&state);
	struct map_listing const *map = offered_map(catalog, prompt.view.filename, prompt.view.bytes, hash);

	if (map && custom_edition_download_available(map->filename))
	{
		prompt.catalog = catalog;
		prompt.listing = map;
		prompt.view.available = TRUE;
	}
	else
	{
		free(catalog);
		if (state == REPOSITORY_LOADING || state == REPOSITORY_REFRESHING)
			return;
		prompt.view.problem = L"No matching download in Community Maps.";
	}
	map_repository_close();
	prompt.checking = FALSE;
}

static void use_host_instead(wchar_t const *reason)
{
	if (prompt.view.transfer)
		map_download_cancel();
	prompt.view.transfer = MAP_DOWNLOAD_IDLE;
	prompt.view.available = FALSE;
	prompt.view.problem = reason;
}

/* The browser worker checked the signed whole-file digest. Check the
host's piece hash and CE header before publishing the file, while the
worker's file identity and no-replace checks still cover installation. */
static boolean install_map(byte const *hash, long owner)
{
	struct map_download const *file = &prompt.view.progress;
	byte calculated[MAP_SHARE_HASH_BYTES], *pieces;
	unsigned long size;
	long count;
	boolean campaign, valid;

	if (!map_share_pieces_hashed(owner, &pieces, &count, &size))
	{
		map_share_pieces_hash(file->temporary, owner);
		return FALSE;
	}
	valid = pieces && size == prompt.view.bytes && count == map_share_piece_count(size);
	if (valid)
	{
		map_share_file_hash_of_pieces(size, pieces, count, calculated);
		valid = !memcmp(calculated, hash, sizeof(calculated));
	}
	free(pieces);
	if (!valid || !custom_edition_download_valid(file->temporary, size,
		strtoul(prompt.listing->version, NULL, 16), &campaign))
		use_host_instead(L"The file did not match the host's map.");
	else if (!custom_edition_maps_room(campaign) || !custom_edition_download_available(prompt.listing->filename) ||
		!downloaded_maps_mark(file->destination) || !map_download_install())
		use_host_instead(L"Could not install the community map.");
	else
	{
		map_share_map_hash_remember(file->destination, hash);
		custom_edition_maps_look_again();
		prompt.view.transfer = MAP_DOWNLOAD_IDLE;
		return TRUE;
	}
	return FALSE;
}

short map_share_community_update(char const *name, unsigned long bytes, byte const *hash,
	boolean resources, long owner, unsigned long *received)
{
	struct community_join_view *view = &prompt.view;
	short action = prompt.action;

	if (action == COMMUNITY_JOIN_HOST || action == COMMUNITY_JOIN_CANCEL)
		return action;
	if (!prompt.screen)
	{
		long tag;

		if (!config_boolean("game.community_maps_online") || config_boolean("debug.null_renderer"))
			return COMMUNITY_JOIN_HOST;
		tag = tag_loaded('DeLa', "pc\\main_menu\\multiplayer_type_select\\lobby\\community_download");
		if (tag == NONE)
			return COMMUNITY_JOIN_HOST;
		prompt.screen = ui_widget_load_by_name_or_tag(NULL, tag, NULL, 0,
			tag_loaded('DeLa', "pc\\main_menu\\multiplayer_type_select\\lobby\\lobby_screen"), NONE, NONE);
		if (!prompt.screen)
			return COMMUNITY_JOIN_HOST;
		snprintf(view->filename, sizeof(view->filename), "%s.map", name);
		view->bytes = bytes;
		view->resources = resources;
		prompt.checking = TRUE;
		map_repository_open(TRUE);
	}
	if (prompt.checking)
		check_catalogue(hash);
	if (action == COMMUNITY_JOIN_DOWNLOAD)
	{
		prompt.action = COMMUNITY_JOIN_WAIT;
		if (!custom_edition_download_available(prompt.listing->filename) ||
			map_download_start(prompt.catalog, prompt.listing, CUSTOM_EDITION_MAP_DIRECTORY,
				"Community Maps") != MAP_DOWNLOAD_RECEIVING)
			use_host_instead(L"Community Maps could not start the download.");
		else
			view->transfer = MAP_DOWNLOAD_RECEIVING;
	}
	if (view->transfer)
	{
		int state = map_download_poll(&view->progress);

		*received = MIN(view->progress.received, bytes);
		if (state == MAP_DOWNLOAD_READY)
		{
			view->transfer = MAP_DOWNLOAD_CHECKING;
			if (install_map(hash, owner))
				return COMMUNITY_JOIN_INSTALLED;
		}
		else if (state == MAP_DOWNLOAD_RECEIVING || state == MAP_DOWNLOAD_EXTRACTING || state == MAP_DOWNLOAD_CHECKING)
			view->transfer = state;
		else
			use_host_instead(L"Community download failed. Try the host.");
	}
	return COMMUNITY_JOIN_WAIT;
}
