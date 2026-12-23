/*
MAP_REPOSITORY.C

The worker runs when the test lets it. A refresh can finish after
the player has left the tab and opened it again.
*/

#include "harness.h"
#include "map_repository.h"
#include "monocypher.h"
#include "map_jpeg.h"
#define png_decode_rgba(...) NULL
#include <pthread.h>

#define INDEX "# halo map torrents v1\n# serial "
#define ROW "\nBridge.map\t12345678\t61000\t262144\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t" \
	"blake2b:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t" \
	"share:bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"

static void *(*worker)(void *);
static char const *answer;
static int requests, reopen;
static void *job;
static char const *requested_url;
static int maximum_bytes;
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
#define platform_save_root() "."
#define platform_log(...) ((void)0)
#define posix_plain_entry(path, folder) 1
#define p2p_blake2b_256(text, size, digest) crypto_blake2b(digest, 32, (unsigned char const *)(text), size)
#define pthread_mutex_lock(lock) ((void)0)
#define pthread_mutex_unlock(lock) ((void)0)
#define pthread_create(t, attr, run, arg) (worker = (run), job = (arg), 0)
#define pthread_detach(thread) ((void)0)
#define SDL_RenamePath(from, to) (remove(to), !rename(from, to))

static int platform_https_get(char const *url, int maximum, int fixed_origin, int *status, char **text, unsigned long *size)
{
	char const *body = answer;

	requests++;
	CHECK(fixed_origin, "redirects allowed");
	if (requested_url)
		CHECK(!strcmp(url, requested_url) && maximum == maximum_bytes, "unapproved preview request");
	else
	{
		CHECK(maximum == MAP_CATALOG_BYTES, "wrong limit");
		if (!strcmp(url, "https://halomaps.fractumseraph.net/"))
			body = archive;
		else if (!strcmp(url, "https://maps.halonet.net/index.php?fulllist=y"))
			body = halonet;
		else
			CHECK(!strcmp(url, "https://halomaps.fractumseraph.net/maps/map_torrents.txt"), "unexpected request");
	}
	if (reopen)
	{
		map_repository_close();
		map_repository_open(FALSE);
	}
	if (!body)
		return 0;
	*status = 200;
	*size = strlen(body);
	*text = malloc(*size + 1);
	strcpy(*text, body);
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
	int status;

	map_repository_open(FALSE);
	finish();
	CHECK(!map_repository_take(&status) && status == REPOSITORY_OFFLINE && !requests, "offline");
	answer = INDEX "10" ROW;
	CASE("preview")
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
		CHECK(map_repository_request(&listing, 1) && !map_repository_request(&listing, 1), "unbounded queue");
		finish();
		CHECK(map_repository_take_preview(&preview) && !strcmp(preview.description, "Hello"), "description");
		map_repository_open(FALSE);
		finish();
		free(map_repository_take(&status));
		CHECK(map_repository_request(&listing, 1), "cache read");
		finish();
		CHECK(map_repository_take_preview(&preview) && !strcmp(preview.description, "Hello") && requests == 2,
			"offline preview");
		strcpy(listing.digest, "another version");
		CHECK(map_repository_request(&listing, 1), "another version");
		finish();
		CHECK(map_repository_take_preview(&preview) && !*preview.description, "wrong cached version");
		CHECK(map_repository_request(&listing, 1), "late preview");
		map_repository_close();
		finish();
		CHECK(!map_repository_take_preview(&preview) && requests == 2, "published cancelled work");
		return 0;
	}
	else CASE("sources")
	{
		char row[] = INDEX "11" ROW;
		char file[512];

		row[strlen(row) - 1] = 0;
		snprintf(file, sizeof(file), "%s\thalomaps:5\thalonet:Map.zip\n", row);
		answer = file;
		archive = "<div class=\"card\"><a href=\"html/5.html\"><img loading=lazy src=\"img/lg/x.jpg\"></a>"
			"<div class=\"b\"><a href=\"html/5.html\"><b>Bridge</b></a></div></div>\n</html>";
		halonet = "<tr><td><a href=\"/maps/Map.zip\">Map</a></td><td>CE</td><td>Campaign</td></tr>\n</table>";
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
		CHECK(requests == 6 && list && list->count == 1 && list->maps[0].archived &&
			list->maps[0].in_halonet && list->maps[0].category == MAP_MULTIPLAYER &&
			status == REPOSITORY_CACHED, "failed independent refresh");
		free(list);
		answer = file;
		halonet = "<tr><td><a href=\"/maps/Map.zip\">Map</a></td><td>CE</td><td>Campaign</td></tr>\n";
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(requests == 9 && list && status == REPOSITORY_LIVE &&
			list->maps[0].category == MAP_MULTIPLAYER, "partial table replaced the saved copy");
		free(list);
		map_repository_open(FALSE);
		finish();
		list = map_repository_take(&status);
		CHECK(requests == 9 && list && list->maps[0].in_halonet && !strcmp(list->maps[0].image, "x.jpg") &&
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
		CHECK(!map_repository_take(&status) && status == REPOSITORY_OFFLINE && requests == 1, "late reply");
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
	CHECK(list && list->serial == 10 && status == REPOSITORY_LIVE && requests == 1, "live");
	free(list);
	CASE("offline")
	{
		map_repository_open(FALSE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && status == REPOSITORY_CACHED && requests == 1, "offline requested refresh");
		free(list);
	}
	else CASE("refresh")
	{
		char const *bad[] = { NULL, INDEX "9" ROW, INDEX "10" ROW "# changed\n", INDEX "11" ROW "bad\n" };
		int i;

		for (i = 0; i < 4; i++)
		{
			answer = bad[i];
			map_repository_open(TRUE);
			finish();
			list = map_repository_take(&status);
			CHECK(list && list->serial == 10 && status == REPOSITORY_CACHED, "lost cached revision");
			free(list);
		}
		answer = INDEX "11" ROW;
		map_repository_open(TRUE);
		finish();
		list = map_repository_take(&status);
		CHECK(list && list->serial == 11 && status == REPOSITORY_LIVE, "failed replacement");
		free(list);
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
