/*
MAP_REPOSITORY.C

The worker runs when the test lets it. A refresh can finish after
the player has left the tab and opened it again.
*/

#include "harness.h"
#include "map_repository.h"
#include "monocypher.h"
#include "monocypher-ed25519.h"
#include "map_jpeg.h"
#define png_decode_rgba(...) NULL
#include <pthread.h>

#define INDEX "# halo map torrents v1\n# serial "
#define ROW "\nBridge.map\t12345678\t61000\t262144\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t" \
	"blake2b:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t" \
	"share:bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"

static void *(*worker)(void *);
static char const *answer;
enum { NO_SIGNATURE = 1, WRONG_CONTEXT, UNKNOWN_KEY, RECOVERY_KEY, BAD_HEX, SHORT_SIGNATURE, EXTRA_TEXT };
static int fail_write, fail_thread;
static int requests, signatures, reopen, signing;
static unsigned char catalogue_keys[2][32], signing_keys[3][64];
static void *job;
static char const *requested_url;
static int maximum_bytes;
static unsigned long image_bytes;
static char const *archive;
static char const *halonet;
struct posix_file_information { unsigned long size_low, size_high; };

static int posix_stat(char const *path, struct posix_file_information *info)
{
	FILE *file = fopen(path, "rb");

	if (!file)
		return -1;
	fseek(file, 0, SEEK_END);
	info->size_low = ftell(file);
	info->size_high = 0;
	fclose(file);
	return 0;
}

#define platform_translate_path(path, native, size) snprintf(native, size, "%s", path)
#define platform_cache_root() "."
#define platform_log(...) ((void)0)
#define posix_plain_entry(path, folder) 1
#define p2p_blake2b_256(text, size, digest) crypto_blake2b(digest, 32, (unsigned char const *)(text), size)
#define pthread_mutex_lock(lock) ((void)0)
#define pthread_mutex_unlock(lock) ((void)0)
#define pthread_create(t, attr, run, arg) (fail_thread ? 1 : (worker = (run), job = (arg), 0))
#define pthread_detach(thread) ((void)0)
#define SDL_RenamePath(from, to) (!fail_write && (remove(to), !rename(from, to)))

static char const *sign_index(void)
{
	static char hex[132];
	char message[1024];
	unsigned char sig[64];
	int i, key = signing == UNKNOWN_KEY ? 2 : signing == RECOVERY_KEY ? 1 : 0;

	if (!answer || signing == NO_SIGNATURE)
		return NULL;
	snprintf(message, sizeof(message), "fractum-halo-map-index 1\n%s", answer);
	if (signing == WRONG_CONTEXT)
		message[0] = 'X';
	crypto_ed25519_sign(sig, signing_keys[key], (unsigned char *)message, strlen(message));
	for (i = 0; i < 64; i++)
		snprintf(hex + i * 2, 3, "%02x", sig[i]);
	strcpy(hex + 128, "\n");
	if (signing == BAD_HEX) hex[10] = 'z';
	if (signing == SHORT_SIGNATURE) hex[127] = 0;
	if (signing == EXTRA_TEXT) hex[128] = 'x';
	return hex;
}

#define PUBLIC_INDEX "https://raw.githubusercontent.com/FractumSeraph/OpenCE/map-index/map_torrents.txt"

static int platform_https_get(char const *url, int maximum, int fixed_origin, int *status, char **text, unsigned long *size)
{
	char const *body = answer;

	CHECK(fixed_origin, "redirects allowed");
	if (!strcmp(url, PUBLIC_INDEX ".sig"))
	{
		CHECK(maximum == 130, "unbounded signature");
		signatures++;
		body = sign_index();
	}
	else if (requested_url)
	{
		requests++;
		CHECK(!strcmp(url, requested_url) && maximum == maximum_bytes, "unapproved preview request");
	}
	else
	{
		requests++;
		CHECK(maximum == MAP_CATALOG_BYTES, "wrong limit");
		if (!strcmp(url, "https://halomaps.fractumseraph.net/"))
			body = archive;
		else if (!strcmp(url, "https://maps.halonet.net/index.php?fulllist=y"))
			body = halonet;
		else
			CHECK(!strcmp(url, PUBLIC_INDEX), "unexpected request");
	}
	if (reopen)
	{
		map_repository_close();
		map_repository_open(FALSE);
	}
	if (!body)
		return 0;
	*status = 200;
	*size = image_bytes ? image_bytes : strlen(body);
	*text = malloc(*size + 1);
	memcpy(*text, body, *size);
	(*text)[*size] = 0;
	return 1;
}

#include "repository.inc"

static void finish(void)
{
	void *(*run)(void *) = worker;

	worker = NULL;
	run(job);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	struct map_catalog *list;
	int status, key;

	for (key = 0; key < 3; key++)
	{
		unsigned char seed[32] = { 0 }, public_key[32];

		seed[0] = (unsigned char)(key + 1);
		crypto_ed25519_key_pair(signing_keys[key], public_key, seed);
		if (key < 2)
			memcpy(catalogue_keys[key], public_key, 32);
	}
	map_repository_open(FALSE);
	finish();
	CHECK(!map_repository_take(&status) && status == REPOSITORY_OFFLINE && !requests, "offline");
	answer = INDEX "1795803150" ROW;
	CASE("unsigned")
	{
		signing = NO_SIGNATURE;
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(!list && !requests && signatures == 1 && status == REPOSITORY_UNAVAILABLE, "a missing signature authorised an index");
		return 0;
	}
	else CASE("signature")
	{
		int bad[] = { WRONG_CONTEXT, UNKNOWN_KEY, BAD_HEX, SHORT_SIGNATURE, EXTRA_TEXT };
		size_t i;

		for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
		{
			signing = bad[i];
			map_repository_open(TRUE);
			finish();
			CHECK(!map_repository_take(&status) && status == REPOSITORY_UNAVAILABLE, "accepted invalid signature");
		}
		signing = RECOVERY_KEY;
		answer = INDEX "1795803143" ROW;
		map_repository_open(TRUE);
		finish();
		CHECK(!map_repository_take(&status), "accepted a release older than the build minimum");
		answer = INDEX "1795803144" ROW;
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && list->authenticated && status == REPOSITORY_LIVE, "recovery key");
		free(list);
		return 0;
	}
	else CASE("legacy")
	{
		char old[] = INDEX "4294967295" ROW;
		unsigned char digest[32];

		p2p_blake2b_256(old, strlen(old), digest);
		CHECK(cache_write("community-fractumseraph-v1.cache", digest, old, strlen(old)), "legacy cache");
		map_repository_open(FALSE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && !list->authenticated && status == REPOSITORY_CACHED && !requests && !signatures, "legacy offline");
		free(list);
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && list->authenticated && list->serial == 1795803150, "unsigned serial pinned the browser");
		free(list);
		return 0;
	}
	else CASE("picture")
	{
		struct map_listing listing = { 0 };
		struct map_preview preview;
		unsigned char encoded[256], *pixels, id[32];
		char path[1080], other[1080];
		unsigned long width, height;
		int before, n;

		map_repository_open(TRUE);
		finish();
		free(map_repository_take(&status));
		listing.archived = 1;
		listing.halomaps = 5;
		strcpy(listing.digest, "version");
		strcpy(listing.image, "preview.jpg");
		requested_url = "https://halomaps.fractumseraph.net/img/lg/preview.jpg";
		maximum_bytes = MAP_JPEG_BYTES;
		image_bytes = solid(encoded, 3);
		answer = (char *)encoded;
		CHECK(map_repository_request(&listing, 0), "request image");
		finish();
		CHECK(map_repository_take_preview(&preview) && preview.rgba, "browser preview");
		free(preview.rgba);
		map_repository_close();
		before = requests;
		pixels = map_repository_cached_picture(listing.digest, &width, &height);
		CHECK(pixels && pixels[0] == 128 && width == 7 && height == 5, "offline picture");
		free(pixels);
		picture_path(path, listing.digest, id);
		for (n = 0; n < 4096; n++)
		{
			snprintf(listing.digest, sizeof(listing.digest), "other%d", n);
			picture_path(other, listing.digest, id);
			if (!strcmp(path, other))
				break;
		}
		CHECK(n < 4096 && !map_repository_cached_picture(listing.digest, &width, &height), "slot collision");
		CHECK(requests == before && !worker, "ballot made a request");
		return 0;
	}
	else CASE("preview")
	{
		struct map_listing listing = { 0 };
		struct map_preview preview;

		map_repository_open(TRUE);
		finish();
		free(map_repository_take(&status));
		listing.archived = 1;
		listing.halomaps = 5;
		strcpy(listing.digest, "digest");
		strcpy(listing.image, "../x.jpg");
		CHECK(!map_repository_request(&listing, 0), "unsafe path");
		maximum_bytes = 128 * 1024;
		requested_url = "https://halomaps.fractumseraph.net/html/5.html";
		answer = "<a href=\"../saved/5.html\">page</a><h2>Description</h2><p>Hello</p>";
		fail_thread = 1;
		CHECK(!map_repository_request(&listing, 1), "failed worker accepted");
		fail_thread = 0;
		CHECK(map_repository_request(&listing, 1) && !map_repository_request(&listing, 1), "unbounded queue");
		finish();
		CHECK(map_repository_take_preview(&preview) && !strcmp(preview.description, "Hello"), "description");
		map_repository_open(FALSE);
		finish();
		free(map_repository_take(&status));
		CHECK(map_repository_request(&listing, 1), "cache read");
		finish();
		CHECK(map_repository_take_preview(&preview) && !strcmp(preview.description, "Hello") && requests == 3,
			"offline preview");
		strcpy(listing.digest, "another version");
		CHECK(map_repository_request(&listing, 1), "another version");
		finish();
		CHECK(map_repository_take_preview(&preview) && !*preview.description, "wrong cached version");
		CHECK(map_repository_request(&listing, 1), "late preview");
		map_repository_close();
		finish();
		CHECK(!map_repository_take_preview(&preview) && requests == 3, "published cancelled work");
		return 0;
	}
	else CASE("address")
	{
		struct map_urls urls;
#ifndef HALO_WEB
		struct map_listing copy;
#endif
		char file[512];

		snprintf(file, sizeof(file), INDEX "1795803151\nIce #1 (80%%).map%s", strchr(ROW, '\t'));
		answer = file;
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && list->count == 1 && list->authenticated, "authenticated index");
		strcpy(list->maps[0].display, "https://outside.example/");
		strcpy(list->maps[0].halonet, "Ice #1.zip");
		CHECK(map_repository_urls(list, list->maps, &urls) &&
			!strcmp(urls.url[MAP_DIRECT], "https://halomaps.fractumseraph.net/maps/Ice%20%231%20%2880%25%29.map"),
			"direct URL");
#ifdef HALO_WEB
		CHECK(!*urls.url[1] && !*urls.url[2] && !*urls.url[3], "web ZIP download");
		list->maps[0].shared_name = 1;
		CHECK(!map_repository_urls(list, list->maps, &urls), "ambiguous web download");
#else
		CHECK(!strcmp(urls.url[1], "https://maps.halonet.net/maps/Ice%20%231.zip") &&
			!strcmp(urls.url[2], "https://maps2.halonet.net/maps/Ice%20%231.zip") &&
			!strcmp(urls.url[3], "https://maps1.halonet.net/maps/Ice%20%231.zip"), "fixed hosts");
		copy = list->maps[0];
		CHECK(!map_repository_urls(list, &copy, &urls) && !*urls.url[1], "detached listing");
		list->maps[0].shared_name = 1;
		CHECK(map_repository_urls(list, list->maps, &urls) && !*urls.url[0] && *urls.url[1], "only signed ZIP");
		memset(list->maps[0].halonet, '#', sizeof(list->maps[0].halonet) - 5);
		strcpy(list->maps[0].halonet + sizeof(list->maps[0].halonet) - 5, ".zip");
		CHECK(map_repository_urls(list, list->maps, &urls) && strstr(urls.url[3], "%23.zip"), "long ZIP name");
		strcpy(list->maps[0].halonet, "../other.zip");
		CHECK(!map_repository_urls(list, list->maps, &urls), "path in ZIP reference");
		list->maps[0].halonet[0] = 0;
		strcpy(list->maps[0].zip_hint, "Ice.zip");
		CHECK(!map_repository_urls(list, list->maps, &urls), "inferred ZIP for ambiguous name");
		list->maps[0].shared_name = 0;
		CHECK(map_repository_urls(list, list->maps, &urls) && *urls.url[1], "missing fallback");
#endif
		list->authenticated = 0;
		CHECK(!map_repository_urls(list, list->maps, &urls) && !*urls.url[0] && !*urls.url[1], "unsigned catalogue");
		free(list);
		return 0;
	}
	else if (!strcmp(case_name, "sources") || !strcmp(case_name, "ballot"))
	{
		char row[] = INDEX "1795803151" ROW;
		char file[512];

		row[strlen(row) - 1] = 0;
		snprintf(file, sizeof(file), "%s\thalomaps:5\thalonet:Map.zip\n", row);
		answer = file;
		archive = "<div class=\"card\"><a href=\"html/5.html\"><img loading=lazy src=\"img/lg/x.jpg\"></a>"
			"<div class=\"b\"><a href=\"html/5.html\"><b>Bridge</b></a></div></div>\n</html>";
		halonet = "<tr><td><a href=\"/maps/Map.zip\">Map</a></td><td>CE</td><td>Campaign</td></tr>\n</table>";
		CASE("ballot")
		{
			map_repository_open_previews(TRUE);
			CHECK(!map_repository_previews_active(), "ballot interrupted the browser");
			map_repository_close();
			map_repository_open_previews(FALSE);
			finish();
			CHECK(!map_repository_take(&status) && status == REPOSITORY_UNAVAILABLE && !requests && !signatures,
				"offline ballot without a cache");
			map_repository_close();
			map_repository_open_previews(TRUE);
			finish();
			list = map_repository_take(&status);
			CHECK(map_repository_previews_active() && list && list->authenticated &&
				!strcmp(list->maps[0].image, "x.jpg") && requests == 2 && signatures == 1,
				"cold ballot needs only the signed index and archive");
			free(list);
			map_repository_close();
			map_repository_open_previews(TRUE);
			finish();
			list = map_repository_take(&status);
			CHECK(list && list->maps[0].archived && requests == 2 && signatures == 1,
				"next ballot fetched the same listings");
			free(list);
			map_repository_open(FALSE);
			finish();
			CHECK(!map_repository_previews_active(), "ballot retained the join prompt's repository");
			free(map_repository_take(&status));
			return 0;
		}
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(requests == 3 && list && list->count == 1 && list->maps[0].archived &&
			list->maps[0].in_halonet && list->maps[0].category == MAP_SOLO, "all sources by default");
		free(list);
		archive = NULL;
		halonet = "<tr><td><a href=\"/maps/Map.zip\">Map</a></td><td>CE</td><td>Multiplayer</td></tr>\n</table>";
		answer = NULL;
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(requests == 5 && list && list->count == 1 && list->maps[0].archived &&
			list->maps[0].in_halonet && list->maps[0].category == MAP_MULTIPLAYER &&
			status == REPOSITORY_CACHED, "failed independent refresh");
		free(list);
		answer = file;
		halonet = "<tr><td><a href=\"/maps/Map.zip\">Map</a></td><td>CE</td><td>Campaign</td></tr>\n";
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(requests == 7 && signatures == 3 && list && status == REPOSITORY_LIVE &&
			list->maps[0].category == MAP_MULTIPLAYER, "partial table replaced the saved copy");
		free(list);
		map_repository_open(FALSE);
		finish();
		list = map_repository_take(&status);
		CHECK(requests == 7 && signatures == 3 && list && list->maps[0].in_halonet && !strcmp(list->maps[0].image, "x.jpg") &&
			list->maps[0].category == MAP_MULTIPLAYER, "offline");
		free(list);
		return 0;
	}
	else CASE("close")
	{
		reopen = 1;
		map_repository_open(TRUE);
		CHECK(!map_repository_take(&status) && status == REPOSITORY_LOADING, "blocked menu");
		finish();
		CHECK(!map_repository_take(&status) && status == REPOSITORY_OFFLINE && !requests && signatures == 1, "late reply");
		return 0;
	}
	else CASE("digest")
	{
		FILE *file = fopen("sample.map", "wb");
		char digest[65];

		fputs("abc", file);
		fclose(file);
		CHECK(!map_repository_digest("sample.map", 3, digest), "synchronous read");
		finish();
		CHECK(map_repository_digest("sample.map", 3, digest) &&
			!strcmp(digest, "bddd813c634239723171ef3fee98579b94964e3bb1cb3e427262c8c068d52319"), "file digest");
		CHECK(!map_repository_digest("sample.map", 2, digest), "wrong length");
		finish();
		CHECK(map_repository_digest("sample.map", 2, digest) && !*digest, "hashed a prefix");
		return 0;
	}
	map_repository_open(TRUE);
	finish();
	list = map_repository_take(&status);
	CHECK(list && list->serial == 1795803150 && status == REPOSITORY_LIVE &&
		requests == 2 && signatures == 1 && list->authenticated, "live and HaloNet hints");
	free(list);
	CASE("offline")
	{
		map_repository_open(FALSE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && status == REPOSITORY_CACHED && requests == 2 && signatures == 1 && list->authenticated, "offline requested refresh");
		free(list);
	}
	else CASE("unsaved")
	{
		int i;

		fail_write = 1;
		for (i = 0; i < 3; i++)
		{
			answer = i == 0 ? INDEX "1795803152" ROW : i == 1 ? INDEX "1795803151" ROW :
				INDEX "1795803152" ROW "# alternate\n";
			map_repository_open(TRUE);
			finish();
			list = map_repository_take(&status);
			CHECK(list && list->serial == 1795803152 && status == REPOSITORY_UNSAVED, "lost unsaved index");
			free(list);
		}
		fail_write = 0;
		map_repository_open(FALSE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && list->serial == 1795803152 && status == REPOSITORY_CACHED, "cache retry");
		free(list);
	}
	else CASE("refresh")
	{
		char const *bad[] = { NULL, INDEX "1795803149" ROW, INDEX "1795803150" ROW "# changed\n",
			INDEX "1795803151" ROW "bad\n" };
		int i;

		for (i = 0; i < 4; i++)
		{
			answer = bad[i];
			map_repository_open(TRUE);
			finish();
			list = map_repository_take(&status);
			CHECK(list && list->serial == 1795803150 && status == REPOSITORY_CACHED, "lost cached revision");
			free(list);
		}
		answer = INDEX "1795803151" ROW;
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && list->serial == 1795803151 && status == REPOSITORY_LIVE, "failed replacement");
		free(list);
	}
	else CASE("tamper")
	{
		unsigned char digest[32];
		unsigned long size;
		char *data = cache_read(map_repository_provider.cache, MAP_CATALOG_BYTES, digest, &size);

		CHECK(data && size > 64, "signed cache missing");
		data[0] ^= 1;
		p2p_blake2b_256(data, size, digest);
		CHECK(cache_write(map_repository_provider.cache, digest, data, size), "rewriting local checksum");
		free(data);
		/* A restart leaves the signature as the only guard. */
		memset(&revision, 0, sizeof(revision));
		map_repository_open(FALSE);
		finish();
		CHECK(!map_repository_take(&status), "local digest replaced provider signature");
	}
	else CASE("damaged")
	{
		FILE *file = fopen(map_repository_provider.cache, "r+b");

		CHECK(file, "cache absent");
		fputc(0, file);
		fputc(0, file);
		fclose(file);
		answer = NULL;
		map_repository_open(TRUE);
		finish();
		CHECK(!map_repository_take(&status) && status == REPOSITORY_UNAVAILABLE, "bad cache");
	}
	else return 2;
	map_repository_close();
	return 0;
}
