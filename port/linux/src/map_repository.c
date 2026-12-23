/*
MAP_REPOSITORY.C

The browser can keep using its last catalogue during a refresh. The cache
is a copy of public metadata, never an authority for installing maps.
*/

#include "platform.h"
#include "posix.h"
#include "master_list.h"
#include "map_repository.h"
#include "p2p.h"
#include "monocypher.h"
#include <pthread.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef HALO_ARM64_GUEST
#include <SDL3/SDL.h>
#endif

struct map_provider const map_repository_provider =
{
	"fractumseraph", L"FractumSeraph",
	"https://halomaps.fractumseraph.net/maps/map_torrents.txt",
	"community-fractumseraph-v1.cache"
};

static struct
{
	pthread_mutex_t lock;
	unsigned long generation;
	int running, open, online, state;
	struct map_catalog *pending;
	int checking, checked;
	unsigned long check_generation, bytes;
	char path[1024], digest[65];
} repository = { PTHREAD_MUTEX_INITIALIZER };

static int current(unsigned long generation)
{
	int active;

	pthread_mutex_lock(&repository.lock);
	active = generation == repository.generation && repository.open;
	pthread_mutex_unlock(&repository.lock);
	return active;
}

/* Hash only a file selected by local CE discovery. The worker has no
reference to the menu's catalogue or to multiplayer's sharing tables. */
static void *check_local_file(void *unused)
{
	static char const hex[] = "0123456789abcdef";
	unsigned long generation = repository.check_generation, left = repository.bytes;
	FILE *file = posix_plain_entry(repository.path, 0) ? fopen(repository.path, "rb") : NULL;
	unsigned char *buffer = malloc(65536);
	char result[65] = { 0 };

	if (file && buffer)
	{
		crypto_blake2b_ctx context;
		unsigned char digest[32];
		int i;

		crypto_blake2b_init(&context, sizeof(digest));
		while (left && current(generation))
		{
			unsigned long count = left < 65536 ? left : 65536;

			if (fread(buffer, 1, count, file) != count)
				break;
			crypto_blake2b_update(&context, buffer, count);
			left -= count;
		}
		if (!left && fgetc(file) == EOF && !ferror(file))
		{
			crypto_blake2b_final(&context, digest);
			for (i = 0; i < 32; i++)
			{
				result[i * 2] = hex[digest[i] >> 4];
				result[i * 2 + 1] = hex[digest[i] & 15];
			}
		}
	}
	free(buffer);
	if (file)
		fclose(file);
	pthread_mutex_lock(&repository.lock);
	repository.checking = 0;
	if (generation == repository.generation)
	{
		strcpy(repository.digest, result);
		repository.checked = 1;
	}
	pthread_mutex_unlock(&repository.lock);
	return NULL;
}

int map_repository_digest(char const *path, unsigned long bytes, char digest[65])
{
	char native[1024];
	int done = 0;

	platform_translate_path(path, native, sizeof(native));
	digest[0] = 0;
	pthread_mutex_lock(&repository.lock);
	if (!repository.checking)
	{
		pthread_t thread;

		if (repository.checked && bytes == repository.bytes && !strcmp(repository.path, native))
		{
			strcpy(digest, repository.digest);
			done = 1;
		}
		else
		{
			strcpy(repository.path, native);
			repository.bytes = bytes;
			repository.check_generation = repository.generation;
			if (pthread_create(&thread, NULL, check_local_file, NULL) == 0)
			{
				repository.checking = 1;
				pthread_detach(thread);
			}
			else
				done = 1;
		}
		repository.checked = 0;
	}
	pthread_mutex_unlock(&repository.lock);
	return done;
}

static void publish(unsigned long generation, struct map_catalog *catalog, int state)
{
	pthread_mutex_lock(&repository.lock);
	if (generation == repository.generation && repository.open)
	{
		if (catalog)
		{
			free(repository.pending);
			repository.pending = catalog;
			catalog = NULL;
		}
		repository.state = state;
	}
	pthread_mutex_unlock(&repository.lock);
	free(catalog);
}

/* A local digest detects a truncated cache, including a cut exactly
between rows. The public index itself has no entry count. */
static struct map_catalog *cached_catalog(char const *path, unsigned char *digest)
{
	struct posix_file_information info;
	struct map_catalog *catalog = NULL;
	unsigned char expected[32];
	char *text;
	unsigned long size;
	FILE *file;

	if (!*path || !posix_plain_entry(path, 0) || posix_stat(path, &info) || info.size_high ||
		info.size_low <= sizeof(expected) || info.size_low > MAP_CATALOG_BYTES + sizeof(expected))
		return NULL;
	size = info.size_low - sizeof(expected);
	file = fopen(path, "rb");
	if (!file)
		return NULL;
	text = malloc(size);
	if (text && fread(expected, 1, sizeof(expected), file) == sizeof(expected) &&
		fread(text, 1, size, file) == size && fgetc(file) == EOF && !ferror(file))
	{
		p2p_blake2b_256(text, size, digest);
		if (!memcmp(digest, expected, sizeof(expected)))
			catalog = map_catalog_parse(text, size);
	}
	fclose(file);
	free(text);
	return catalog;
}

static int cache_catalog(char const *path, unsigned char const *digest, char const *text, unsigned long size)
{
	char temporary[1100];
	FILE *file;
	int done;

	if (!*path)
		return 0;
	snprintf(temporary, sizeof(temporary), "%s.%08lx.new", path, (unsigned long)time(NULL));
	file = fopen(temporary, "wbx");
	if (!file)
		return 0;
	done = fwrite(digest, 1, 32, file) == 32 && fwrite(text, 1, size, file) == size;
	done = fclose(file) == 0 && done;
#ifdef HALO_ARM64_GUEST
	done = done && !rename(temporary, path);
#else
	done = done && SDL_RenamePath(temporary, path);
#endif
	if (!done)
		remove(temporary);
	return done;
}

static void refresh(unsigned long generation, int online)
{
	char path[1080];
	unsigned char cached[32], digest[32];
	struct map_catalog *catalog;
	unsigned long serial, size;
	char *text = NULL;
	int status, state;

	if (snprintf(path, sizeof(path), "%s/%s", platform_save_root(), map_repository_provider.cache) >= (int)sizeof(path))
		path[0] = 0;
	catalog = cached_catalog(path, cached);
	serial = catalog ? catalog->serial : 0;
	if (catalog)
		publish(generation, catalog, online ? REPOSITORY_REFRESHING : REPOSITORY_CACHED);
	if (!online || !current(generation))
		return;

	state = serial ? REPOSITORY_CACHED : REPOSITORY_UNAVAILABLE;
	catalog = NULL;
	if (platform_https_get(map_repository_provider.url, MAP_CATALOG_BYTES, 1, &status, &text, &size) &&
		status == 200 && size && current(generation))
	{
		p2p_blake2b_256(text, size, digest);
		if (serial && !memcmp(digest, cached, sizeof(digest)))
			state = REPOSITORY_LIVE;
		else
		{
			catalog = map_catalog_parse(text, size);
			if (catalog && catalog->serial > serial && current(generation))
			{
				state = REPOSITORY_LIVE;
				if (!cache_catalog(path, digest, text, size))
					platform_log("community maps: cannot save the catalogue");
			}
			else
			{
				free(catalog);
				catalog = NULL;
			}
		}
	}
	free(text);
	publish(generation, catalog, state);
}

/* At most one request, even when the player repeatedly reopens Mods. */
static void *repository_thread(void *unused)
{
	pthread_mutex_lock(&repository.lock);
	while (repository.open)
	{
		unsigned long generation = repository.generation;
		int online = repository.online;

		pthread_mutex_unlock(&repository.lock);
		refresh(generation, online);
		pthread_mutex_lock(&repository.lock);
		if (repository.generation == generation)
			break;
	}
	repository.running = 0;
	pthread_mutex_unlock(&repository.lock);
	return NULL;
}

void map_repository_close(void)
{
	pthread_mutex_lock(&repository.lock);
	repository.generation++;
	repository.open = 0;
	repository.checked = 0;
	free(repository.pending);
	repository.pending = NULL;
	repository.state = REPOSITORY_OFFLINE;
	pthread_mutex_unlock(&repository.lock);
}

void map_repository_open(int online)
{
	map_repository_close();
	pthread_mutex_lock(&repository.lock);
	repository.online = online;
	repository.open = 1;
	repository.state = online ? REPOSITORY_LOADING : REPOSITORY_OFFLINE;
	if (!repository.running)
	{
		pthread_t thread;

		if (pthread_create(&thread, NULL, repository_thread, NULL) == 0)
		{
			repository.running = 1;
			pthread_detach(thread);
		}
		else
			repository.state = REPOSITORY_UNAVAILABLE;
	}
	pthread_mutex_unlock(&repository.lock);
}

struct map_catalog *map_repository_take(int *state)
{
	struct map_catalog *pending;

	pthread_mutex_lock(&repository.lock);
	*state = repository.state;
	pending = repository.pending;
	repository.pending = NULL;
	pthread_mutex_unlock(&repository.lock);
	return pending;
}
