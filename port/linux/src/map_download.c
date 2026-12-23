/*
MAP_DOWNLOAD.C

Receive one bounded HTTPS range at a time. Nothing in a worker points
into the menu's catalogue. A cancelled worker owns its partial file
until the outstanding request returns.
*/

#include "map_download.h"
#include "map_archive.h"
#include "monocypher.h"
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
	struct map_urls urls;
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

static int download_progress(int state, unsigned long received)
{
	int running;

	pthread_mutex_lock(&transfer.lock);
	running = !transfer.cancelled;
	transfer.state = state;
	transfer.progress.received = received;
	pthread_mutex_unlock(&transfer.lock);
	return running;
}

static int receive_map(FILE *file, char const *url)
{
	unsigned long received = 0;

	while (received < transfer.listing.bytes && download_progress(MAP_DOWNLOAD_RECEIVING, received))
	{
		unsigned long left = transfer.listing.bytes - received;
		int length = (int)(left < MAP_RANGE_BYTES ? left : MAP_RANGE_BYTES);
		char *body;
		size_t written;

		if (!platform_https_range(url, received, length, &body, NULL))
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
	}
	return received == transfer.listing.bytes ? MAP_DOWNLOAD_CHECKING : MAP_DOWNLOAD_IDLE;
}

static void discard_part(void)
{
	if (posix_plain_entry(transfer.root, 1) && posix_plain_entry(transfer.directory, 1) &&
		posix_plain_entry(transfer.part, 0))
		remove(transfer.part);
}

static int receive_copy(FILE *file, int source)
{
	char const *url = transfer.urls.url[source];
	char digest[65];
	int state;

#ifndef HALO_WEB
	if (source != MAP_DIRECT)
		state = map_archive_receive(file, url, transfer.listing.bytes, download_progress);
	else
#endif
		state = receive_map(file, url);
	if (fclose(file))
		return MAP_DOWNLOAD_STORAGE;
	if (state != MAP_DOWNLOAD_CHECKING)
		return state;
	if (!download_progress(MAP_DOWNLOAD_CHECKING, transfer.listing.bytes))
		return MAP_DOWNLOAD_IDLE;
	if (!posix_plain_entry(transfer.part, 0) || posix_stat(transfer.part, &transfer.written))
		return MAP_DOWNLOAD_STORAGE;
	map_repository_file_digest(transfer.part, transfer.listing.bytes, digest, active, 0);
	if (!*digest || !unchanged())
		return MAP_DOWNLOAD_STORAGE;
	if (!map_listing_matches(&transfer.listing, transfer.written.size_low, digest))
	{
		platform_log("community maps: %s expected %.16s, read %.16s", transfer.listing.filename,
			transfer.listing.digest, digest);
		return MAP_DOWNLOAD_MISMATCH;
	}
	return MAP_DOWNLOAD_READY;
}

/* Each source starts with an empty file. Only a source failure permits
another request. Never repeat a cancelled transfer or a failed write. */
static void *download_thread(void *unused)
{
	int source, state = MAP_DOWNLOAD_NETWORK, failure = MAP_DOWNLOAD_NETWORK;

	for (source = 0; source < MAP_DOWNLOAD_SOURCES; source++)
	{
		FILE *file;

		if (!*transfer.urls.url[source])
			continue;
		pthread_mutex_lock(&transfer.lock);
		transfer.progress.source = source;
		transfer.progress.received = 0;
		transfer.state = MAP_DOWNLOAD_RECEIVING;
		pthread_mutex_unlock(&transfer.lock);
		if (!active(0))
			break;
		state = available();
		if (state != MAP_DOWNLOAD_READY)
			break;
		file = fopen(transfer.part, "wbx");
		if (!file)
		{
			state = MAP_DOWNLOAD_STORAGE;
			break;
		}
		state = receive_copy(file, source);
		if (state == MAP_DOWNLOAD_READY)
			break;
		discard_part();
		if (state != MAP_DOWNLOAD_NETWORK && state != MAP_DOWNLOAD_MISMATCH && state != MAP_DOWNLOAD_ARCHIVE)
			break;
		platform_log("community maps: %s: %s", transfer.urls.url[source],
			state == MAP_DOWNLOAD_MISMATCH ? "wrong map version" :
			state == MAP_DOWNLOAD_ARCHIVE ? "unusable ZIP" : "transfer failed");
		if (state == MAP_DOWNLOAD_MISMATCH || (state == MAP_DOWNLOAD_ARCHIVE && failure == MAP_DOWNLOAD_NETWORK))
			failure = state;
		state = failure;
	}
	pthread_mutex_lock(&transfer.lock);
	if (transfer.cancelled)
	{
		if (state == MAP_DOWNLOAD_READY)
			discard_part();
		state = MAP_DOWNLOAD_IDLE;
	}
	transfer.state = state;
	pthread_mutex_unlock(&transfer.lock);
	return NULL;
}

/* The script restrictions beside maps cover multiplayer downloads too.
Only this save folder's receipt can offer removal. Neither the receipt
nor a repository gets to supply the path of a file to delete. */
static struct
{
	char record[1024], stamp[POSIX_DOWNLOAD_STAMP], digest[65];
	unsigned long bytes;
	int selected;
} installation;

static int record_path(int create)
{
	char directory[1024], identity[1280], key[65];
	unsigned char hash[32];
	int length, i;

	if (!posix_plain_entry(transfer.root, 1) || !posix_plain_entry(transfer.directory, 1) ||
		!posix_download_stamp(transfer.final, installation.stamp))
		return 0;
	length = snprintf(directory, sizeof(directory), "%s/community-installs", platform_save_root());
	if (length <= 0 || length + 70 >= (int)sizeof(directory))
		return 0;
	if (!posix_plain_entry(directory, 1) && (!create || posix_make_directory(directory)))
		return 0;
	length = snprintf(identity, sizeof(identity), "OpenCE 1\n%lu\n%s\n%s", installation.bytes,
		installation.stamp, transfer.final);
	if (length <= 0 || length >= (int)sizeof(identity))
		return 0;
	crypto_blake2b(hash, sizeof(hash), (unsigned char const *)identity, length);
	for (i = 0; i < 32; i++)
		snprintf(key + i * 2, 3, "%02x", (unsigned int)hash[i]);
	snprintf(installation.record, sizeof(installation.record), "%s/%s.txt", directory, key);
	return 1;
}

static int save_record(void)
{
	FILE *file;
	int complete;

	installation.bytes = transfer.listing.bytes;
	if (!record_path(1))
		return 0;
	file = fopen(installation.record, "wbx");
	if (!file)
		return 0;
	complete = fwrite(transfer.listing.digest, 1, 64, file) == 64;
	if (fclose(file) || !complete)
	{
		remove(installation.record);
		return 0;
	}
	return 1;
}

static int read_record(char digest[65])
{
	char directory[1024], *slash;
	FILE *file;
	int complete;

	strcpy(directory, installation.record);
	slash = strrchr(directory, '/');
	if (!slash)
		return 0;
	*slash = 0;
	if (!posix_plain_entry(directory, 1) || !posix_plain_entry(installation.record, 0))
		return 0;
	file = fopen(installation.record, "rb");
	if (!file)
		return 0;
	complete = fread(digest, 1, 64, file) == 64 && fgetc(file) == EOF && !ferror(file);
	fclose(file);
	digest[64] = 0;
	return complete && strspn(digest, "0123456789abcdef") == 64;
}

static int map_directory(char const *root, char const *folder, char directory[128], int create)
{
	size_t length = strlen(folder);

	if (strlen(root) + length + 2 > 128)
		return 0;
	if (length >= CUSTOM_EDITION_FOLDER_SIZE || strpbrk(folder, "\\/:*?\"<>|\r\n\t") ||
		(length && (folder[length - 1] == '.' || folder[length - 1] == ' ')))
		return 0;
	platform_translate_path(root, transfer.root, sizeof(transfer.root));
	if (!*transfer.root || strlen(transfer.root) + length + sizeof(transfer.listing.filename) + 32 >= sizeof(transfer.root))
		return 0;
	if (!posix_plain_entry(transfer.root, 1) && (!create || posix_make_directory(transfer.root)))
		return 0;
	snprintf(directory, 128, "%s%s%s", root, folder, length ? "\\" : "");
	platform_translate_path(directory, transfer.directory, sizeof(transfer.directory));
	if (!posix_plain_entry(transfer.directory, 1) && (!create || posix_make_directory(transfer.directory)))
		return 0;
	return 1;
}

int map_download_managed(char const *root, char const *folder, char const *filename, unsigned long bytes)
{
	char directory[128], path[256];
	size_t length = strlen(filename);
	int found = 0;

	pthread_mutex_lock(&transfer.lock);
	installation.selected = 0;
	if (transfer.state == MAP_DOWNLOAD_IDLE && bytes && length >= 5 &&
		length < sizeof(transfer.listing.filename) && !strcmp(filename + length - 4, ".map") &&
		!strpbrk(filename, "\\/:*?\"<>|\r\n\t") && map_directory(root, folder, directory, 0))
	{
		installation.bytes = bytes;
		snprintf(path, sizeof(path), "%s%s", directory, filename);
		platform_translate_path(path, transfer.final, sizeof(transfer.final));
		if (record_path(0) && read_record(installation.digest))
			installation.selected = found = 1;
	}
	pthread_mutex_unlock(&transfer.lock);
	return found;
}

static void *verify_installed(void *unused)
{
	char digest[65];

	map_repository_file_digest(transfer.final, installation.bytes, digest, active, 0);
	pthread_mutex_lock(&transfer.lock);
	if (transfer.cancelled)
		transfer.state = MAP_DOWNLOAD_IDLE;
	else
		transfer.state = !strcmp(digest, installation.digest) ? MAP_DOWNLOAD_VERIFIED : MAP_DOWNLOAD_MISMATCH;
	pthread_mutex_unlock(&transfer.lock);
	return NULL;
}

int map_download_verify(void)
{
	pthread_t thread;
	int started = 0;

	pthread_mutex_lock(&transfer.lock);
	if (transfer.state == MAP_DOWNLOAD_IDLE && installation.selected)
	{
		installation.selected = 0;
		transfer.cancelled = 0;
		if (posix_plain_entry(transfer.root, 1) && posix_plain_entry(transfer.directory, 1) &&
			!pthread_create(&thread, NULL, verify_installed, NULL))
		{
			pthread_detach(thread);
			transfer.state = MAP_DOWNLOAD_CHECKING;
			started = 1;
		}
	}
	pthread_mutex_unlock(&transfer.lock);
	return started;
}

int map_download_remove(void)
{
	char digest[65];
	int removed = 0;

	pthread_mutex_lock(&transfer.lock);
	if (transfer.state == MAP_DOWNLOAD_VERIFIED)
	{
		if (posix_plain_entry(transfer.root, 1) && posix_plain_entry(transfer.directory, 1) &&
			read_record(digest) && !strcmp(digest, installation.digest) &&
			posix_remove_download(transfer.final, installation.stamp))
		{
			removed = 1;
			if (remove(installation.record))
				platform_log("community maps: could not clear the installation record for %s", transfer.final);
		}
		transfer.state = MAP_DOWNLOAD_IDLE;
	}
	pthread_mutex_unlock(&transfer.lock);
	return removed;
}

static int prepare_folder(char const *root, char const *folder)
{
	struct map_download *paths = &transfer.progress;
	char directory[128];
	posix_ulong low, high, total_low, total_high;

	if (!map_directory(root, folder, directory, 1))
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
	if (transfer.state == MAP_DOWNLOAD_IDLE && map_repository_urls(catalog, listing, &transfer.urls) &&
		strlen(listing->filename) >= 5 && !strpbrk(listing->filename, "\\/:"))
	{
		installation.selected = 0;
		transfer.listing = *listing;
		transfer.cancelled = 0;
		transfer.progress.source = *transfer.urls.url[MAP_DIRECT] ? MAP_DIRECT : MAP_HALONET_PRIMARY;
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
	installation.selected = 0;
	transfer.cancelled = 1;
	if (transfer.state == MAP_DOWNLOAD_READY)
		discard_part();
	if (transfer.state != MAP_DOWNLOAD_RECEIVING && transfer.state != MAP_DOWNLOAD_EXTRACTING &&
		transfer.state != MAP_DOWNLOAD_CHECKING)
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
		installed = save_record() ? MAP_INSTALLED : MAP_INSTALLED_WITHOUT_RECORD;
		if (installed == MAP_INSTALLED_WITHOUT_RECORD)
			platform_log("community maps: could not save an installation record for %s", transfer.final);
	}
	pthread_mutex_unlock(&transfer.lock);
	return installed;
}
