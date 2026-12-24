/*
CUSTOM_EDITION_FOLDERS.C

Read the player's folders once per map list. Loose maps and the installed
game's maps have their own searches, before and after these respectively.
*/

#include "custom_edition_folders.h"
#include "posix.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXIMUM_CUSTOM_EDITION_FOLDER_MAPS 16384

static int compare_names(const char *a, const char *b)
{
	while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b))
	{
		a++;
		b++;
	}
	return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int compare_maps(const void *left, const void *right)
{
	const struct custom_edition_folder_map *a = left, *b = right;
	int order = compare_names(a->name, b->name);

	if (!order)
		order = compare_names(a->folder, b->folder);
	if (!order)
		order = strcmp(a->folder, b->folder);
	return order ? order : strcmp(a->name, b->name);
}

int custom_edition_folder_find(const struct custom_edition_folders *folders, const char *name)
{
	int first = 0, end = folders->count;

	while (first < end)
	{
		int middle = first + (end - first) / 2;

		if (compare_names(folders->maps[middle].name, name) < 0)
			first = middle + 1;
		else
			end = middle;
	}
	return first < folders->count && !compare_names(folders->maps[first].name, name) ? first : -1;
}

static int map_component(const char *name)
{
	size_t length = strlen(name);

	return length && name[length - 1] != '.' && name[length - 1] != ' ' &&
		!strpbrk(name, "\\/:*?\"<>|\r\n\t");
}

void custom_edition_folders_read(struct custom_edition_folders *folders, const char *root)
{
	void *directory = posix_directory_open(root);
	char folder[CUSTOM_EDITION_FOLDER_SIZE];
	int capacity = 0;

	folders->maps = NULL;
	folders->count = 0;
	if (!directory)
		return;
	while (posix_directory_next(directory, folder, sizeof(folder)))
	{
		char path[1280];
		char name[sizeof(folders->maps->name) + 4];
		void *files;
		int length;

		if (!map_component(folder))
			continue;
		length = snprintf(path, sizeof(path), "%s/%s", root, folder);
		if (length < 0 || (size_t)length + sizeof(name) + 1 > sizeof(path) || !posix_plain_entry(path, 1))
			continue;
		files = posix_directory_open(path);
		if (!files)
			continue;
		while (posix_directory_next(files, name, sizeof(name)))
		{
			struct custom_edition_folder_map *map;
			char *extension = strrchr(name, '.');

			if (!extension || compare_names(extension, ".map"))
				continue;
			path[length] = '/';
			strcpy(path + length + 1, name);
			*extension = 0;
			if (!map_component(name) || !compare_names(name, "bitmaps") || !compare_names(name, "sounds") ||
				!compare_names(name, "loc") || !compare_names(name, "ui") || !posix_plain_entry(path, 0))
				continue;
			if (folders->count == capacity)
			{
				if (capacity == MAXIMUM_CUSTOM_EDITION_FOLDER_MAPS)
				{
					fprintf(stderr, "Custom Edition: listing only the first %d maps in folders under %s\n",
						capacity, root);
					posix_directory_close(files);
					goto done;
				}
				capacity = capacity ? capacity * 2 : 64;
				map = realloc(folders->maps, capacity * sizeof(*map));
				if (!map)
				{
					posix_directory_close(files);
					posix_directory_close(directory);
					custom_edition_folders_free(folders);
					return;
				}
				folders->maps = map;
			}
			map = &folders->maps[folders->count++];
			strcpy(map->folder, folder);
			strcpy(map->name, name);
		}
		posix_directory_close(files);
	}
done:
	posix_directory_close(directory);
	if (folders->count)
		qsort(folders->maps, folders->count, sizeof(*folders->maps), compare_maps);
}

void custom_edition_folders_free(struct custom_edition_folders *folders)
{
	free(folders->maps);
	folders->maps = NULL;
	folders->count = 0;
}
