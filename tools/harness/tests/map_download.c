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
#define platform_save_root() "."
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
	/* Like xbox_files.c, pass the final component to lstat without a
	trailing slash, so it checks a linked folder itself. */
	if (i && out[i - 1] == '/')
		out[i - 1] = 0;
}

static int fetch(char const *url, struct fetched *answer, int maximum)
{
	char expected[80];
	struct map_download progress;

	CHECK(!strcmp(url, !strcmp(scenario, "second") ? "https://halomaps.fractumseraph.net/maps/Second.map" :
		"https://halomaps.fractumseraph.net/maps/Test%20Map.map"), "source");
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
	FILE *file = fopen("maps/Community Maps/Test Map.map", "wb");

	CHECK(file && fwrite("existing", 1, 8, file) == 8 && !fclose(file), "fixture");
}

static void uninstall(char const *case_name)
{
	struct map_download file;
	char const *folder = !strcmp(case_name, "remove-loose") ? "" : "Community Maps";
	char const *name = !strcmp(case_name, "remove-second") ? "Second.map" : "Test Map.map";
	int found;

	CHECK(!map_download_verify() && !map_download_remove(), "removal without a selection");
	found = map_download_managed("maps/", folder, name, sizeof(content));
	CASE("remove-refused")
	{
		CHECK(!found && !map_download_verify(), "unowned file");
		return;
	}
	CHECK(found && !map_download_remove(), "receipt or early removal");
	CASE("remove-reselect")
	{
		CHECK(!map_download_managed("maps/", "..", "Test Map.map", sizeof(content)) &&
			!map_download_verify(), "kept previous selection");
		return;
	}
	CHECK(map_download_verify() && !map_download_remove(), "removed during verification");
	CASE("remove-cancel")
		map_download_cancel();
	CASE("remove-tamper")
	{
		FILE *changed = fopen(transfer.final, "r+b");

		CHECK(changed && fputc(1, changed) == 1 && !fclose(changed), "replace first byte");
	}
	worker(NULL);
	if (!strcmp(case_name, "remove-tamper") || !strcmp(case_name, "remove-wrong-digest"))
	{
		CHECK(map_download_poll(&file) == MAP_DOWNLOAD_MISMATCH, "skipped fresh digest");
		CHECK(!map_download_remove(), "removed changed data");
		return;
	}
	CASE("remove-cancel")
	{
		CHECK(map_download_poll(&file) == MAP_DOWNLOAD_IDLE && !map_download_remove(), "late worker");
		return;
	}
	CHECK(map_download_poll(&file) == MAP_DOWNLOAD_VERIFIED, "file verification");
	CASE("remove-after")
	{
		CHECK(!rename(transfer.final, "old") && !rename("replacement", transfer.final), "swap after hash");
		CHECK(!map_download_remove(), "removed replacement");
		return;
	}
	CASE("remove-record")
	{
		CHECK(!remove(installation.record), "forget receipt");
		CHECK(!map_download_remove(), "removed without record");
		return;
	}
	CASE("remove-late")
	{
		map_download_cancel();
		CHECK(!map_download_remove(), "ignored cancellation");
		return;
	}
	CHECK(map_download_remove() && !map_download_remove(), "remove once");
}

int main(int argc, char **argv)
{
	char const *case_name = scenario = argv[1];
	struct map_catalog *catalog = calloc(1, sizeof(*catalog) + sizeof(struct map_listing));
	struct map_listing *map = catalog->maps, copy;
	struct map_download progress;
	unsigned char hash[32];
	char const *folder = "Community Maps";
	int state, i;

	if (!strncmp(case_name, "remove-", 7))
	{
		free(catalog);
		uninstall(case_name);
		return 0;
	}
	catalog->authenticated = catalog->count = 1;
	strcpy(map->filename, !strcmp(case_name, "second") ? "Second.map" : "Test Map.map");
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
		posix_make_directory("maps/Community Maps");
		CASE("occupied")
			existing();
		else
			posix_make_directory("maps/Community Maps/downloaded_maps.txt");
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
			int expected = !strcmp(case_name, "no-record") ? MAP_INSTALLED_WITHOUT_RECORD : MAP_INSTALLED;

			CHECK(map_download_install() == expected && !map_download_install(), "install once");
			return 0;
		}
	}
	map_download_cancel();
	CHECK(!map_download_install(), "installed after cancellation");
	return 0;
}
