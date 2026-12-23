/*
MAP_REPOSITORY.C

The worker runs when the test lets it. A refresh can finish after
the player has left the tab and opened it again.
*/

#include "harness.h"
#include "map_repository.h"
#include "monocypher.h"
#include <pthread.h>

#define INDEX "# halo map torrents v1\n# serial "
#define ROW "\nBridge.map\t12345678\t61000\t262144\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t" \
	"blake2b:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\t" \
	"share:bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"

static void *(*worker)(void *);
static char const *answer;
static int requests, reopen;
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
#define pthread_create(t, attr, run, arg) (worker = (run), 0)
#define pthread_detach(thread) ((void)0)
#define SDL_RenamePath(from, to) (remove(to), !rename(from, to))

static int platform_https_get(char const *url, int maximum, int fixed_origin, int *status, char **text, unsigned long *size)
{
	requests++;
	CHECK(!strcmp(url, "https://halomaps.fractumseraph.net/maps/map_torrents.txt") &&
		maximum == MAP_CATALOG_BYTES && fixed_origin, "unexpected request");
	if (reopen)
	{
		map_repository_close();
		map_repository_open(FALSE);
	}
	if (!answer)
		return 0;
	*status = 200;
	*size = strlen(answer);
	*text = malloc(*size + 1);
	strcpy(*text, answer);
	return 1;
}

#include "repository.inc"

static void finish(void)
{
	void *(*run)(void *) = worker;

	worker = NULL;
	run(NULL);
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
	CASE("close")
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
