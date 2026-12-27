/*
MENU_COMMUNITY_MAPS.C

The Community Maps tab owns its selection, dialogs and catalogue. Only
the menu thread replaces the list, between frames and outside dialogs.
*/

#include "cseries.h"
#include "community_maps.h"
#include "menu_community_maps.h"
#include "menu_mods.h"
#include "menu_button_glyphs.h"
#include "menu_map_selection.h"
#include "menu_map_vote.h"
#include "custom_edition_maps.h"
#include "custom_edition_cache.h"
#include "../src/p2p.h"
#include "../src/map_download.h"
#include "../src/port_config.h"
#include "map_share.h"
#include "map_share_community.h"
#include "cache_file_formats.h"
#include <stdlib.h>
#include "input/input.h"
#include "interface/ui_widget.h"
#include "cutscene/cinematics.h"
#include "rasterizer/rasterizer.h"
#include "text/unicode.h"
#include <stdio.h>
#include <string.h>

#define MAP_BLUE 0xFF2896FFUL
#define MAP_LIGHT 0xFFBDDFFFUL
#define MAP_GREEN 0xFF90FF70UL

unsigned long system_milliseconds(void);

enum { BROWSE, SEARCH, FILTERS, DETAILS, DOWNLOAD, MANAGE, DOWNLOADING, VERIFYING, FAILED,
	REMOVE_MAP, CHECK_REMOVE, REMOVE_FAILED, EXTRACTING, INSTALLING, SAVED };
enum { INSTALLED_NOTICE = 1, UNMANAGED_NOTICE, REMOVED_NOTICE };
enum { ONLINE, SOURCE, SHOW, FORMAT, SORT, DEFAULTS, APPLY, CANCEL };
enum { PREVIOUS_PAGE = -1, NEXT_PAGE = -2, RESET_FILTERS = -3 };

/* The repository allocates the catalogue and pixels with the C library. */
#undef free

static struct
{
	boolean opened, failed, online, draft_online, keyboard, unsaved;
	short archive, halonet;
	struct map_catalog *index;
	int state;
	short local_count, provider, verify, before_source, key, missing;
	char before_query[65], path[256];
	struct browser_preview
	{
		char digest[65];
		struct mod_picture picture;
		wchar_t description[320];
		boolean image_requested, details_requested;
		unsigned long retry_at;
	} previews[MOD_ROWS];
	short next_preview;
	struct community_catalogue catalogue;
	struct community_filter filter, draft;
	short dialog, option;
	char destination[CUSTOM_EDITION_FOLDER_SIZE];
	struct map_urls urls;
	struct map_download download;
	wchar_t const *problem;
	unsigned long notice_at;
	short notice;
	boolean removable;
	/* Rows and dialog choices are not buttons on the underlying Mods list. */
	short targets;
	struct
	{
		rectangle2d box;
		short action;
	} target[48];
} browser;

/* Use the actual winning copy, including its folder and CE display index.
Never associate a repository entry with that copy by title or filename. */
static boolean local_catalogue(struct community_catalogue *catalogue, struct community_catalogue const *previous)
{
	short campaign, index;
	long count;

	custom_edition_maps_browse();
	count = custom_edition_maps_count(FALSE);
	count += custom_edition_maps_count(TRUE);
	if (!community_catalogue_create(catalogue, count))
		return FALSE;
	if (previous)
	{
		/* Source numbers also belong to the active filters and search. */
		memcpy(catalogue->sources, previous->sources, sizeof(catalogue->sources));
		catalogue->source_count = previous->source_count;
	}
	for (campaign = 0; campaign < 2; campaign++)
	{
		short maps = custom_edition_maps_count(campaign);

		for (index = 0; index < maps; index++)
		{
			short frame = custom_edition_maps_display_index_of(campaign, index);
			struct community_map entry = { 0 };
			boolean install;

			if (frame == NONE || custom_edition_maps_stock(frame) || custom_edition_maps_sidecar_only(frame))
				continue;
			install = custom_edition_maps_location(frame, entry.folder, &entry.bytes, &entry.version);
			entry.source = install ? community_source(catalogue, "ce", L"Halo Custom Edition") :
				community_source(catalogue, "local", L"Local files");
			if (install)
				strcpy(entry.folder, "Halo Custom Edition");
			entry.id = custom_edition_maps_level_name(frame);
			entry.format = COMMUNITY_CE;
			snprintf(entry.filename, sizeof(entry.filename), "%s.map", tag_name_strip_path(entry.id));
			entry.name = custom_edition_maps_name(frame);
			entry.description = custom_edition_maps_local_description(frame);
			entry.campaign = campaign;
			entry.installed = TRUE;
			entry.picture = frame;
			if (!community_add(catalogue, &entry))
			{
				community_catalogue_free(catalogue);
				return FALSE;
			}
		}
	}
	return TRUE;
}

static void previews_clear(void)
{
	short i;

	for (i = 0; i < NUMBEROF(browser.previews); i++)
		mods_picture_dispose(&browser.previews[i].picture);
	memset(browser.previews, 0, sizeof(browser.previews));
	browser.next_preview = 0;
}

void menu_community_reset(void)
{
	if (browser.dialog == SEARCH)
		mods_search_end(FALSE);
	map_download_cancel();
	if (browser.opened)
		map_repository_close();
	previews_clear();
	free(browser.index);
	community_catalogue_free(&browser.catalogue);
	memset(&browser, 0, sizeof(browser));
}

static void refilter(void)
{
	browser.targets = 0;
	community_filter_apply(&browser.catalogue, &browser.filter);
}

static void select_copy(struct community_catalogue *catalogue, short source, char const *id)
{
	short i;

	for (i = 0; i < catalogue->matches; i++)
		if (catalogue->results[i]->source == source && !strcmp(catalogue->results[i]->id, id))
		{
			catalogue->chosen = i;
			return;
		}
}

/* Keep the last good list until the replacement is complete. There are
no externally supplied paths or picture indices in the new rows. */
static boolean replace_list(struct map_catalog *index)
{
	struct community_catalogue next = { 0 };
	struct community_catalogue *old = &browser.catalogue;
	struct community_map const *selected = community_selected(old);
	int i;

	if (!community_catalogue_create(&next, browser.local_count + index->count))
		return FALSE;
	memcpy(next.sources, old->sources, sizeof(next.sources));
	next.source_count = old->source_count;
	for (i = 0; i < browser.local_count; i++)
	{
		struct community_map local = old->entries[i];

		local.linked = FALSE;
		local.listing = NULL;
		local.author = NULL;
		if (!community_add(&next, &local))
			goto failed;
	}
	for (i = 0; i < index->count; i++)
	{
		struct map_listing *listing = &index->maps[i];
		struct community_map entry = { 0 };
		char name[80], title[96];
		int j;

		strcpy(name, listing->filename);
		name[strlen(name) - 4] = 0;
		entry.format = map_share_name_safe(name) && custom_edition_maps_download_name(name) &&
			listing->bytes <= CUSTOM_EDITION_CACHE_FILE_MAXIMUM_BYTES && map_repository_has_source(listing) ?
			COMMUNITY_UNVERIFIED : COMMUNITY_UNSUPPORTED;
		if (*listing->display)
			strcpy(name, listing->display);
		else
			for (j = 0; name[j]; j++)
				if (name[j] == '_')
					name[j] = ' ';
		if ((i && !csstrcasecmp(listing->filename, listing[-1].filename)) ||
			(i + 1 < index->count && !csstrcasecmp(listing->filename, listing[1].filename)))
			snprintf(title, sizeof(title), "%s (%.8s)", name, listing->digest);
		else
			strcpy(title, name);
		mods_wide_text(title, listing->title, NUMBEROF(listing->title));
		entry.source = browser.provider;
		entry.listing = listing;
		if (listing->archived)
			entry.sources |= 1UL << browser.archive;
		if (listing->in_halonet)
			entry.sources |= 1UL << browser.halonet;
		if (*listing->creator)
		{
			mods_wide_text(listing->creator, listing->author, NUMBEROF(listing->author));
			entry.author = listing->author;
		}
		entry.id = listing->digest;
		entry.version = listing->version;
		entry.bytes = listing->bytes;
		entry.name = listing->title;
		entry.campaign = listing->category == MAP_UNKNOWN ? NONE : listing->category == MAP_SOLO;
		strcpy(entry.filename, listing->filename);
		if (!community_add(&next, &entry))
			goto failed;
	}
	community_filter_apply(&next, &browser.filter);
	if (selected)
		select_copy(&next, selected->source, selected->id);
	previews_clear();
	community_catalogue_free(old);
	if (browser.index != index)
		free(browser.index);
	browser.index = index;
	browser.catalogue = next;
	browser.verify = 0;
	browser.targets = 0;
	return TRUE;

failed:
	community_catalogue_free(&next);
	return FALSE;
}

static void match_local(short index, char const *digest)
{
	struct community_catalogue *list = &browser.catalogue;
	struct community_map *local = &list->entries[index];
	char name[64];
	short i;

	strcpy(name, local->filename);
	name[strlen(name) - 4] = 0;
	strcpy(name + map_share_name_base_length(name), ".map");
	for (i = browser.local_count; i < list->count; i++)
	{
		struct community_map *map = &list->entries[i];

		if (map->installed)
			continue;
		if (map_listing_matches(map->listing, local->bytes, digest))
		{
			boolean selected = community_selected(list) == map;

			map->installed = TRUE;
			map->other_version = FALSE;
			map->picture = local->picture;
			map->description = local->description;
			map->campaign = local->campaign;
			map->format = local->format;
			map->version = local->version;
			strcpy(map->folder, local->folder);
			/* All sources keeps the local row in place. The provider's
			own list shows the same file under its published name. */
			map->linked = index + 1;
			local->listing = map->listing;
			local->author = map->author;
			refilter();
			if (selected && !browser.filter.source)
				select_copy(list, local->source, local->id);
		}
		else if ((map->bytes != local->bytes || *digest) && !csstrcasecmp(map->filename, name))
			map->other_version = TRUE;
	}
}

/* Check one installed file at a time. A matching size is enough to
schedule a read. Renaming a file does not change its identity. */
static void compare_local(void)
{
	struct community_catalogue *list = &browser.catalogue;
	struct community_map *local = &list->entries[browser.verify];
	char digest[65] = { 0 };
	short i;

	for (i = browser.local_count; i < list->count; i++)
		if (list->entries[i].bytes == local->bytes)
			break;
	if (i < list->count)
	{
		if (!browser.path[0] && !custom_edition_map_file_named(local->id, browser.path))
			browser.path[0] = 0;
		if (browser.path[0] && !map_repository_digest(browser.path, local->bytes, digest))
			return;
	}
	browser.path[0] = 0;
	match_local(browser.verify++, digest);
}

static void repository_update(void)
{
	struct map_catalog *index = map_repository_take(&browser.state);

	if (index)
	{
		if (browser.index && (browser.index->authenticated > index->authenticated ||
			(browser.index->authenticated == index->authenticated && browser.index->serial > index->serial)))
			free(index);
		else if (!replace_list(index))
		{
			free(index);
			browser.failed = TRUE;
		}
		else
		{
			browser.path[0] = 0;
			browser.failed = FALSE;
		}
	}
	if (browser.index && browser.verify < browser.local_count)
		compare_local();
}

void menu_community_query(char const *text)
{
	struct community_map const *map = community_selected(&browser.catalogue);
	char *query = browser.filter.query;
	size_t length;

	if (!*query && map)
	{
		browser.before_source = map->source;
		snprintf(browser.before_query, sizeof(browser.before_query), "%s", map->id);
	}
	while (*text == ' ')
		text++;
	snprintf(query, sizeof(browser.filter.query), "%s", text);
	length = strlen(query);
	while (length && query[length - 1] == ' ')
		query[--length] = 0;
	refilter();
	if (!*query)
		select_copy(&browser.catalogue, browser.before_source, browser.before_query);
}

static char const default_folder[] = "Community Maps";

void menu_community_open(void)
{
	if (!browser.opened)
	{
		browser.opened = TRUE;
		map_download_recover(CUSTOM_EDITION_MAP_DIRECTORY);
		browser.failed = !local_catalogue(&browser.catalogue, NULL);
		browser.local_count = browser.catalogue.count;
		browser.provider = community_source(&browser.catalogue, map_repository_provider.id,
			map_repository_provider.name);
		browser.archive = community_source(&browser.catalogue, map_metadata_sources[MAP_ARCHIVE].id,
			map_metadata_sources[MAP_ARCHIVE].name);
		browser.halonet = community_source(&browser.catalogue, map_metadata_sources[MAP_HALONET].id,
			map_metadata_sources[MAP_HALONET].name);
		browser.online = config_boolean("game.community_maps_online");
		map_repository_open(browser.online);
		strcpy(browser.destination, default_folder);
		refilter();
	}
}

boolean menu_community_dialog(void)
{
	return browser.dialog != BROWSE;
}

short menu_community_category(void)
{
	return browser.filter.category;
}

static void dialog(short kind)
{
	browser.dialog = kind;
	browser.keyboard = FALSE;
	browser.key = 0;
	browser.option = kind == FILTERS ? APPLY : 0;
	browser.targets = 0;
}

/* Offer only the local root, Community Maps and folders already known to CE.
A catalogue cannot choose a directory on the player's machine. */
static void change_destination(short direction)
{
	const struct custom_edition_folders *folders = custom_edition_map_folders();
	char const *next = NULL, *wrap = NULL;
	int i;

	for (i = -2; i < folders->count; i++)
	{
		char const *name = i == -2 ? "" : i == -1 ? default_folder : folders->maps[i].folder;

		if (!wrap || direction * strcmp(name, wrap) < 0)
			wrap = name;
		if (direction * strcmp(name, browser.destination) > 0 && (!next || direction * strcmp(name, next) < 0))
			next = name;
	}
	strcpy(browser.destination, next ? next : wrap);
}

static void filter_option(short option, short step)
{
	struct community_filter *filter = &browser.draft;
	short count = browser.catalogue.source_count + 1;

	switch (option)
	{
	case ONLINE:
		browser.draft_online = !browser.draft_online;
		break;
	case FORMAT:
		filter->format = (filter->format + 3 + step) % 3;
		break;
	case SOURCE:
		filter->source = (filter->source + count + step) % count;
		break;
	case SHOW:
		filter->show = (filter->show + 3 + step) % 3;
		break;
	case SORT:
		filter->sort = (filter->sort + 3 + step) % 3;
		break;
	case DEFAULTS:
		filter->source = filter->show = filter->sort = filter->format = 0;
		break;
	case APPLY:
		if (browser.online != browser.draft_online)
		{
			browser.online = browser.draft_online;
			browser.unsaved = !config_write_boolean("game.community_maps_online", browser.online);
			previews_clear();
			map_repository_open(browser.online);
		}
		browser.filter = *filter;
		refilter();
		dialog(BROWSE);
		break;
	case CANCEL:
		dialog(BROWSE);
		break;
	}
}

static char const search_keys[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-. ";

static boolean transfer_open(void)
{
	return browser.dialog == DOWNLOADING || browser.dialog == EXTRACTING || browser.dialog == VERIFYING ||
		browser.dialog == INSTALLING;
}

static void download_failed(wchar_t const *message)
{
	map_download_cancel();
	browser.problem = message;
	dialog(FAILED);
}

static void download_error(int state)
{
	switch (state)
	{
	case MAP_DOWNLOAD_NETWORK: download_failed(L"Sources unavailable. Try again."); break;
	case MAP_DOWNLOAD_ARCHIVE: download_failed(L"No usable map in the archive."); break;
	case MAP_DOWNLOAD_MISMATCH: download_failed(L"File differs from the signed list."); break;
	case MAP_DOWNLOAD_CONFLICT: download_failed(L"A map already uses this name."); break;
	case MAP_DOWNLOAD_BUSY: download_failed(L"Please try again in a moment."); break;
	default: download_failed(L"Check folder access and free space."); break;
	}
}

static void start_download(void)
{
	struct community_map const *map = community_selected(&browser.catalogue);
	int state;

	if (!map || browser.problem || !browser.online || !halo_custom_edition_tag_cache())
		return;
	if (!custom_edition_download_available(map->filename))
	{
		download_error(MAP_DOWNLOAD_CONFLICT);
		return;
	}
	state = map_download_start(browser.index, map->listing, CUSTOM_EDITION_MAP_DIRECTORY, browser.destination);
	if (state == MAP_DOWNLOAD_RECEIVING)
		dialog(DOWNLOADING);
	else
		download_error(state);
}

/* The CE rescan replaces local strings and picture indices. Keep the
index (which owns listing), search and filters through the rebuild. */
static boolean refresh_maps(struct map_listing const *listing, boolean removed)
{
	struct community_catalogue next = { 0 };
	struct community_catalogue *list = &browser.catalogue;
	short i, previous = list->chosen;

	previews_clear();
	browser.failed = !local_catalogue(&next, list);
	community_catalogue_free(list);
	*list = next;
	browser.local_count = list->count;
	browser.path[0] = 0;
	browser.verify = 0;
	if (browser.failed || (browser.index && !replace_list(browser.index)))
	{
		browser.failed = TRUE;
		refilter();
		return FALSE;
	}
	if (!browser.index)
		refilter();
	if (removed && list->matches)
		list->chosen = previous < list->matches ? previous : list->matches - 1;
	if (listing)
		select_copy(list, browser.provider, listing->digest);
	if (removed)
		return TRUE;
	for (i = 0; i < browser.local_count; i++)
	{
		struct community_map *map = &list->entries[i];

		if (!csstrcasecmp(map->filename, listing->filename) && map->bytes == listing->bytes &&
			!csstrcasecmp(map->folder, browser.destination))
		{
			match_local(i, listing->digest);
			return TRUE;
		}
	}
	return FALSE;
}

static void update_download(void)
{
	struct community_map const *map = community_selected(&browser.catalogue);
	struct map_download *file = &browser.download;
	int state = map_download_poll(file), installed;
	boolean campaign;

	if (state == MAP_DOWNLOAD_RECEIVING || state == MAP_DOWNLOAD_EXTRACTING || state == MAP_DOWNLOAD_CHECKING)
	{
		browser.dialog = state == MAP_DOWNLOAD_RECEIVING ? DOWNLOADING :
			state == MAP_DOWNLOAD_EXTRACTING ? EXTRACTING : VERIFYING;
		return;
	}
	if (state == MAP_DOWNLOAD_READY && browser.dialog != INSTALLING)
	{
		dialog(INSTALLING);
		return;
	}
	if (state != MAP_DOWNLOAD_READY)
		download_error(state);
	else if (!map || !custom_edition_download_valid(file->temporary, map->bytes, strtoul(map->version, NULL, 16), &campaign))
		download_failed(L"Unsupported Custom Edition map.");
	else if (!custom_edition_maps_room(campaign))
		download_failed(L"Custom Edition map list full.");
	else if (!custom_edition_download_available(map->filename))
		download_error(MAP_DOWNLOAD_CONFLICT);
	else if (!downloaded_maps_mark(file->destination))
		download_failed(L"Could not record the download.");
	else if (!(installed = map_download_install()))
		download_error(MAP_DOWNLOAD_STORAGE);
	else
	{
		if (!refresh_maps(map->listing, FALSE))
		{
			/* The rescan may have lost the row. Do not use another
			map's name or tell the player to download the file again. */
			dialog(SAVED);
			return;
		}
		browser.notice_at = system_milliseconds();
		browser.notice = installed == MAP_INSTALLED ? INSTALLED_NOTICE : UNMANAGED_NOTICE;
		dialog(BROWSE);
	}
}

/* Only a local CE row identifies a file. A provider row may describe
the same bytes under a different name. */
static struct community_map const *managed_map(void)
{
	struct community_map const *map = community_selected(&browser.catalogue);

	if (!map || !map->installed)
		return NULL;
	if (map->linked > 0 && map->linked <= browser.local_count)
		map = &browser.catalogue.entries[map->linked - 1];
	if (strcmp(browser.catalogue.sources[map->source].id, "local"))
		return NULL;
	return map;
}

static boolean can_remove(struct community_map const *map)
{
	unsigned long version;

	return map && halo_custom_edition_tag_cache() && !custom_edition_cache_loaded_path() &&
		!map_share_game_map_version(map->id, &version) && !map_share_downloading(map->id);
}

static void removal_failed(wchar_t const *message)
{
	map_download_cancel();
	browser.problem = message;
	dialog(REMOVE_FAILED);
}

static void remove_choice(void)
{
	if (!browser.removable)
		return;
	if (browser.dialog == MANAGE)
		dialog(REMOVE_MAP);
	else if (browser.dialog == REMOVE_MAP)
	{
		if (!can_remove(managed_map()) || !map_download_verify())
			removal_failed(L"Map unavailable or in use.");
		else
			dialog(CHECK_REMOVE);
	}
}

static void update_removal(void)
{
	struct community_map const *map = managed_map();
	int state = map_download_poll(&browser.download);

	if (state == MAP_DOWNLOAD_CHECKING)
		return;
	if (state != MAP_DOWNLOAD_VERIFIED)
		removal_failed(L"Map changed or could not be read.");
	else if (!can_remove(map) || !map_download_remove())
		removal_failed(L"Map changed, in use or read-only.");
	else
	{
		refresh_maps(map->listing, TRUE);
		browser.notice = REMOVED_NOTICE;
		browser.notice_at = system_milliseconds();
		dialog(BROWSE);
	}
}

static void dialog_button(short button)
{
	boolean confirm = button == _gamepad_analog_button_a || button == _gamepad_binary_button_start;
	boolean back = button == _gamepad_analog_button_b || button == _gamepad_binary_button_back;
	short step = button == _gamepad_binary_button_dpad_left || button == _gamepad_binary_button_dpad_up ? -1 : 1;
	boolean horizontal = button == _gamepad_binary_button_dpad_left || button == _gamepad_binary_button_dpad_right;
	boolean vertical = button == _gamepad_binary_button_dpad_up || button == _gamepad_binary_button_dpad_down;

	if (browser.dialog == SEARCH)
	{
		if (vertical || horizontal)
		{
			browser.keyboard = TRUE;
			browser.key = (browser.key + step * (vertical ? 10 : 1) + 40) % 40;
		}
		else if (button == _gamepad_analog_button_x)
			mods_search_key(0);
		else if (button == _gamepad_analog_button_a && browser.keyboard)
			mods_search_key(search_keys[browser.key]);
		else if (confirm || back || (browser.keyboard && button == _gamepad_analog_button_y))
		{
			mods_search_end(!back);
			dialog(BROWSE);
		}
	}
	else if (transfer_open() || browser.dialog == CHECK_REMOVE)
	{
		if (back || confirm)
		{
			map_download_cancel();
			dialog(BROWSE);
		}
	}
	else if (browser.removable && (browser.dialog == MANAGE || browser.dialog == REMOVE_MAP))
	{
		if (back)
		{
			map_download_cancel();
			dialog(BROWSE);
		}
		else if (button == _gamepad_analog_button_a)
			remove_choice();
	}
	else if (back)
		dialog(BROWSE);
	else if (browser.dialog == FILTERS)
	{
		if (button == _gamepad_analog_button_y)
			filter_option(DEFAULTS, 1);
		else if (button == _gamepad_analog_button_x)
			filter_option(APPLY, 1);
		else if (vertical)
		{
			if (browser.option >= DEFAULTS)
				browser.option = step < 0 ? SORT : ONLINE;
			else if (browser.option + step < ONLINE || browser.option + step > SORT)
				browser.option = APPLY;
			else
				browser.option += step;
		}
		else if (horizontal && browser.option >= DEFAULTS)
			browser.option = DEFAULTS + (browser.option - DEFAULTS + step + 3) % 3;
		else if (horizontal || confirm)
			filter_option(browser.option, horizontal ? step : 1);
	}
	else if (browser.dialog == DOWNLOAD && (horizontal || vertical))
		change_destination(step);
	else if (browser.dialog == DOWNLOAD && confirm && !browser.problem)
		start_download();
	else if (confirm)
		dialog(BROWSE);
}

static void move_selection(long step, boolean page, boolean wrap)
{
	community_move(&browser.catalogue, step, menu_map_selection_rows(), page, wrap);
}

boolean menu_community_scroll(short steps)
{
	if (!menu_community_dialog())
		move_selection(-(long)steps, FALSE, FALSE);
	return TRUE;
}

static void reset_filters(void)
{
	memset(&browser.filter, 0, sizeof(browser.filter));
	refilter();
}

static void choose_map(void)
{
	struct community_map const *entry = community_selected(&browser.catalogue);

	if (entry)
	{
		browser.notice = FALSE;
		browser.removable = FALSE;
		browser.problem = NULL;
		browser.missing = 0;
		if (entry->installed)
		{
			struct community_map const *local = managed_map();
			char const *name = custom_edition_maps_level_name(entry->picture);
			unsigned long needed = custom_edition_map_resource_maps_needed(name);
			char path[256];
			short type;

			if (can_remove(local))
				browser.removable = map_download_managed(CUSTOM_EDITION_MAP_DIRECTORY, local->folder,
					local->filename, local->bytes);
			for (type = _resource_map_bitmaps; type < NUMBER_OF_RESOURCE_MAP_TYPES; type++)
				if ((needed & (1UL << type)) && !custom_edition_resource_map_file_path(type, path))
				{
					browser.missing = type;
					break;
				}
		}
		else
		{
			if (!halo_custom_edition_tag_cache())
				browser.problem = L"Custom Edition is disabled.";
			else if (!browser.index || !browser.index->authenticated)
				browser.problem = L"Unsigned list. Downloads unavailable.";
			else if (!map_repository_urls(browser.index, entry->listing, &browser.urls))
				browser.problem = L"No unique link for this version.";
			else if (!browser.online)
				browser.problem = L"Go online in Filters to download.";
			else if (entry->bytes > CUSTOM_EDITION_CACHE_FILE_MAXIMUM_BYTES)
				browser.problem = L"Map exceeds the Custom Edition limit.";
			else if (!custom_edition_download_available(entry->filename))
				browser.problem = L"A map already uses this name.";
		}
		dialog(entry->installed ? MANAGE : DOWNLOAD);
	}
	else if (browser.catalogue.count)
		reset_filters();
}

/* Only Back and the bumpers may return control to the tab bar. */
boolean menu_community_button(short button)
{
	struct community_filter *filter = &browser.filter;

	if (menu_community_dialog())
	{
		dialog_button(button);
		return TRUE;
	}
	switch (button)
	{
	case _gamepad_analog_button_b:
	case _gamepad_binary_button_back:
	case _gamepad_analog_button_black:
	case _gamepad_analog_button_white:
		return FALSE;
	case _gamepad_analog_button_left_trigger:
	case _gamepad_analog_button_right_trigger:
		filter->category = (filter->category + (button == _gamepad_analog_button_left_trigger ? 2 : 1)) % 3;
		refilter();
		break;
	case _gamepad_binary_button_dpad_up:
	case _gamepad_binary_button_dpad_down:
		move_selection(button == _gamepad_binary_button_dpad_up ? -1 : 1, FALSE, TRUE);
		break;
	case _gamepad_binary_button_dpad_left:
	case _gamepad_binary_button_dpad_right:
		move_selection(button == _gamepad_binary_button_dpad_left ? -1 : 1, !menu_xbox_selection(), TRUE);
		break;
	case _gamepad_analog_button_x:
		browser.draft = *filter;
		browser.draft_online = browser.online;
		dialog(FILTERS);
		break;
	case _gamepad_analog_button_y:
		if (*filter->query)
		menu_community_query("");
		else
			dialog(SEARCH);
		break;
	case _gamepad_analog_button_a:
		choose_map();
		break;
	case _gamepad_binary_button_start:
		if (community_selected(&browser.catalogue))
			dialog(DETAILS);
		break;
	}
	return TRUE;
}

static void note_choice(rectangle2d box, point2d offset, short action)
{
	if (browser.targets < NUMBEROF(browser.target))
	{
		offset_rectangle2d(&box, -offset.x, -offset.y);
		browser.target[browser.targets].box = box;
		browser.target[browser.targets++].action = action;
	}
}

boolean menu_community_click(short x, short y)
{
	short i;

	for (i = 0; i < browser.targets; i++)
	{
		rectangle2d box = browser.target[i].box;
		short action = browser.target[i].action;

		if (x < box.x0 || x >= box.x1 || y < box.y0 || y >= box.y1)
			continue;
		if (browser.dialog == SEARCH)
		{
			browser.key = action;
			mods_search_key(search_keys[action]);
		}
		else if (browser.dialog == FILTERS)
		{
			browser.option = action;
			filter_option(action, 1);
		}
		else if (browser.dialog == DOWNLOAD)
			change_destination(1);
		else if (browser.dialog == MANAGE || browser.dialog == REMOVE_MAP)
			remove_choice();
		else if (action == PREVIOUS_PAGE || action == NEXT_PAGE)
			move_selection(action == PREVIOUS_PAGE ? -1 : 1, TRUE, TRUE);
		else if (action == RESET_FILTERS)
			reset_filters();
		else if (action == browser.catalogue.chosen)
			choose_map();
		else if (action >= 0 && action < browser.catalogue.matches)
			browser.catalogue.chosen = action;
		return TRUE;
	}
	return FALSE;
}

/* ---------- list, cards and details */

/* The game thread owns a screenful of textures. A worker only ever sees
a copy of the request, so replacing the catalogue cannot invalidate it. */
static struct browser_preview *find_preview(char const *digest)
{
	short i;

	for (i = 0; i < NUMBEROF(browser.previews); i++)
		if (!strcmp(browser.previews[i].digest, digest))
			return &browser.previews[i];
	return NULL;
}

static struct browser_preview *preview_for(struct community_map const *map)
{
	return map->listing && map->listing->archived ? find_preview(map->listing->digest) : NULL;
}

/* Discovery can finish matching a local copy after the remote
picture has already arrived. Prefer the player's art in either order. */
static boolean has_local_picture(struct community_map const *map)
{
	rectangle2d source;
	struct bitmap_data *local;

	if (map->picture == NONE)
		return FALSE;
	local = menu_map_picture(map->picture, &source);
	return local && local != menu_map_picture(NONE, &source);
}

static boolean request_preview(struct community_map const *map, boolean details)
{
	struct map_listing const *listing = map->listing;
	struct browser_preview *preview;
	boolean *requested;

	if (!listing || !listing->archived || (!details && !*listing->image))
		return FALSE;
	preview = preview_for(map);
	if (!preview)
	{
		preview = &browser.previews[browser.next_preview];
		browser.next_preview = (browser.next_preview + 1) % NUMBEROF(browser.previews);
		mods_picture_dispose(&preview->picture);
		memset(preview, 0, sizeof(*preview));
		strcpy(preview->digest, listing->digest);
	}
	requested = details ? &preview->details_requested : &preview->image_requested;
	if (*requested)
		return FALSE;
	if (!details && has_local_picture(map))
	{
		*requested = TRUE;
		return FALSE;
	}
	if (preview->retry_at && (long)(system_milliseconds() - preview->retry_at) < 0)
		return FALSE;
	*requested = map_repository_request(listing, details);
	if (!*requested)
		preview->retry_at = system_milliseconds() + 500;
	return TRUE;
}

static void visible_previews(struct community_map const *selected)
{
	struct map_preview result;
	short rows = menu_map_selection_rows();
	short first = community_first(&browser.catalogue, rows), i;

	if (map_repository_take_preview(&result))
	{
		struct browser_preview *entry = find_preview(result.digest);

		if (entry && result.rgba && entry->image_requested)
			mods_picture_create(&entry->picture, result.rgba, result.width, result.height);
		if (entry && result.details && entry->details_requested)
			mods_wide_text(result.description, entry->description, NUMBEROF(entry->description));
		free(result.rgba);
	}
	if (!selected || request_preview(selected, FALSE) || request_preview(selected, TRUE))
		return;
	if (browser.dialog != BROWSE || (rows != 3 && rows != 5))
		return;
	for (i = first; i < first + rows && i < browser.catalogue.matches; i++)
		if (request_preview(browser.catalogue.results[i], FALSE))
			return;
	if (rows == 3)
		for (i = first; i < first + rows && i < browser.catalogue.matches; i++)
			if (request_preview(browser.catalogue.results[i], TRUE))
				return;
}

static wchar_t const *map_source(struct community_map const *map)
{
	short source = browser.filter.source ? browser.filter.source : map->source;

	return browser.catalogue.sources[source].name;
}

static void picture(struct community_map const *map, rectangle2d box, short style, rectangle2d const *join)
{
	struct browser_preview *entry = preview_for(map);

	if (entry && entry->picture.bitmap && !has_local_picture(map))
		mods_picture_draw(&entry->picture, box, style, join);
	else
	{
		rectangle2d source = { 0 };
		struct bitmap_data *bitmap = menu_map_picture(map->picture, &source);

		menu_panel_picture(bitmap, source, &box, style, join ? join->y0 : 0, join ? join->y1 : 0);
	}
	menu_panel_map_glyph(box, P2P_MAP_CE, 0xFFFFFFFF, TRUE);
}

static void size_text(struct community_map const *map, wchar_t *size)
{
	char text[32];
	unsigned long tenths = map->bytes / 100000 + (map->bytes % 100000 >= 50000);

	if (!map->bytes)
		strcpy(text, "Unknown");
	else if (!tenths)
		strcpy(text, "<0.1 MB");
	else
		snprintf(text, sizeof(text), "%lu.%lu MB", tenths / 10, tenths % 10);
	mods_wide_text(text, size, 32);
}

static void state_text(struct community_map const *map, rectangle2d box, boolean card)
{
	wchar_t size[32];
	short alignment = card ? MENU_PANEL_LEFT : MENU_PANEL_RIGHT;

	if (map->installed)
	{
		/* (the menu font has no check mark) */
		short left = card ? box.x0 : box.x1 - menu_panel_width(L"Installed", FALSE, 0.94f) - 17;
		short middle = (box.y0 + box.y1) / 2;
		short i;
		rectangle2d pixel;

		for (i = 0; i < 10; i++)
		{
			short y = middle + (i < 3 ? i : 6 - i);

			set_rectangle2d(&pixel, left + i, y, left + i + 2, y + 2);
			draw_quad(&pixel, MAP_GREEN);
		}
		if (card)
			box.x0 += 17;
		menu_panel_label(&box, L"Installed", FALSE, alignment, 0.94f, MAP_GREEN);
	}
	else
	{
		size_text(map, size);
		menu_panel_label(&box, size, FALSE, alignment, 0.94f, MAP_LIGHT);
	}
}

static void byline(struct community_map const *map, wchar_t *author, short length)
{
	author[0] = 0;
	if (!map->author || !*map->author)
	{
		if (!map->installed)
			mods_wide_text(map->filename, author, length);
		return;
	}
	ustrcpy(author, L"by ");
	ustrncpy(author + 3, map->author, length - 4);
	author[length - 1] = 0;
}

static void map_facts(struct community_map const *map, rectangle2d panel)
{
	wchar_t last[68], version[12];
	wchar_t const *names[] = { L"Category", map->players ? L"Players" : map->version ? L"Version" : L"Game",
		L"Source", map->installed ? L"Installed in" : L"File size" };
	wchar_t const *values[] = { map->campaign == NONE ? L"Unknown" : map->campaign ? L"Campaign" : L"Multiplayer",
		map->players ? map->players : map->version ? version : L"Custom Edition",
		map_source(map), last };

	if (map->version)
		mods_wide_text(map->version, version, NUMBEROF(version));
	if (map->installed)
		mods_wide_text(*map->folder ? map->folder : "custom_maps", last, NUMBEROF(last));
	else
		size_text(map, last);
	mods_panel_facts(panel, names, values);
}

static wchar_t const *map_description(struct community_map const *map)
{
	struct browser_preview *entry = preview_for(map);

	if (map->other_version)
		return L"A different version is installed.";
	if (entry && *entry->description && (!map->installed || !*map->description))
		return entry->description;
	if (!*map->description)
		return map->installed ? custom_edition_maps_description(map->picture) : L"Halo Custom Edition map";
	return map->description;
}

static void map_preview(struct community_map const *map, rectangle2d panel, rectangle2d const *join)
{
	short style;
	wchar_t author[132];
	rectangle2d box = mods_preview_bounds(panel, &style);

	picture(map, box, style, join);
	byline(map, author, NUMBEROF(author));
	mods_preview_text(panel, style, map->name, author, map_description(map), FALSE);
	map_facts(map, panel);
}

static void map_card(struct community_map const *map, rectangle2d box, boolean selected)
{
	short x = box.x0, y = box.y0;
	wchar_t title[128], author[132];
	wchar_t const *rest;
	boolean paragraph;
	rectangle2d part;
	short style;

	part = mods_card_picture_bounds(box, &style);
	picture(map, part, style, NULL);
	rest = selection_line(map->name, title, TRUE, 138, 0.98f, &paragraph);
	set_rectangle2d(&part, x + 10, y + 126, box.x1 - 9, y + 146);
	menu_panel_name(&part, title, MENU_PANEL_LEFT, 0.98f, MAP_BLUE, TRUE, selected);
	offset_rectangle2d(&part, 0, 19);
	menu_panel_name(&part, rest, MENU_PANEL_LEFT, 0.98f, MAP_BLUE, TRUE, selected);
	offset_rectangle2d(&part, 0, 23);
	byline(map, author, NUMBEROF(author));
	menu_panel_text(&part, author, FALSE, FALSE, 0.88f, MAP_LIGHT);
	part.y0 = y + 195;
	part.y1 = part.y0 + 16;
	mods_lines(part, map_description(map), 4, selected ? MAP_LIGHT : 0xFF58B8FF, FALSE);
	part.y0 = y + 270;
	part.y1 = part.y0 + 18;
	menu_panel_text(&part, map_source(map), FALSE, FALSE, 0.9f, MAP_LIGHT);
	offset_rectangle2d(&part, 0, 19);
	state_text(map, part, TRUE);
}

static void map_row(struct community_map const *map, rectangle2d box, boolean strip, boolean selected)
{
	short x = box.x0, middle = (box.y0 + box.y1) / 2;
	rectangle2d part;

	if (strip)
	{
		boolean author = map->author && *map->author;
		boolean wrap = menu_panel_width(map->name, TRUE, 0.77f) > 189;
		short style;

		part = mods_row_picture_bounds(box, 94, &style);
		picture(map, part, style, NULL);
		set_rectangle2d(&part, x + 94, middle - 10, x + 283, middle + 10);
		if (author)
			offset_rectangle2d(&part, 0, -9);
		if (wrap)
		{
			boolean paragraph;
			wchar_t title[128];
			wchar_t const *rest = selection_line(map->name, title, TRUE, 189, 0.65f, &paragraph);

			if (*rest)
			{
				offset_rectangle2d(&part, 0, -6);
				menu_panel_name(&part, title, MENU_PANEL_LEFT, 0.65f, 0xFF58B8FF, FALSE, selected);
				offset_rectangle2d(&part, 0, 13);
				menu_panel_name(&part, rest, MENU_PANEL_LEFT, 0.65f, 0xFF58B8FF, FALSE, selected);
			}
			else
				menu_panel_name(&part, map->name, MENU_PANEL_LEFT, 0.73f, 0xFF58B8FF, FALSE, selected);
		}
		else
			menu_panel_name(&part, map->name, MENU_PANEL_LEFT, 0.77f, 0xFF58B8FF, FALSE, selected);
		if (author)
		{
			offset_rectangle2d(&part, 0, wrap ? 15 : 18);
			menu_panel_text(&part, map->author, FALSE, FALSE, 0.84f, MAP_LIGHT);
		}
	}
	else
	{
		set_rectangle2d(&part, x + 6, box.y0, x + 34, box.y1);
		menu_panel_text(&part, L"CE", TRUE, TRUE, 0.56f, 0xFF78BFFF);
		set_rectangle2d(&part, x + 75, box.y0, x + 298, box.y1);
		menu_panel_name(&part, map->name, MENU_PANEL_CENTER, 0.93f, MAP_BLUE, TRUE, selected);
	}
	set_rectangle2d(&part, x + 304, box.y0, x + 364, box.y1);
	state_text(map, part, FALSE);
}

static rectangle2d row_bounds(short row, short rows, point2d offset)
{
	short top, height;
	rectangle2d box;

	if (menu_xbox_selection())
	{
		menu_map_selection_bounds(TRUE, FALSE, row, &box);
		offset_rectangle2d(&box, offset.x, offset.y);
		return box;
	}
	top = rows == 5 ? 108 : 110;
	height = rows == 5 ? 52 : 25;
	top += (row * (394 - top - height) + (rows - 1) / 2) / (rows - 1);
	return mods_box(0, top, 373, top + height, offset);
}

static void map_list(point2d offset)
{
	struct community_catalogue const *catalogue = &browser.catalogue;
	short rows = menu_map_selection_rows();
	short first = community_first(catalogue, rows);
	short count = MIN(rows, catalogue->matches - first);
	rectangle2d panel = mods_box(387, 86, 640, 394, offset);
	rectangle2d arrows[2];
	short i;

	if (catalogue->matches > rows)
	{
		for (i = 0; i < 2; i++)
		{
			rectangle2d box;

			if (menu_xbox_selection())
			{
				menu_selection_arrow_bounds(i, &arrows[i]);
				offset_rectangle2d(&arrows[i], 0, -19);
				box = arrows[i];
				offset_rectangle2d(&box, offset.x, offset.y);
			}
			else
			{
				struct bitmap_data *arrow = menu_panel_bitmap(i ? "pc\\bitmaps\\arrow_sm_right" :
					"pc\\bitmaps\\arrow_sm_left", 0);
				rectangle2d source, glyph;
				short x = 576 + i * 35;

				box = mods_box(x, 448, x + 31, 476, offset);
				glyph = box;
				inset_rectangle2d(&glyph, 11, 8);
				set_rectangle2d(&source, 0, 0, 6, 11);
				if (arrow)
					draw_bitmap_in_rect(arrow, &glyph, &source, NULL, 0xFFFFFFFF, NULL, TRUE);
			}
			note_choice(box, offset, i ? NEXT_PAGE : PREVIOUS_PAGE);
		}
	}
	if (menu_xbox_selection())
		menu_selection_cards(catalogue->chosen - first, offset, count, catalogue->matches > rows ? arrows : NULL);
	else
		menu_panel_draw(&panel);
	for (i = 0; i < count; i++)
	{
		struct community_map const *map = catalogue->results[first + i];
		boolean selected = first + i == catalogue->chosen;
		rectangle2d box = row_bounds(i, rows, offset);

		note_choice(box, offset, first + i);
		if (menu_xbox_selection())
			map_card(map, box, selected);
		else
		{
			if (selected || rows == 5)
				menu_panel_draw(&box);
			if (selected)
			{
				menu_panel_join(&panel, box);
				map_preview(map, panel, &box);
			}
			map_row(map, box, rows == 5, selected);
		}
	}
}

static void action_button(struct widget_instance *list, short port, rectangle2d box, short button, wchar_t const *label,
	boolean focused, boolean enabled)
{
	if (enabled)
		ui_widget_port_button_target(list, &box, button);
	mods_panel_button(box, port, button, label, focused, enabled);
}

static char const *repository_status(void)
{
	if (browser.failed)
		return "List unavailable";
	if (browser.unsaved)
		return "Setting unsaved";
	switch (browser.state)
	{
	case REPOSITORY_LOADING: return "Loading...";
	case REPOSITORY_REFRESHING: return "Refreshing...";
	case REPOSITORY_LIVE: return "Live";
	case REPOSITORY_UNSAVED: return "List unsaved";
	case REPOSITORY_CACHED: return "Cached";
	case REPOSITORY_UNAVAILABLE: return "Unavailable";
	default: return browser.index ? "Cached" : "Offline";
	}
}

static void footer(struct widget_instance *list, point2d offset, short port)
{
	static short const left[] = { 0, 125, 399, 524 };
	static short const paired[][2] = { { 4, 96 }, { 96, 198 }, { 434, 550 }, { 550, 628 } };
	static short const edges[] = { 74, 196, 315, 469, 566 };
	static short const buttons[] = { _gamepad_analog_button_x, _gamepad_analog_button_y,
		_gamepad_analog_button_a, _gamepad_analog_button_b };
	struct community_map const *map = community_selected(&browser.catalogue);
	struct community_filter const *filter = &browser.filter;
	boolean filtered = filter->source || filter->show || filter->sort || filter->format;
	boolean cards = menu_xbox_selection();
	boolean paired_actions = menu_controller_navigation(port);
	wchar_t const *labels[] = { filtered ? L"FILTERS *" : L"FILTERS", *filter->query ? L"CLEAR" : L"SEARCH",
		!map && browser.catalogue.count ? L"RESET" : map && map->installed ? L"MANAGE" : L"DOWNLOAD", L"BACK" };
	rectangle2d box;
	short i;

	{
		wchar_t text[110];
		char status[108];

		if (browser.notice && system_milliseconds() - browser.notice_at >= 3000)
			browser.notice = 0;
		if (browser.notice == REMOVED_NOTICE)
			strcpy(status, "Map removed");
		else if (browser.notice == UNMANAGED_NOTICE)
			strcpy(status, cards ? "Cannot remove" : "Installed. Removal unavailable.");
		else if (browser.notice && cards)
			strcpy(status, "Installed");
		else if (browser.notice)
			snprintf(status, sizeof(status), "Installed in %s", *browser.destination ? browser.destination : "custom_maps");
		else if (cards)
			snprintf(status, sizeof(status), "%s", *filter->query ? filter->query : repository_status());
		else
			snprintf(status, sizeof(status), "%s    %d / %d    %s", repository_status(),
				map ? browser.catalogue.chosen + 1 : 0, browser.catalogue.matches,
				*filter->query ? filter->query : !browser.online ? "Go online in Filters" : "");
		mods_wide_text(status, text, NUMBEROF(text));
		box = cards ? mods_box(360, 450, 467, 475, offset) : mods_box(0, 449, 520, 475, offset);
		menu_panel_text(&box, text, FALSE, cards, 0.92f, MAP_LIGHT);
	}
	for (i = 0; i < 4; i++)
	{
		boolean enabled = i != 2 || browser.catalogue.count > 0;

		if (cards && !paired_actions)
		{
			boolean focus;

			box = mods_box(edges[i], 412, edges[i + 1], 443, offset);
			focus = enabled && mods_button_focus(box, FALSE);
			if (enabled)
				ui_widget_port_button_target(list, &box, buttons[i]);
			inset_rectangle2d(&box, 3, 0);
			menu_xbox_action(box, buttons[i], port, labels[i], focus, enabled ? 1.0f : 0.42f, MENU_PANEL_CENTER);
		}
		else
		{
			short column = i < 2 ? 1 - i : i;

			box = paired_actions ? mods_box(paired[column][0], 415, paired[column][1], 440, offset) :
				mods_box(left[column], 415, left[column] + 116, 440, offset);
			action_button(list, port, box, buttons[i], labels[i], i == 2, enabled);
		}
	}
	if (cards || paired_actions)
	{
		box = paired_actions ? mods_box(262, 415, 378, 440, offset) : mods_box(471, 450, 580, 475, offset);
		action_button(list, port, box, _gamepad_binary_button_start, L"DETAILS", FALSE, map != NULL);
	}
}

static void no_maps(point2d offset, short port)
{
	rectangle2d box = mods_box(35, 185, 605, 218, offset);
	boolean empty = !browser.catalogue.count;
	boolean missing = browser.index &&
		((browser.filter.source == browser.archive && !(browser.index->supplements & (1 << MAP_ARCHIVE))) ||
		(browser.filter.source == browser.halonet && !(browser.index->supplements & (1 << MAP_HALONET))));

	menu_panel_name(&box, browser.failed ? L"Cannot open the map list" :
		browser.state == REPOSITORY_LOADING ? L"Retrieving catalogue..." : empty ? L"No community maps available" :
		L"No maps found", MENU_PANEL_CENTER, 1.0f, MAP_BLUE, FALSE, FALSE);
	offset_rectangle2d(&box, 0, 30);
	menu_panel_text(&box, missing ? L"No listings from this source. Try All sources." :
		!halo_custom_edition_tag_cache() ? L"Enable Custom Edition to browse installed maps." :
		browser.state == REPOSITORY_UNAVAILABLE ? L"Repository unavailable. Reopen Mods to retry." :
		empty && !browser.online ? L"Open Filters to browse all sources online." :
		empty ? L"Looking for maps..." :
		L"Try a different name or reset the filters.", FALSE, TRUE, 1.0f, MAP_LIGHT);
	if (!empty)
	{
		box = mods_box(246, 260, 394, 285, offset);
		note_choice(box, offset, RESET_FILTERS);
		mods_panel_button(box, port, _gamepad_analog_button_a, L"RESET FILTERS", TRUE, TRUE);
	}
}

/* ---------- dialogs */

static void option_row(point2d offset, short y, short option, wchar_t const *name, wchar_t const *value)
{
	boolean destination = browser.dialog == DOWNLOAD;
	rectangle2d box = destination ? mods_box(138, y, 502, y + 31, offset) : mods_box(166, y, 474, y + 31, offset);
	boolean selected = mods_button_focus(box, browser.option == option);

	note_choice(box, offset, option);
	if (selected)
		menu_panel_draw(&box);
	box.x0 += 10;
	box.x1 = box.x0 + (destination ? 62 : 82);
	menu_panel_text(&box, name, FALSE, FALSE, 0.94f, MAP_LIGHT);
	box.x0 = box.x1;
	box.x1 = offset.x + (destination ? 477 : 449);
	if (destination && menu_panel_width(value, TRUE, 0.57f) > box.x1 - box.x0)
	{
		wchar_t suffix[96] = L"...";
		wchar_t const *end = value;
		short width = box.x1 - box.x0 - menu_panel_width(suffix, TRUE, 0.68f);

		while (*end && menu_panel_width(end, TRUE, 0.68f) > width)
			end++;
		ustrcat(suffix, end);
		menu_panel_name(&box, suffix, MENU_PANEL_RIGHT, 0.78f, MAP_BLUE, FALSE, selected);
	}
	else
		menu_panel_name(&box, value, MENU_PANEL_RIGHT, 0.78f, MAP_BLUE, FALSE, selected);
	box.x0 = box.x1;
	box.x1 += 20;
	menu_panel_text(&box, L">", FALSE, TRUE, 1.0f, MAP_LIGHT);
}

static void filters_dialog(point2d offset, short port)
{
	static wchar_t const *const states[] = { L"All maps", L"Available", L"Installed" };
	static wchar_t const *const formats[] = { L"All", L"CE detected", L"Unverified" };
	static wchar_t const *const sorts[] = { L"Default", L"Name", L"Smallest first" };
	static wchar_t const *const actions[] = { L"RESET", L"OK", L"CANCEL" };
	static short const buttons[] = { _gamepad_analog_button_y, _gamepad_analog_button_x, _gamepad_analog_button_b };
	struct community_filter const *draft = &browser.draft;
	short i;

	option_row(offset, 124, ONLINE, L"Catalogue", browser.draft_online ? L"Online" : L"Offline");
	option_row(offset, 160, SOURCE, L"Source", draft->source ? browser.catalogue.sources[draft->source].name : L"All sources");
	option_row(offset, 196, SHOW, L"Show", states[draft->show]);
	option_row(offset, 232, FORMAT, L"Format", formats[draft->format]);
	option_row(offset, 268, SORT, L"Sort by", sorts[draft->sort]);
	{
		rectangle2d note = mods_box(151, 305, 489, 337, offset);

		menu_panel_text(&note, browser.draft_online ? L"FractumSeraph, HaloMaps and HaloNet." :
			L"Use installed maps and the cached list.", FALSE, TRUE, 0.90f, MAP_LIGHT);
	}
	for (i = 0; i < 3; i++)
	{
		rectangle2d box = mods_box(166 + i * 105, 347, 264 + i * 105, 372, offset);

		note_choice(box, offset, DEFAULTS + i);
		mods_panel_button(box, port, buttons[i], actions[i], browser.option == DEFAULTS + i, TRUE);
	}
}

static void search_dialog(struct widget_instance *list, point2d offset, short port)
{
	char const *value = mods_search_field(list, browser.filter.query, COMMUNITY_QUERY_LENGTH);
	wchar_t text[COMMUNITY_QUERY_LENGTH + 3];
	short top = browser.keyboard ? 125 : 187;
	rectangle2d box = mods_box(166, top, 474, top + 23, offset);

	menu_panel_text(&box, browser.keyboard && menu_button_glyph_keyboard_active(port) ?
		L"Enter to search, Backspace to erase" : L"Map name, file name or author", FALSE, TRUE, 1.0f, MAP_LIGHT);
	box = mods_box(166, top + 30, 474, top + 67, offset);
	menu_panel_draw(&box);
	mods_wide_text(value, text, NUMBEROF(text));
	ustrcat(text, L"_");
	inset_rectangle2d(&box, 10, 0);
	{
		wchar_t const *visible = text;

		while (visible[1] && menu_panel_width(visible, FALSE, 1.0f) > box.x1 - box.x0)
			visible++;
		menu_panel_text(&box, visible, FALSE, FALSE, 1.0f, 0xFFFFFFFF);
	}
	if (browser.keyboard)
	{
		short i;

		for (i = 0; i < 40; i++)
		{
			wchar_t label[2] = { search_keys[i], 0 };
			short x = 166 + i % 10 * 31, y = 200 + i / 10 * 27;

			box = mods_box(x, y, x + 29, y + 26, offset);
			note_choice(box, offset, i);
			if (browser.key == i)
				menu_panel_draw(&box);
			menu_panel_name(&box, i == 39 ? L"SP" : label, MENU_PANEL_CENTER, 0.82f, MAP_BLUE, FALSE, i == browser.key);
		}
		for (i = 0; i < 3; i++)
		{
			static short const edges[] = { 155, 253, 360, 485 };
			static short const buttons[] = { _gamepad_analog_button_a, _gamepad_analog_button_x, _gamepad_analog_button_y };
			static wchar_t const *const actions[] = { L"TYPE", L"ERASE", L"SEARCH" };

			box = mods_box(edges[i], 310, edges[i + 1], 337, offset);
			ui_widget_port_button_target(list, &box, buttons[i]);
			if (menu_controller_navigation(port) || menu_button_glyph_keyboard_active(port))
			{
				inset_rectangle2d(&box, 3, 1);
				mods_panel_button(box, port, buttons[i], actions[i], FALSE, TRUE);
			}
			else
				menu_xbox_prompt(box, buttons[i], port, actions[i], FALSE, 1.0f, MENU_PANEL_CENTER);
		}
	}
	top = browser.keyboard ? 347 : 313;
	if (browser.keyboard && menu_controller_navigation(port))
		box = mods_box(262, top, 378, top + 25, offset);
	else
	{
		box = mods_box(190, top, 306, top + 25, offset);
		action_button(list, port, box, _gamepad_binary_button_start, L"SEARCH", TRUE, TRUE);
		offset_rectangle2d(&box, 144, 0);
	}
	action_button(list, port, box, _gamepad_analog_button_b, L"CANCEL", FALSE, TRUE);
}

static wchar_t const *map_status(struct community_map const *map)
{
	if (!halo_custom_edition_tag_cache())
		return L"Custom Edition is disabled.";
	if (!map->installed)
		return browser.problem ? browser.problem : L"Signed list. File checked before install.";
	switch (browser.missing)
	{
	case _resource_map_bitmaps: return L"Missing bitmaps.map";
	case _resource_map_sounds: return L"Missing sounds.map";
	case _resource_map_locale: return L"Missing loc.map";
	default: return L"Installed";
	}
}

static void remove_buttons(struct widget_instance *list, short port, point2d offset, short y, wchar_t const *back)
{
	short i;

	for (i = 0; i < 2; i++)
	{
		short button = i ? _gamepad_analog_button_b : _gamepad_analog_button_a;
		wchar_t const *label = i ? back : L"REMOVE";
		rectangle2d box = mods_box(181 + i * 144, y, 315 + i * 144, y + 25, offset);
		boolean focus = mods_button_focus(box, !i);

		if (i)
			ui_widget_port_button_target(list, &box, button);
		else
			note_choice(box, offset, REMOVE_MAP);
		if (menu_xbox_selection())
		{
			if (menu_xbox_action(box, button, port, label, focus, 1.0f, MENU_PANEL_CENTER))
				continue;
		}
		else if ((menu_controller_navigation(port) || !menu_button_glyph_keyboard_active(port)) &&
			menu_controller_caption(box, button, port, label, focus, 1.0f))
			continue;
		menu_panel_action(&box, button, port, label, focus);
	}
}

/* Show both ends of long names. Two files can differ only in the last
few characters, which the usual one-line labels may omit. */
static void map_file_name(point2d offset, short middle, char const *name, unsigned long color)
{
	wchar_t text[96];
	rectangle2d box = mods_box(138, middle - 11, 502, middle + 11, offset);
	short length = 0;

	mods_wide_text(name, text, NUMBEROF(text));
	while (text[length])
		length++;
	if (length > 32)
	{
		short split = length / 2;
		wchar_t saved = text[split];

		text[split] = 0;
		offset_rectangle2d(&box, 0, -10);
		menu_panel_text(&box, text, FALSE, TRUE, 0.88f, color);
		text[split] = saved;
		offset_rectangle2d(&box, 0, 20);
		menu_panel_text(&box, text + split, FALSE, TRUE, 0.88f, color);
	}
	else
		menu_panel_text(&box, text, FALSE, TRUE, 0.96f, color);
}

static void removal_dialog(struct widget_instance *list, short port, point2d offset)
{
	struct community_map const *local = managed_map();
	rectangle2d box = mods_box(139, 146, 501, 174, offset);
	char folder[88];

	if (browser.dialog == REMOVE_MAP && local)
	{
		menu_panel_text(&box, L"Remove this file from your library?", FALSE, TRUE, 1.0f, MAP_LIGHT);
		snprintf(folder, sizeof(folder), "custom_maps%s%s", *local->folder ? " / " : "", local->folder);
		map_file_name(offset, 204, folder, MAP_LIGHT);
		map_file_name(offset, 248, local->filename, 0xFFFFFFFF);
		box = mods_box(139, 280, 501, 305, offset);
		menu_panel_text(&box, L"Other installs using this folder", FALSE, TRUE, 0.94f, MAP_LIGHT);
		offset_rectangle2d(&box, 0, 22);
		menu_panel_text(&box, L"will lose access to this map.", FALSE, TRUE, 0.94f, MAP_LIGHT);
		remove_buttons(list, port, offset, 350, L"CANCEL");
	}
	else
	{
		boolean checking = browser.dialog == CHECK_REMOVE;

		if (local)
			map_file_name(offset, 201, local->filename, 0xFFFFFFFF);
		box = mods_box(157, 228, 483, 266, offset);
		menu_panel_text(&box, checking ? L"Checking the installed file..." : browser.problem,
			FALSE, TRUE, 0.95f, MAP_LIGHT);
		box = mods_box(262, 286, 378, 311, offset);
		action_button(list, port, box, _gamepad_analog_button_b, checking ? L"CANCEL" : L"BACK", TRUE, TRUE);
	}
}

static void map_dialog(struct widget_instance *list, short port, point2d offset, struct community_map const *map)
{
	rectangle2d box = mods_box(166, 167, 474, 194, offset);
	wchar_t size[32];
	wchar_t folder[90];
	char path[88];

	if (browser.dialog == DOWNLOAD && map->listing)
	{
		offset_rectangle2d(&box, 0, -48);
		map_file_name(offset, 169, map->listing->filename, 0xFFFFFFFF);
	}
	menu_panel_name(&box, map->name, MENU_PANEL_CENTER, 0.96f, MAP_BLUE, FALSE, FALSE);
	box = mods_box(166, 196, 474, 223, offset);
	menu_panel_text(&box, map->installed ? map_source(map) :
		browser.dialog == DOWNLOAD && !browser.problem && !*browser.urls.url[MAP_DIRECT] ?
		L"HaloNet (HAC2)" : map_repository_provider.name, FALSE, TRUE, 0.95f, MAP_LIGHT);
	size_text(map, size);
	offset_rectangle2d(&box, 0, 22);
	if (map->version && *map->version)
	{
		snprintf(path, sizeof(path), "Version %s", map->version);
		mods_wide_text(path, folder, NUMBEROF(folder));
		box.x1 -= 103;
		menu_panel_text(&box, folder, FALSE, FALSE, 0.94f, MAP_LIGHT);
		box.x0 = box.x1;
		box.x1 += 103;
		menu_panel_label(&box, size, FALSE, MENU_PANEL_RIGHT, 0.94f, MAP_LIGHT);
	}
	else
		menu_panel_text(&box, size, FALSE, TRUE, 0.94f, MAP_LIGHT);
	if (map->installed)
	{
		mods_wide_text(*map->folder ? map->folder : "custom_maps", folder, NUMBEROF(folder));
		box = mods_box(166, 245, 474, 276, offset);
		menu_panel_text(&box, L"Installed in", FALSE, FALSE, 0.9f, MAP_LIGHT);
		box.x0 += 90;
		menu_panel_label(&box, folder, FALSE, MENU_PANEL_RIGHT, 0.98f, 0xFFFFFFFF);
	}
	else
	{
		snprintf(path, sizeof(path), "custom_maps%s%s", browser.destination[0] ? " / " : "", browser.destination);
		mods_wide_text(path, folder, NUMBEROF(folder));
		option_row(offset, 245, 0, L"Save to", folder);
	}
	box = mods_box(161, 279, 479, 300, offset);
	menu_panel_text(&box, map_status(map), FALSE, TRUE, 0.92f, MAP_LIGHT);
	if (browser.dialog == MANAGE && browser.removable)
		remove_buttons(list, port, offset, 313, L"BACK");
	else if (browser.dialog == DOWNLOAD && !browser.problem)
	{
		box = mods_box(181, 313, 315, 338, offset);
		action_button(list, port, box, _gamepad_analog_button_a, L"DOWNLOAD", TRUE, TRUE);
		box = mods_box(325, 313, 459, 338, offset);
		action_button(list, port, box, _gamepad_analog_button_b, L"CANCEL", FALSE, TRUE);
	}
	else
	{
		box = mods_box(262, 313, 378, 338, offset);
		action_button(list, port, box, _gamepad_analog_button_b, L"BACK", TRUE, TRUE);
	}
}

static void progress_bar(rectangle2d box, unsigned long received, unsigned long total)
{
	static unsigned long const colors[] = { 0xFF9FEDFF, 0xFF7BDEFF, 0xFF5ACFFF, 0xFF34BAFF, 0xFF14A6FF, 0xFF008EFF };
	static short const inset[] = { 3, 1, 1, 0, 0, 1, 1, 3 };
	short end = box.x0 + 1 + (short)((unsigned long long)received * (box.x1 - box.x0 - 2) / total);
	short y;

	if (end > box.x0 + 1)
	{
		rectangle2d glow;

		for (y = 3; y > 0; y--)
		{
			set_rectangle2d(&glow, box.x0 - y, box.y0 - y, end + y, box.y1 + y);
			draw_quad(&glow, 0x1528D4FF);
		}
	}
	for (y = 0; y < NUMBEROF(inset); y++)
	{
		rectangle2d line;

		set_rectangle2d(&line, box.x0 + inset[y], box.y0 + y, box.x1 - inset[y], box.y0 + y + 1);
		draw_quad(&line, 0xFF4FB6FF);
		if (y && y < NUMBEROF(inset) - 1)
		{
			short edge = y == 1 || y == 6 ? 3 : 1;

			line.x0 += edge;
			line.x1 -= edge;
			draw_quad(&line, 0xFF011427);
			if (end > line.x0)
			{
				if (end < line.x1)
					line.x1 = end;
				draw_quad(&line, colors[y - 1]);
			}
		}
	}
}

static void download_progress(point2d offset, struct map_download const *download, unsigned long total)
{
	static wchar_t const *const sources[] =
	{
		L"FractumSeraph", L"HaloNet (HAC2)", L"HaloNet - Mirror 2", L"HaloNet - Mirror 1"
	};
	rectangle2d box;
	wchar_t text[48];
	char value[48];
	unsigned long received = download->received;
	unsigned long done = (received + 50000) / 100000, mb = (total + 50000) / 100000;
	unsigned long percent = (unsigned long)((unsigned long long)received * 100 / total);

	box = mods_box(158, 198, 482, 222, offset);
	menu_panel_text(&box, sources[download->source], FALSE, TRUE, 0.94f, MAP_LIGHT);
	box = mods_box(174, 231, 466, 239, offset);
	progress_bar(box, received, total);
	box = mods_box(174, 245, 466, 272, offset);
	snprintf(value, sizeof(value), "%lu.%lu / %lu.%lu MB", done / 10, done % 10, mb / 10, mb % 10);
	mods_wide_text(value, text, NUMBEROF(text));
	menu_panel_text(&box, text, FALSE, FALSE, 0.96f, MAP_LIGHT);
	snprintf(value, sizeof(value), "%lu%%", percent);
	mods_wide_text(value, text, NUMBEROF(text));
	menu_panel_label(&box, text, FALSE, MENU_PANEL_RIGHT, 0.96f, MAP_LIGHT);
}

static void transfer_dialog(struct widget_instance *list, short port, point2d offset, struct community_map const *map)
{
	rectangle2d box = mods_box(166, 170, 474, 198, offset);
	boolean failed = browser.dialog == FAILED;

	menu_panel_name(&box, map->name, MENU_PANEL_CENTER, 0.96f, MAP_BLUE, FALSE, FALSE);
	if (failed)
	{
		box = mods_box(158, 222, 482, 254, offset);
		menu_panel_name(&box, browser.problem, MENU_PANEL_CENTER, 0.87f, MAP_LIGHT, FALSE, FALSE);
	}
	else
		download_progress(offset, &browser.download, map->bytes);
	box = mods_box(262, 288, 378, 313, offset);
	action_button(list, port, box, _gamepad_analog_button_b, failed ? L"BACK" : L"CANCEL", TRUE, TRUE);
}

void menu_community_join_draw(struct widget_instance *widget, point2d offset, short port)
{
	struct community_join_view const *view = map_share_community_view();
	boolean active = view->transfer != MAP_DOWNLOAD_IDLE;
	short first_y = view->resources ? 294 : 270;
	short host_y = view->problem ? first_y : first_y + 32;
	short cancel_y = active ? 300 : host_y + 32;
	rectangle2d box;
	wchar_t const *title = !active ? L"DOWNLOAD MAP" :
		view->transfer == MAP_DOWNLOAD_CHECKING ? L"VERIFYING" :
		view->transfer == MAP_DOWNLOAD_EXTRACTING ? L"EXTRACTING" :
		view->progress.received ? L"DOWNLOADING" : L"CONNECTING";

	/* (the choices and the transfer progress share the same centre) */
	offset.y -= (cancel_y - 300) / 2;
	box = mods_box(108, 108, 532, cancel_y + 52, offset);
	menu_panel_draw(&box);
	box = mods_box(128, 120, 512, 150, offset);
	menu_panel_name(&box, title, MENU_PANEL_CENTER, 1.0f, MAP_BLUE, FALSE, FALSE);
	map_file_name(offset, 174, view->filename, 0xFFFFFFFF);
	if (active)
	{
		download_progress(offset, &view->progress, view->bytes);
		box = mods_box(262, 300, 378, 326, offset);
	}
	else
	{
		unsigned long mb = (view->bytes + 50000) / 100000;
		char value[48];
		wchar_t text[48];

		snprintf(value, sizeof(value), "%lu.%lu MB", mb / 10, mb % 10);
		mods_wide_text(value, text, NUMBEROF(text));
		box = mods_box(128, 195, 512, 218, offset);
		menu_panel_text(&box, text, FALSE, TRUE, 0.95f, MAP_LIGHT);
		box = mods_box(121, 229, 519, 254, offset);
		menu_panel_name(&box, view->problem ? view->problem : view->available ?
			L"Choose a download source to join the game." : L"Checking Community Maps...",
			MENU_PANEL_CENTER, 0.9f, MAP_LIGHT, FALSE, FALSE);
		if (view->resources)
		{
			offset_rectangle2d(&box, 0, 23);
			menu_panel_text(&box, L"The host supplies missing resource maps.", FALSE, TRUE, 0.87f, MAP_LIGHT);
		}
		if (!view->problem)
		{
			short half_width = menu_controller_navigation(port) ? 86 : 76;

			box = mods_box(320 - half_width, first_y, 320 + half_width, first_y + 26, offset);
			action_button(widget, port, box, _gamepad_analog_button_a, L"COMMUNITY MAPS", TRUE, view->available);
		}
		box = mods_box(266, host_y, 374, host_y + 26, offset);
		action_button(widget, port, box, _gamepad_analog_button_x, L"HOST", !view->available, TRUE);
		offset_rectangle2d(&box, 0, 32);
	}
	action_button(widget, port, box, _gamepad_analog_button_b, L"CANCEL", active, TRUE);
}

void menu_community_draw(struct widget_instance *list, point2d offset, short port)
{
	static wchar_t const *const titles[] = { L"", L"SEARCH COMMUNITY MAPS", L"FILTERS", L"DETAILS",
		L"DOWNLOAD MAP", L"MANAGE MAP", L"DOWNLOADING", L"VERIFYING", L"DOWNLOAD FAILED",
		L"REMOVE MAP", L"VERIFYING MAP", L"REMOVAL FAILED", L"EXTRACTING", L"INSTALLING", L"MAP SAVED" };
	struct community_map const *map;
	rectangle2d box;

	if (browser.dialog == CHECK_REMOVE)
		update_removal();
	else if (transfer_open())
		update_download();
	else if (!menu_community_dialog())
		repository_update();
	map = community_selected(&browser.catalogue);
	if (browser.dialog == BROWSE || browser.dialog == DETAILS || browser.dialog == DOWNLOAD || transfer_open())
		visible_previews(map);
	browser.targets = 0;
	if (!menu_community_dialog())
	{
		if (map)
			map_list(offset);
		else
			no_maps(offset, port);
		footer(list, offset, port);
		return;
	}
	if (browser.dialog == DETAILS && map)
	{
		box = mods_box(170, 86, 470, 394, offset);
		menu_panel_draw(&box);
		map_preview(map, box, NULL);
		box = mods_box(456, 415, 584, 440, offset);
		action_button(list, port, box, _gamepad_analog_button_b, L"BACK", TRUE, TRUE);
		return;
	}
	if (browser.dialog == SEARCH && menu_controller_navigation(port))
		browser.keyboard = TRUE;
	box = browser.dialog == FILTERS || browser.keyboard ? mods_box(146, 79, 494, 391, offset) :
		browser.dialog == DOWNLOAD ? mods_box(122, 76, 518, 357, offset) :
		browser.dialog == REMOVE_MAP ? mods_box(122, 94, 518, 393, offset) :
		browser.dialog == CHECK_REMOVE || browser.dialog == REMOVE_FAILED || browser.dialog == SAVED ? mods_box(146, 126, 494, 330, offset) :
		transfer_open() || browser.dialog == FAILED ? mods_box(146, 126, 494, 334, offset) :
		mods_box(146, 119, 494, 357, offset);
	menu_panel_draw(&box);
	box = mods_box(158, box.y0 + 12 - offset.y, 482, box.y0 + 40 - offset.y, offset);
	menu_panel_name(&box, browser.dialog == DOWNLOADING && !browser.download.received ?
		L"CONNECTING" : titles[browser.dialog], MENU_PANEL_CENTER, 0.95f, MAP_BLUE, FALSE, FALSE);
	if (browser.dialog == FILTERS)
		filters_dialog(offset, port);
	else if (browser.dialog == SEARCH)
		search_dialog(list, offset, port);
	else if (browser.dialog == REMOVE_MAP || browser.dialog == CHECK_REMOVE || browser.dialog == REMOVE_FAILED)
		removal_dialog(list, port, offset);
	else if (browser.dialog == SAVED)
	{
		map_file_name(offset, 201, tag_name_strip_path(browser.download.destination), 0xFFFFFFFF);
		box = mods_box(157, 228, 483, 266, offset);
		menu_panel_text(&box, L"Missing from list. Reopen Mods.", FALSE, TRUE, 0.95f, MAP_LIGHT);
		box = mods_box(262, 286, 378, 311, offset);
		action_button(list, port, box, _gamepad_analog_button_b, L"BACK", TRUE, TRUE);
	}
	else if (map && (transfer_open() || browser.dialog == FAILED))
		transfer_dialog(list, port, offset, map);
	else if (map)
		map_dialog(list, port, offset, map);
}
