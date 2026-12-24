/*
CUSTOM_EDITION_FOLDERS.H

The maps one folder down in custom_maps. Only the file's name belongs
to the level name. The menus and the dedicated server look up the same
copy even when the file system lists the folders in another order.
*/

#ifndef __CUSTOM_EDITION_FOLDERS_H
#define __CUSTOM_EDITION_FOLDERS_H

/* The game engine keeps 63 characters of a level name (game_engine.c,
struct game_engine_stage). The prefix keeps a map named like an Xbox
level apart from it in the menus, the loader and network games. */
#define CUSTOM_EDITION_LEVEL_NAME_PREFIX "custom_maps\\"
#define CUSTOM_EDITION_MAXIMUM_LEVEL_NAME_LENGTH 63
#define CUSTOM_EDITION_FOLDER_SIZE 64

struct custom_edition_folder_map
{
	char folder[CUSTOM_EDITION_FOLDER_SIZE];
	char name[CUSTOM_EDITION_MAXIMUM_LEVEL_NAME_LENGTH + 2 - sizeof(CUSTOM_EDITION_LEVEL_NAME_PREFIX)];
};

struct custom_edition_folders
{
	struct custom_edition_folder_map *maps;
	int count;
};

void custom_edition_folders_read(struct custom_edition_folders *folders, const char *root);
void custom_edition_folders_free(struct custom_edition_folders *folders);
int custom_edition_folder_find(const struct custom_edition_folders *folders, const char *name);

#endif
