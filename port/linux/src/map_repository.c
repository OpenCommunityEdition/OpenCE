/*
MAP_REPOSITORY.C

The browser can keep using its last catalogue during a refresh. The cache
is a copy of public metadata, never an authority for installing maps.
*/

#include "platform.h"
#include "posix.h"
#include "master_list.h"
#include "map_repository.h"
#include "map_jpeg.h"
#include "png_decode.h"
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

struct map_provider const map_metadata_sources[2] =
{
	{ "halomaps", L"HaloMaps", "https://halomaps.fractumseraph.net/", "community-halomaps-v1.cache" },
	{ "halonet", L"HaloNet (HAC2)", "https://maps.halonet.net/index.php?fulllist=y", "community-halonet-v1.cache" }
};

static struct
{
	pthread_mutex_t lock;
	unsigned long generation;
	int running, open, online, state;
	struct map_catalog *pending;
	int requesting, ready;
	struct map_preview preview;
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
static char *cache_read(char const *path, unsigned long maximum, unsigned char *digest, unsigned long *size)
{
	struct posix_file_information info;
	unsigned char expected[32];
	char *text;
	int valid;
	FILE *file;

	if (!*path || !posix_plain_entry(path, 0) || posix_stat(path, &info) || info.size_high ||
		info.size_low <= sizeof(expected) || info.size_low > maximum + sizeof(expected))
		return NULL;
	*size = info.size_low - sizeof(expected);
	file = fopen(path, "rb");
	if (!file)
		return NULL;
	text = malloc(*size + 1);
	valid = text && fread(expected, 1, sizeof(expected), file) == sizeof(expected) &&
		fread(text, 1, *size, file) == *size && fgetc(file) == EOF && !ferror(file);
	fclose(file);
	if (valid)
	{
		p2p_blake2b_256(text, *size, digest);
		if (!memcmp(digest, expected, sizeof(expected)))
		{
			text[*size] = 0;
			return text;
		}
	}
	free(text);
	return NULL;
}

static int cache_write(char const *path, unsigned char const *digest, char const *text, unsigned long size)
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

static int supplement(struct map_catalog *catalog, int source, unsigned long generation, int online)
{
	struct map_provider const *provider = &map_metadata_sources[source];
	unsigned char cached[32], digest[32];
	char path[1080], *saved, *text = NULL;
	unsigned long size, saved_size, used = 0;
	int i, status, changed = 0;

	for (i = 0; i < catalog->count; i++)
		if (source == MAP_ARCHIVE ? catalog->maps[i].halomaps != 0 : *catalog->maps[i].halonet != 0)
			break;
	if (i == catalog->count || !current(generation))
		return 0;
	if (snprintf(path, sizeof(path), "%s/%s", platform_save_root(), provider->cache) >= (int)sizeof(path))
		path[0] = 0;
	saved = cache_read(path, MAP_CATALOG_BYTES, cached, &saved_size);
	if (online && platform_https_get(provider->url, MAP_CATALOG_BYTES, 1, &status, &text, &size) &&
		status == 200 && current(generation))
		used = map_catalog_supplement(catalog, text, size, source);
	if (used)
	{
		p2p_blake2b_256(text, used, digest);
		changed = !saved || memcmp(cached, digest, sizeof(cached));
		if (changed && !cache_write(path, digest, text, used))
			platform_log("community maps: cannot cache %s", provider->id);
	}
	else if (saved)
		map_catalog_supplement(catalog, saved, saved_size, source);
	free(saved);
	free(text);
	return changed;
}

static int supplements(struct map_catalog *catalog, unsigned long generation, int online)
{
	int archive = supplement(catalog, MAP_ARCHIVE, generation, online);
	int halonet = supplement(catalog, MAP_HALONET, generation, online);

	return archive || halonet;
}

static void refresh(unsigned long generation, int online)
{
	char path[1080];
	unsigned char cached[32], digest[32];
	struct map_catalog *catalog = NULL;
	unsigned long serial = 0, size, saved_size;
	char *saved, *text = NULL;
	int status, state;

	if (snprintf(path, sizeof(path), "%s/%s", platform_save_root(), map_repository_provider.cache) >= (int)sizeof(path))
		path[0] = 0;
	saved = cache_read(path, MAP_CATALOG_BYTES, cached, &saved_size);
	if (saved)
		catalog = map_catalog_parse(saved, saved_size);
	if (catalog)
	{
		serial = catalog->serial;
		supplements(catalog, generation, 0);
		publish(generation, catalog, online ? REPOSITORY_REFRESHING : REPOSITORY_CACHED);
	}
	if (!online || !current(generation))
	{
		free(saved);
		return;
	}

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
				if (!cache_write(path, digest, text, size))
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
	/* Each source can refresh independently against the last known
	digests, including when the index server cannot be reached. */
	if (!catalog && serial && current(generation))
		catalog = map_catalog_parse(saved, saved_size);
	free(saved);
	if (catalog && !supplements(catalog, generation, 1) && catalog->serial == serial)
	{
		free(catalog);
		catalog = NULL;
	}
	publish(generation, catalog, state);
}

/* The menu requests one job and waits for its reply before selecting the
next visible item. A tab change cannot leave a queue of old HTTP requests. */
struct preview_request
{
	unsigned long generation, id;
	int online;
	char url[240];
	struct map_preview result;
};

static int preview_read(struct preview_request *request, char const *data, unsigned long size)
{
	struct map_preview *result = &request->result;
	unsigned char const *bytes = (unsigned char const *)data;

	if (result->details)
		return map_archive_description(data, size, request->id, result->description, sizeof(result->description));
	if (size >= 2 && bytes[0] == 255 && bytes[1] == 216)
		result->rgba = map_jpeg_decode(bytes, size, &result->width, &result->height);
	else
		result->rgba = png_decode_rgba(bytes, size, MAP_JPEG_BYTES, MAP_JPEG_SIDE, 4 * MAP_JPEG_SIDE * MAP_JPEG_SIDE,
			&result->width, &result->height);
	return result->rgba != NULL;
}

static void *preview_thread(void *argument)
{
	struct preview_request *request = argument;
	int status, details = request->result.details;
	unsigned long maximum = details ? 128 * 1024 : MAP_JPEG_BYTES, size;
	char path[1080], identity[320], *saved, *text = NULL;
	unsigned char digest[32], key[32];

	/* A fixed number of slots bounds disk use. Compare the full key,
	including the map digest, even when two requests share a slot. */
	snprintf(identity, sizeof(identity), "%s/%s", request->result.digest, request->url);
	p2p_blake2b_256(identity, strlen(identity), key);
	if (snprintf(path, sizeof(path), "%s/community-%s-%02x.cache", platform_save_root(),
		details ? "details" : "image", key[0] % 128) >= (int)sizeof(path))
		path[0] = 0;
	saved = cache_read(path, maximum + sizeof(key), digest, &size);
	if (saved && size > sizeof(key) && !memcmp(saved, key, sizeof(key)) &&
		preview_read(request, saved + sizeof(key), size - sizeof(key)))
		goto done;
	if (request->online && current(request->generation) &&
		platform_https_get(request->url, maximum, 1, &status, &text, &size) &&
		status == 200 && size && size <= maximum && current(request->generation) && preview_read(request, text, size))
	{
		char *record = malloc(size + sizeof(key));

		if (record)
		{
			memcpy(record, key, sizeof(key));
			memcpy(record + sizeof(key), text, size);
			p2p_blake2b_256(record, size + sizeof(key), digest);
			cache_write(path, digest, record, size + sizeof(key));
			free(record);
		}
	}
done:
	free(saved);
	free(text);
	pthread_mutex_lock(&repository.lock);
	repository.requesting = 0;
	if (request->generation == repository.generation && repository.open)
	{
		repository.preview = request->result;
		repository.ready = 1;
		request->result.rgba = NULL;
	}
	pthread_mutex_unlock(&repository.lock);
	free(request->result.rgba);
	free(request);
	return NULL;
}

int map_repository_request(struct map_listing const *listing, int details)
{
	struct preview_request *request;
	pthread_t thread;
	int accepted = 0;

	if (!listing->archived || !listing->halomaps || (!details && !map_image_name(listing->image)))
		return 0;
	pthread_mutex_lock(&repository.lock);
	if (repository.open && !repository.requesting && !repository.ready)
	{
		request = calloc(1, sizeof(*request));
		if (request)
		{
			request->generation = repository.generation;
			request->online = repository.online;
			request->id = listing->halomaps;
			request->result.details = details;
			strcpy(request->result.digest, listing->digest);
			if (details)
				snprintf(request->url, sizeof(request->url), "https://halomaps.fractumseraph.net/html/%lu.html", request->id);
			else
				snprintf(request->url, sizeof(request->url), "https://halomaps.fractumseraph.net/img/lg/%s", listing->image);
			if (pthread_create(&thread, NULL, preview_thread, request) == 0)
			{
				repository.requesting = 1;
				pthread_detach(thread);
			}
			else
				free(request);
		}
		accepted = 1;
	}
	pthread_mutex_unlock(&repository.lock);
	return accepted;
}

int map_repository_take_preview(struct map_preview *result)
{
	int ready;

	pthread_mutex_lock(&repository.lock);
	ready = repository.ready;
	if (ready)
	{
		*result = repository.preview;
		repository.ready = 0;
		repository.preview.rgba = NULL;
	}
	pthread_mutex_unlock(&repository.lock);
	return ready;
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
	repository.ready = 0;
	free(repository.preview.rgba);
	memset(&repository.preview, 0, sizeof(repository.preview));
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
