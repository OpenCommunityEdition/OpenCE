/*
MAP_DOWNLOAD.C (test)

Keep the real transport's range and size checks. The fixture supplies the
HTTP status and bytes, and runs the detached worker when the test asks.
*/

#include "harness.h"
#include "map_download.h"
#include "monocypher.h"
#include "custom_edition_folders.h"
#include "posix.h"
#include <pthread.h>
#include <time.h>
#include "response.inc"

#define platform_log(...) ((void)0)
#define pthread_mutex_lock(lock) ((void)0)
#define pthread_mutex_unlock(lock) ((void)0)
#define pthread_create(t, attr, run, arg) (worker = (run), 0)
#define pthread_detach(thread) ((void)0)

static void *(*worker)(void *);
static char const *scenario;
static unsigned char content[2097152 + 8192];
static unsigned long offset;

static void platform_translate_path(char const *path, char *out, unsigned long capacity)
{
	size_t i;

	CHECK(strlen(path) < capacity, "path length");
	strcpy(out, path);
	for (i = 0; out[i]; i++)
		if (out[i] == '\\')
			out[i] = '/';
}

static int fetch(char const *url, struct fetched *answer, int maximum)
{
	char expected[80];
	struct map_download progress;

	CHECK(!strcmp(url, "https://halomaps.fractumseraph.net/maps/Test%20Map.map"), "source");
	CHECK(answer->fixed_origin && maximum > 0 && maximum <= 2097152, "bounds");
	CHECK(map_download_poll(&progress) == MAP_DOWNLOAD_RECEIVING && progress.received == offset, "progress");
	CHECK(answer->range_start == offset + 1 && offset + maximum <= sizeof(content), "offset");
	snprintf(expected, sizeof(expected), "Range: bytes=%lu-%lu\r\n", offset, offset + maximum - 1);
	CHECK(!strcmp(answer->headers, expected), "range");
	if (!strcmp(scenario, "cancel"))
		map_download_cancel();
	if (!strcmp(scenario, "interrupted") && offset)
		return 0;
	answer->status = !strcmp(scenario, "redirect") ? 302 : !strcmp(scenario, "wrong-range") && offset ? 200 : 206;
	answer->body = malloc(maximum + 1);
	memcpy(answer->body, content + offset, maximum);
	answer->size = maximum;
	if (!strcmp(scenario, "short"))
		answer->size--;
	if (!strcmp(scenario, "oversize"))
		answer->size++;
	if (!strcmp(scenario, "tamper") && offset)
		answer->body[0] ^= 1;
	offset += maximum;
	return 1;
}

#include "worker.inc"

static void existing(void)
{
	FILE *file = fopen("maps/Community/Test Map.map", "wb");

	CHECK(file && fwrite("existing", 1, 8, file) == 8 && !fclose(file), "fixture");
}

int main(int argc, char **argv)
{
	char const *case_name = scenario = argv[1];
	struct map_catalog *catalog = calloc(1, sizeof(*catalog) + sizeof(struct map_listing));
	struct map_listing *map = catalog->maps, copy;
	struct map_download progress;
	unsigned char hash[32];
	char const *folder = "Community";
	int state, i;

	catalog->authenticated = catalog->count = 1;
	strcpy(map->filename, "Test Map.map");
	map->bytes = sizeof(content);
	for (i = 0; i < sizeof(content); i++)
		content[i] = (unsigned char)(i % 251);
	crypto_blake2b(hash, 32, content, sizeof(content));
	for (i = 0; i < 32; i++)
		sprintf(map->digest + i * 2, "%02x", hash[i]);
	copy = *map;
	CASE("loose")
		folder = "";
	CASE("unsigned")
		catalog->authenticated = 0;
	CASE("ambiguous")
		map->shared_name = 1;
	CASE("unsafe")
		folder = "..";
	CASE("escape")
		strcpy(map->filename, "../Test Map.map");
	if (!strcmp(case_name, "occupied") || !strcmp(case_name, "blocked"))
	{
		posix_make_directory("maps");
		posix_make_directory("maps/Community");
		CASE("occupied")
			existing();
		else
			posix_make_directory("maps/Community/downloaded_maps.txt");
	}
	state = map_download_start(catalog, !strcmp(case_name, "foreign") ? &copy : map, "maps/", folder);
	if (!strcmp(case_name, "unsigned") || !strcmp(case_name, "foreign") ||
		!strcmp(case_name, "ambiguous") || !strcmp(case_name, "unsafe") ||
		!strcmp(case_name, "occupied") || !strcmp(case_name, "blocked") || !strcmp(case_name, "escape"))
	{
		CHECK(!worker && state != MAP_DOWNLOAD_RECEIVING && !map_download_install(), "refused before request");
		free(catalog);
		return 0;
	}
	CHECK(worker && state == MAP_DOWNLOAD_RECEIVING && !map_download_install(), "started");
	CHECK(map_download_start(catalog, map, "maps/", folder) == MAP_DOWNLOAD_BUSY, "second worker");
	free(catalog);
	CASE("partial")
	{
		FILE *file = fopen(transfer.part, "wb");

		CHECK(file && fputc(1, file) == 1 && !fclose(file), "pre-existing partial");
	}
	worker(NULL);
	state = map_download_poll(&progress);
	CASE("partial")
		CHECK(state == MAP_DOWNLOAD_STORAGE && !offset, "clobbered another transfer");
	else CASE("cancel")
		CHECK(state == MAP_DOWNLOAD_IDLE && offset == 2097152, "cancel did not stop requests");
	else CASE("tamper")
		CHECK(state == MAP_DOWNLOAD_MISMATCH, "wrong contents");
	else if (!strcmp(case_name, "short") || !strcmp(case_name, "oversize") || !strcmp(case_name, "redirect") ||
		!strcmp(case_name, "wrong-range") || !strcmp(case_name, "interrupted"))
		CHECK(state == MAP_DOWNLOAD_NETWORK, "bad reply");
	else
	{
		CHECK(state == MAP_DOWNLOAD_READY && progress.received == sizeof(content), "incomplete");
		CHECK(!posix_plain_entry(transfer.final, 0), "published before approval");
		CASE("race")
		{
			existing();
			CHECK(!map_download_install(), "replaced an existing file");
		}
		else CASE("changed")
		{
			FILE *file = fopen(transfer.part, "ab");

			CHECK(file && fputc(1, file) == 1 && !fclose(file), "change on disk");
			CHECK(!map_download_install(), "accepted changed file");
		}
		else CASE("digest")
		{
			char digest[65];

			memset(digest, '?', sizeof(digest));
			map_repository_file_digest(transfer.part, copy.bytes, digest, active, 0);
			CHECK(!memcmp(digest, copy.digest, sizeof(digest)), "unterminated digest");
		}
		else if (strcmp(case_name, "late"))
		{
			CHECK(map_download_install() && !map_download_install(), "install once");
			return 0;
		}
	}
	map_download_cancel();
	CHECK(!map_download_install(), "installed after cancellation");
	return 0;
}
