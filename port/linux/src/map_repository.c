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
#include "p2p_internal.h"
#include "monocypher.h"
#include <pthread.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef HALO_ARM64_GUEST
#include <SDL3/SDL.h>
#endif

/* FractumSeraph/OpenCE 7f6f687a, map_index_key.h and map_list_index.h.
These keys can vouch only for this provider's catalogue. The archive
pages are separate display data, even for a signed listing. */
static unsigned char const catalogue_keys[][32] =
{
	{
		0xc1, 0x20, 0x6c, 0xa2, 0xbe, 0xca, 0x78, 0xe1, 0x1c, 0xb1, 0x05, 0x30, 0xdd, 0x6e, 0x73, 0x3c,
		0x45, 0x61, 0xa6, 0xf1, 0x76, 0x2d, 0x49, 0x5d, 0xb1, 0xa6, 0x62, 0x53, 0xf3, 0x5a, 0x24, 0x3e
	},
	{
		0xbb, 0x14, 0x21, 0xe0, 0x14, 0x7f, 0x12, 0x10, 0xa8, 0x44, 0x65, 0x32, 0xf6, 0x70, 0x96, 0xfc,
		0xe8, 0x87, 0xc7, 0xb5, 0x97, 0x87, 0x5c, 0x55, 0x27, 0x12, 0x98, 0xe4, 0x71, 0x88, 0xf8, 0xd3
	}
};

#define MAP_INDEX_URL "https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt"
#define MAP_INDEX_MINIMUM_SERIAL 1795803144UL

struct map_provider const map_repository_provider =
{
	"fractumseraph", L"FractumSeraph", MAP_INDEX_URL,
	"community-fractumseraph-v2.cache"
};

struct map_provider const map_metadata_sources[2] =
{
	{ "halomaps", L"HaloMaps", "https://halomaps.fractumseraph.net/", "community-halomaps-v1.cache" },
	{ "halonet", L"HaloNet (HAC2)", "https://maps.halonet.net/index.php?fulllist=y", "community-halonet-v1.cache" }
};

int map_repository_has_source(struct map_listing const *listing)
{
	if (!listing->shared_name)
		return 1;
#ifdef HALO_WEB
	return 0;
#else
	/* Only an explicit ZIP can resolve an ambiguous direct link. */
	return *listing->halonet && *listing->halonet != '.';
#endif
}

/* Use only fixed HTTPS origins. Archive names are single components,
never URLs, and no page authorises a transfer. The web build can read
the direct host cross-origin. HaloNet does not allow browser requests. */
int map_repository_urls(struct map_catalog const *catalog, struct map_listing const *listing, struct map_urls *urls)
{
	static char const *const bases[] =
	{
		"https://halomaps.fractumseraph.net/maps/",
#ifndef HALO_WEB
		"https://maps.halonet.net/maps/",
		"https://maps2.halonet.net/maps/",
		"https://maps1.halonet.net/maps/",
#endif
	};
	static char const hex[] = "0123456789ABCDEF";
	char const *zip;
	int i, found = 0;

	memset(urls, 0, sizeof(*urls));
	if (!catalog || !catalog->authenticated || !listing)
		return 0;
	for (i = 0; i < catalog->count; i++)
		if (listing == &catalog->maps[i])
			break;
	if (i == catalog->count || !map_repository_has_source(listing))
		return 0;
	zip = *listing->halonet ? listing->halonet : listing->shared_name ? "" : listing->zip_hint;
	for (i = 0; i < (int)(sizeof(bases) / sizeof(bases[0])); i++)
	{
		char const *name = i == MAP_DIRECT ? listing->filename : zip;
		unsigned char const *p;
		char *out = urls->url[i];
		size_t length = strlen(name);

		if ((i == MAP_DIRECT && listing->shared_name) || length < 5 || *name == '.' ||
			strpbrk(name, "\\/:\r\n\t") || strlen(bases[i]) + 3 * length >= MAP_REPOSITORY_URL_SIZE)
			continue;
		if (i != MAP_DIRECT && (name[length - 4] != '.' || (name[length - 3] | 32) != 'z' ||
			(name[length - 2] | 32) != 'i' || (name[length - 1] | 32) != 'p'))
			continue;
		strcpy(out, bases[i]);
		out += strlen(out);
		for (p = (unsigned char const *)name; *p; p++)
		{
			if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
				(*p >= '0' && *p <= '9') || strchr("-._~", *p))
				*out++ = (char)*p;
			else
			{
				*out++ = '%';
				*out++ = hex[*p >> 4];
				*out++ = hex[*p & 15];
			}
		}
		*out = 0;
		found = 1;
	}
	return found;
}

static struct
{
	pthread_mutex_t lock;
	unsigned long generation;
	int running, open, online, previews, state;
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

void map_repository_file_digest(char const *path, unsigned long left, char result[65],
	int (*active)(unsigned long), unsigned long generation)
{
	static char const hex[] = "0123456789abcdef";
	FILE *file = posix_plain_entry(path, 0) ? fopen(path, "rb") : NULL;
	unsigned char *buffer = malloc(65536);

	result[0] = 0;

	if (file && buffer)
	{
		crypto_blake2b_ctx context;
		unsigned char digest[32];
		int i;

		crypto_blake2b_init(&context, sizeof(digest));
		while (left && active(generation))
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
			result[64] = 0;
		}
	}
	free(buffer);
	if (file)
		fclose(file);
}

static void *check_local_file(void *unused)
{
	unsigned long generation = repository.check_generation;
	char result[65];

	map_repository_file_digest(repository.path, repository.bytes, result, current, generation);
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
		if (source == MAP_ARCHIVE ? catalog->maps[i].halomaps != 0 : catalog->authenticated || *catalog->maps[i].halonet)
			break;
	if (i == catalog->count || !current(generation))
		return 0;
	if (snprintf(path, sizeof(path), "%s/%s", platform_cache_root(), provider->cache) >= (int)sizeof(path))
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

/* Cache the detached signature and the exact response together. Recheck
both on every open, including offline, before parsing any fields. */
static struct map_catalog *signed_catalog(char const *record, unsigned long size)
{
	static char const context[] = "fractum-halo-map-index 1\n";
	struct map_catalog *catalog = NULL;
	unsigned long length, i;
	char *message;

	if (size <= P2P_SIGNATURE_SIZE || size > MAP_CATALOG_BYTES + P2P_SIGNATURE_SIZE)
		return NULL;
	length = size - P2P_SIGNATURE_SIZE;
	message = malloc(sizeof(context) - 1 + length);
	if (!message)
		return NULL;
	memcpy(message, context, sizeof(context) - 1);
	memcpy(message + sizeof(context) - 1, record + P2P_SIGNATURE_SIZE, length);
	for (i = 0; i < sizeof(catalogue_keys) / sizeof(catalogue_keys[0]); i++)
		if (p2p_ed25519_verify(catalogue_keys[i], message, (int)(sizeof(context) - 1 + length),
			(unsigned char const *)record))
		{
			catalog = map_catalog_parse(record + P2P_SIGNATURE_SIZE, length);
			if (catalog && catalog->serial < MAP_INDEX_MINIMUM_SERIAL)
			{
				free(catalog);
				catalog = NULL;
			}
			if (catalog)
				catalog->authenticated = 1;
			break;
		}
	free(message);
	return catalog;
}

static int read_signature(char const *text, unsigned long size, unsigned char *signature)
{
	unsigned long i;

	while (size && (text[size - 1] == '\r' || text[size - 1] == '\n'))
		size--;
	if (size != 2 * P2P_SIGNATURE_SIZE)
		return 0;
	for (i = 0; i < size; i++)
	{
		char c = text[i];
		int digit;

		if (c >= '0' && c <= '9') digit = c - '0';
		else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
		else return 0;
		if (i & 1)
			signature[i / 2] |= (unsigned char)digit;
		else
			signature[i / 2] = (unsigned char)(digit << 4);
	}
	return 1;
}

static int fetch_signature(unsigned char *signature)
{
	char *text = NULL;
	unsigned long length;
	int status, valid;

	valid = platform_https_get(MAP_INDEX_URL ".sig", 2 * P2P_SIGNATURE_SIZE + 2, 1, &status, &text, &length) &&
		status == 200 && read_signature(text, length, signature);
	free(text);
	return valid;
}

static char *fetch_index(unsigned long generation, unsigned char const *signature, unsigned long *size)
{
	char *text = NULL, *record = NULL;
	unsigned long length;
	int status;

	if (platform_https_get(map_repository_provider.url, MAP_CATALOG_BYTES, 1, &status, &text, &length) &&
		status == 200 && length && length <= MAP_CATALOG_BYTES && current(generation))
	{
		*size = P2P_SIGNATURE_SIZE + length;
		record = malloc(*size);
		if (record)
		{
			memcpy(record, signature, P2P_SIGNATURE_SIZE);
			memcpy(record + P2P_SIGNATURE_SIZE, text, length);
		}
	}
	free(text);
	return record;
}

/* The single refresh worker remembers the highest signed revision across
menu visits. Keep the signed bytes only while a cache write needs retrying. */
static struct
{
	unsigned long serial, size;
	unsigned char digest[32];
	char *unsaved;
} revision;

static int accept_revision(unsigned long serial, unsigned char const *digest)
{
	if (serial < revision.serial || (serial == revision.serial && memcmp(digest, revision.digest, 32)))
		return 0;
	revision.serial = serial;
	memcpy(revision.digest, digest, 32);
	return 1;
}

static void refresh(unsigned long generation, int online, int previews)
{
	char path[1080], legacy[1080];
	unsigned char digest[32], signature[P2P_SIGNATURE_SIZE];
	struct map_catalog *catalog = NULL;
	unsigned long serial = 0, size, saved_size;
	char *saved, *record = NULL;
	int status, authenticated = 0, replaced = 0;

	if (snprintf(path, sizeof(path), "%s/%s", platform_cache_root(), map_repository_provider.cache) >= (int)sizeof(path))
		path[0] = 0;
	saved = cache_read(path, MAP_CATALOG_BYTES + P2P_SIGNATURE_SIZE, digest, &saved_size);
	if (saved)
	{
		catalog = signed_catalog(saved, saved_size);
		if (catalog && !accept_revision(catalog->serial, digest))
		{
			free(catalog);
			catalog = NULL;
		}
		if (catalog)
		{
			free(revision.unsaved);
			revision.unsaved = NULL;
			authenticated = 1;
		}
	}
	if (revision.unsaved)
	{
		free(saved);
		saved = revision.unsaved;
		saved_size = revision.size;
		catalog = signed_catalog(saved, saved_size);
		if (!catalog)
			return;
		authenticated = 1;
		if (cache_write(path, revision.digest, saved, saved_size))
			revision.unsaved = NULL;
	}
	else if (!saved && !revision.serial && snprintf(legacy, sizeof(legacy), "%s/community-fractumseraph-v1.cache", platform_cache_root()) < (int)sizeof(legacy))
	{
		/* Existing installations can still browse their last offline
		list. Its serial must never overrule a signed revision. */
		saved = cache_read(legacy, MAP_CATALOG_BYTES, digest, &saved_size);
		if (saved)
			catalog = map_catalog_parse(saved, saved_size);
	}
	if (catalog)
	{
		serial = catalog->serial;
		if (previews)
		{
			/* (only the archive supplies pictures. Reuse the signed
			index and archive across menus when both are cached) */
			supplement(catalog, MAP_ARCHIVE, generation, 0);
			if (authenticated && (catalog->supplements & (1 << MAP_ARCHIVE)))
				online = 0;
		}
		else
			supplements(catalog, generation, 0);
		if (previews && online)
			free(catalog);
		else
			publish(generation, catalog, revision.unsaved ? REPOSITORY_UNSAVED :
				online ? REPOSITORY_REFRESHING : REPOSITORY_CACHED);
	}
	else if (previews && !online)
		publish(generation, NULL, REPOSITORY_UNAVAILABLE);
	if (!online || !current(generation))
	{
		if (saved != revision.unsaved)
			free(saved);
		return;
	}

	status = serial ? REPOSITORY_CACHED : REPOSITORY_UNAVAILABLE;
	catalog = NULL;
	/* A matching signature already authenticates the saved bytes. */
	if (fetch_signature(signature) && current(generation))
	{
		if (authenticated && !memcmp(saved, signature, sizeof(signature)))
			status = REPOSITORY_LIVE;
		else
			record = fetch_index(generation, signature, &size);
	}
	if (record)
	{
		catalog = signed_catalog(record, size);
		p2p_blake2b_256(record, size, digest);
		if (catalog && (!authenticated || catalog->serial > serial) && current(generation) &&
			accept_revision(catalog->serial, digest))
		{
			status = REPOSITORY_LIVE;
			replaced = 1;
			revision.unsaved = NULL;
			if (!cache_write(path, digest, record, size))
			{
				platform_log("community maps: cannot save the signed catalogue");
				revision.unsaved = record;
				revision.size = size;
				record = NULL;
			}
		}
		else
		{
			platform_log("community maps: rejected invalid or superseded catalogue");
			free(catalog);
			catalog = NULL;
		}
		free(record);
	}
	/* Each source can refresh independently against the last known
	digests, including when the index server cannot be reached. */
	if (!catalog && serial && current(generation))
	{
		unsigned long offset = authenticated ? P2P_SIGNATURE_SIZE : 0;

		catalog = map_catalog_parse(saved + offset, saved_size - offset);
		if (catalog)
			catalog->authenticated = authenticated;
	}
	if (saved != revision.unsaved)
		free(saved);
	if (revision.unsaved)
		status = REPOSITORY_UNSAVED;
	if (catalog && previews)
		supplement(catalog, MAP_ARCHIVE, generation, 1);
	else if (catalog && !supplements(catalog, generation, 1) && !replaced)
	{
		free(catalog);
		catalog = NULL;
	}
	publish(generation, catalog, status);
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

static unsigned char *preview_pixels(unsigned char const *bytes, unsigned long size,
	unsigned long *width, unsigned long *height)
{
	if (size >= 2 && bytes[0] == 255 && bytes[1] == 216)
		return map_jpeg_decode(bytes, size, width, height);
	return png_decode_rgba(bytes, size, MAP_JPEG_BYTES, MAP_JPEG_SIDE, 4 * MAP_JPEG_SIDE * MAP_JPEG_SIDE,
		width, height);
}

static int preview_read(struct preview_request *request, char const *data, unsigned long size)
{
	struct map_preview *result = &request->result;

	if (result->details)
		return map_archive_description(data, size, request->id, result->description, sizeof(result->description));
	result->rgba = preview_pixels((unsigned char const *)data, size, &result->width, &result->height);
	return result->rgba != NULL;
}

/* Image slots follow the version, even without its listing. The browser
also checks the URL so a changed archive image can replace an older one. */
struct picture_key
{
	unsigned char version[32], source[32];
};

static void picture_path(char path[1080], char const *digest, unsigned char key[32])
{
	p2p_blake2b_256(digest, strlen(digest), key);
	if (snprintf(path, 1080, "%s/community-image-%02x.cache", platform_cache_root(), key[0] % 128) >= 1080)
		path[0] = 0;
}

unsigned char *map_repository_cached_picture(char const *digest, unsigned long *width, unsigned long *height)
{
	char path[1080], *saved;
	unsigned char checksum[32], key[32], *pixels = NULL;
	unsigned long size, prefix = sizeof(struct picture_key);

	picture_path(path, digest, key);
	saved = cache_read(path, MAP_JPEG_BYTES + prefix, checksum, &size);
	if (saved && size > prefix && !memcmp(key, saved, sizeof(key)))
		pixels = preview_pixels((unsigned char const *)saved + prefix, size - prefix, width, height);
	free(saved);
	return pixels;
}

static void *preview_thread(void *argument)
{
	struct preview_request *request = argument;
	int status, details = request->result.details;
	unsigned long maximum = details ? 128 * 1024 : MAP_JPEG_BYTES, size;
	char path[1080], identity[320], *saved, *text = NULL;
	struct picture_key picture;
	unsigned char digest[32], *key = details ? picture.source : (unsigned char *)&picture;
	unsigned long prefix = details ? sizeof(picture.source) : sizeof(picture);

	snprintf(identity, sizeof(identity), "%s/%s", request->result.digest, request->url);
	p2p_blake2b_256(identity, strlen(identity), picture.source);
	if (!details)
		picture_path(path, request->result.digest, picture.version);
	else if (snprintf(path, sizeof(path), "%s/community-details-%02x.cache", platform_cache_root(),
		key[0] % 128) >= (int)sizeof(path))
		path[0] = 0;
	saved = cache_read(path, maximum + prefix, digest, &size);
	if (saved && size > prefix && !memcmp(saved, key, prefix) &&
		preview_read(request, saved + prefix, size - prefix))
		goto done;
	if (request->online && current(request->generation) &&
		platform_https_get(request->url, maximum, 1, &status, &text, &size) &&
		status == 200 && size && size <= maximum && current(request->generation) && preview_read(request, text, size))
	{
		char *record = malloc(size + prefix);

		if (record)
		{
			memcpy(record, key, prefix);
			memcpy(record + prefix, text, size);
			p2p_blake2b_256(record, size + prefix, digest);
			cache_write(path, digest, record, size + prefix);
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
				accepted = repository.requesting = 1;
				pthread_detach(thread);
			}
			else
				free(request);
		}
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
		int online = repository.online, previews = repository.previews;

		pthread_mutex_unlock(&repository.lock);
		refresh(generation, online, previews);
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
	repository.previews = 0;
	repository.checked = 0;
	repository.ready = 0;
	free(repository.preview.rgba);
	memset(&repository.preview, 0, sizeof(repository.preview));
	free(repository.pending);
	repository.pending = NULL;
	repository.state = REPOSITORY_OFFLINE;
	pthread_mutex_unlock(&repository.lock);
}

static void open_repository(int online, int previews)
{
	map_repository_close();
	pthread_mutex_lock(&repository.lock);
	repository.online = online;
	repository.previews = previews;
	repository.open = 1;
	repository.state = online || previews ? REPOSITORY_LOADING : REPOSITORY_OFFLINE;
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

void map_repository_open(int online)
{
	open_repository(online, 0);
}

/* only the menu thread opens and closes the repository */
void map_repository_open_previews(int online)
{
	if (!repository.open)
		open_repository(online, 1);
}

int map_repository_previews_active(void)
{
	return repository.previews;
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
