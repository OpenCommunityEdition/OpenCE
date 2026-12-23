/*
MAP_DOWNLOAD.C

Receive one bounded HTTPS range at a time. Nothing in a worker points
into the menu's catalogue. A cancelled worker owns its partial file
until the outstanding request returns.
*/

#include "map_download.h"
#include "master_list.h"
#include "platform.h"
#include "posix.h"
#include "custom_edition_folders.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct
{
	pthread_mutex_t lock;
	int state, cancelled;
	struct map_download progress;
	struct map_listing listing;
	struct posix_file_information written;
	char url[MAP_REPOSITORY_URL_SIZE];
	char root[1024], directory[1024], part[1024], final[1024];
} transfer = { PTHREAD_MUTEX_INITIALIZER };

static int active(unsigned long unused)
{
	int running;

	pthread_mutex_lock(&transfer.lock);
	running = !transfer.cancelled;
	pthread_mutex_unlock(&transfer.lock);
	return running;
}

/* Recheck the staged file on the menu thread in case a shared folder
changed between verification and publication. */
static int unchanged(void)
{
	struct posix_file_information info;

	return posix_plain_entry(transfer.part, 0) && !posix_stat(transfer.part, &info) &&
		!info.size_high && info.size_low == transfer.listing.bytes &&
		info.modification_seconds == transfer.written.modification_seconds &&
		info.modification_nanoseconds == transfer.written.modification_nanoseconds &&
		info.creation_seconds == transfer.written.creation_seconds &&
		info.creation_nanoseconds == transfer.written.creation_nanoseconds;
}

static int available(void)
{
	char name[256], path[1024], sidecar[64];

	if (!posix_plain_entry(transfer.root, 1) || !posix_plain_entry(transfer.directory, 1))
		return MAP_DOWNLOAD_STORAGE;
	strcpy(sidecar, transfer.listing.filename);
	strcpy(sidecar + strlen(sidecar) - 4, ".txt");
	if (posix_find_entry_case_insensitive(transfer.directory, transfer.listing.filename, name, sizeof(name)) ||
		posix_find_entry_case_insensitive(transfer.directory, sidecar, name, sizeof(name)))
		return MAP_DOWNLOAD_CONFLICT;
	if (posix_find_entry_case_insensitive(transfer.directory, "downloaded_maps.txt", name, sizeof(name)))
	{
		snprintf(path, sizeof(path), "%s/%s", transfer.directory, name);
		if (!posix_plain_entry(path, 0))
			return MAP_DOWNLOAD_STORAGE;
	}
	return MAP_DOWNLOAD_READY;
}

static int receive_map(FILE *file)
{
	enum { RANGE_BYTES = 2 * 1024 * 1024 };
	unsigned long received = 0;

	while (received < transfer.listing.bytes && active(0))
	{
		unsigned long left = transfer.listing.bytes - received;
		int length = (int)(left < RANGE_BYTES ? left : RANGE_BYTES);
		char *body;
		size_t written;

		if (!platform_https_range(transfer.url, received, length, &body))
			return MAP_DOWNLOAD_NETWORK;
		if (!active(0))
		{
			free(body);
			return MAP_DOWNLOAD_IDLE;
		}
		written = fwrite(body, 1, length, file);
		free(body);
		if (written != (size_t)length)
			return MAP_DOWNLOAD_STORAGE;
		received += length;
		pthread_mutex_lock(&transfer.lock);
		transfer.progress.received = received;
		pthread_mutex_unlock(&transfer.lock);
	}
	return received == transfer.listing.bytes ? MAP_DOWNLOAD_CHECKING : MAP_DOWNLOAD_IDLE;
}

static void discard_part(void)
{
	if (posix_plain_entry(transfer.root, 1) && posix_plain_entry(transfer.directory, 1) &&
		posix_plain_entry(transfer.part, 0))
		remove(transfer.part);
}

static void *download_thread(void *unused)
{
	FILE *file = fopen(transfer.part, "wbx");
	int created = file != NULL, state = MAP_DOWNLOAD_STORAGE;

	if (file)
	{
		state = receive_map(file);
		if (fclose(file) || posix_stat(transfer.part, &transfer.written))
			state = MAP_DOWNLOAD_STORAGE;
		if (state == MAP_DOWNLOAD_CHECKING)
		{
			char digest[65];

			pthread_mutex_lock(&transfer.lock);
			transfer.state = MAP_DOWNLOAD_CHECKING;
			pthread_mutex_unlock(&transfer.lock);
			map_repository_file_digest(transfer.part, transfer.listing.bytes, digest, active, 0);
			if (!*digest)
				state = MAP_DOWNLOAD_STORAGE;
			else
				state = map_listing_matches(&transfer.listing, transfer.progress.received, digest) ?
					MAP_DOWNLOAD_READY : MAP_DOWNLOAD_MISMATCH;
			if (state == MAP_DOWNLOAD_MISMATCH && active(0))
				platform_log("community maps: %s expected %.16s, read %.16s", transfer.listing.filename,
					transfer.listing.digest, digest);
		}
	}
	pthread_mutex_lock(&transfer.lock);
	if (transfer.cancelled)
		state = MAP_DOWNLOAD_IDLE;
	if (created && state != MAP_DOWNLOAD_READY)
		discard_part();
	transfer.state = state;
	pthread_mutex_unlock(&transfer.lock);
	return NULL;
}

static int prepare_folder(char const *root, char const *folder)
{
	struct map_download *paths = &transfer.progress;
	char directory[128];
	size_t length = strlen(folder);
	posix_ulong low, high, total_low, total_high;

	if (length >= CUSTOM_EDITION_FOLDER_SIZE || strpbrk(folder, "\\/:*?\"<>|\r\n\t") ||
		(length && (folder[length - 1] == '.' || folder[length - 1] == ' ')))
		return MAP_DOWNLOAD_STORAGE;
	platform_translate_path(root, transfer.root, sizeof(transfer.root));
	if (!*transfer.root || strlen(transfer.root) + length + sizeof(transfer.listing.filename) + 32 >= sizeof(transfer.root))
		return MAP_DOWNLOAD_STORAGE;
	if (!posix_plain_entry(transfer.root, 1) && posix_make_directory(transfer.root))
		return MAP_DOWNLOAD_STORAGE;
	snprintf(directory, sizeof(directory), "%s%s%s", root, folder, length ? "\\" : "");
	platform_translate_path(directory, transfer.directory, sizeof(transfer.directory));
	if (!posix_plain_entry(transfer.directory, 1) && posix_make_directory(transfer.directory))
		return MAP_DOWNLOAD_STORAGE;
	if (!posix_disk_space(transfer.directory, &low, &high, &total_low, &total_high) &&
		!high && low < transfer.listing.bytes)
		return MAP_DOWNLOAD_STORAGE;
	snprintf(paths->destination, sizeof(paths->destination), "%s%s", directory, transfer.listing.filename);
	snprintf(paths->temporary, sizeof(paths->temporary), "%s%.16s-%08lx.part", directory, transfer.listing.digest,
		(unsigned long)time(NULL));
	platform_translate_path(paths->destination, transfer.final, sizeof(transfer.final));
	platform_translate_path(paths->temporary, transfer.part, sizeof(transfer.part));
	return available();
}

int map_download_start(struct map_catalog const *catalog, struct map_listing const *listing,
	char const *root, char const *folder)
{
	pthread_t thread;
	int state = MAP_DOWNLOAD_BUSY;

	pthread_mutex_lock(&transfer.lock);
	if (transfer.state == MAP_DOWNLOAD_IDLE && map_repository_url(catalog, listing, transfer.url) &&
		strlen(listing->filename) >= 5 && !strpbrk(listing->filename, "\\/:"))
	{
		transfer.listing = *listing;
		transfer.cancelled = 0;
		transfer.progress.received = 0;
		state = prepare_folder(root, folder);
		if (state == MAP_DOWNLOAD_READY)
		{
			if (!pthread_create(&thread, NULL, download_thread, NULL))
			{
				pthread_detach(thread);
				transfer.state = state = MAP_DOWNLOAD_RECEIVING;
			}
			else
				state = MAP_DOWNLOAD_BUSY;
		}
	}
	pthread_mutex_unlock(&transfer.lock);
	return state;
}

int map_download_poll(struct map_download *download)
{
	int state;

	pthread_mutex_lock(&transfer.lock);
	*download = transfer.progress;
	state = transfer.state;
	if (state == MAP_DOWNLOAD_READY)
	{
		state = available();
		if (!unchanged())
			state = MAP_DOWNLOAD_STORAGE;
	}
	pthread_mutex_unlock(&transfer.lock);
	return state;
}

void map_download_cancel(void)
{
	pthread_mutex_lock(&transfer.lock);
	transfer.cancelled = 1;
	if (transfer.state == MAP_DOWNLOAD_READY)
		discard_part();
	if (transfer.state != MAP_DOWNLOAD_RECEIVING && transfer.state != MAP_DOWNLOAD_CHECKING)
		transfer.state = MAP_DOWNLOAD_IDLE;
	pthread_mutex_unlock(&transfer.lock);
}

int map_download_install(void)
{
	int installed = 0;

	pthread_mutex_lock(&transfer.lock);
	if (transfer.state == MAP_DOWNLOAD_READY && available() == MAP_DOWNLOAD_READY &&
		unchanged() && posix_publish_file(transfer.part, transfer.final))
	{
		transfer.state = MAP_DOWNLOAD_IDLE;
		installed = 1;
	}
	pthread_mutex_unlock(&transfer.lock);
	return installed;
}
