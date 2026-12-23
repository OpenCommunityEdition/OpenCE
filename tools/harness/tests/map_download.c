/*
MAP_DOWNLOAD.C (test)

Keep the real transport's range and size checks. The fixture supplies the
HTTP status and bytes, and runs the detached worker when the test asks.
*/

#include "harness.h"
#include "map_download.h"
#include "map_archive.h"
#include "monocypher.h"
#include "custom_edition_folders.h"
#include "posix.h"
#include <pthread.h>
#include <time.h>
#include "response.inc"

#define platform_log(...) ((void)0)
#define platform_save_root() "."
#define pthread_mutex_lock(lock) ((void)0)
static void observe_progress(void);
#define pthread_mutex_unlock(lock) observe_progress()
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

static int zip_requests, last_source, extracted;

static int archive_fetch(char const *url, struct fetched *answer, int maximum, int source)
{
	static char const *const expected[] =
	{
		NULL, "https://maps.halonet.net/maps/Test%20Map.zip", "https://maps2.halonet.net/maps/Test%20Map.zip",
		"https://maps1.halonet.net/maps/Test%20Map.zip"
	};
	unsigned long start = answer->range_start - 1, size;
	char const *case_name = scenario;
	FILE *file;

	CHECK(source >= 1 && source <= 3 && !strcmp(url, expected[source]), "unapproved host");
	CHECK(source == last_source || source == last_source + 1, "skipped or repeated mirror");
	CHECK(answer->fixed_origin && maximum > 0 && maximum <= 2097152, "ZIP range bounds");
	zip_requests++;
	last_source = source;
	if (!strcmp(scenario, "zip-absent") || (!strcmp(scenario, "zip-tertiary") && source == 2))
		return 0;
	CASE("zip-cancel")
		map_download_cancel();
	file = fopen("payload.zip", "rb");
	CHECK(file && !fseek(file, 0, SEEK_END), "fixture");
	size = ftell(file);
	CHECK(start < size && maximum <= size - start, "read outside archive");
	CHECK(!fseek(file, start, SEEK_SET), "seek");
	answer->body = malloc(maximum);
	CHECK(fread(answer->body, 1, maximum, file) == maximum && !fclose(file), "ZIP read");
	answer->size = maximum;
	answer->status = 206;
	if (!strcmp(scenario, "zip-tertiary") && source == 1 && maximum == 30)
		answer->body[0] = '!';
	if (!strcmp(scenario, "zip-secondary") && source == 1 && start > 0 && maximum < 65536)
		answer->status = 503;
	if (!strcmp(scenario, "zip-range"))
		start++;
	if (!strcmp(scenario, "zip-size") && maximum != 30)
		size++;
	snprintf(answer->range, sizeof(answer->range), "bytes %lu-%lu/%lu", start, start + maximum - 1, size);
	CASE("zip-overflow")
		strcpy(answer->range, "bytes 0-29/42949672961");
	CASE("zip-large")
		strcpy(answer->range, "bytes 0-29/1073741825");
	CASE("zip-whole")
		answer->status = 200;
	return 1;
}

static int fetch(char const *url, struct fetched *answer, int maximum)
{
	char expected[80];
	struct map_download progress;

	int state = map_download_poll(&progress);

	CHECK(state == MAP_DOWNLOAD_RECEIVING, "request outside transfer");
	if (progress.source)
		return archive_fetch(url, answer, maximum, progress.source);
	CHECK(!strcmp(url, !strcmp(scenario, "case") ? "https://halomaps.fractumseraph.net/maps/Test%20Map.MAP" :
			!strcmp(scenario, "second") ? "https://halomaps.fractumseraph.net/maps/Second.map" :
		"https://halomaps.fractumseraph.net/maps/Test%20Map.map"), "source");
	CHECK(answer->fixed_origin && maximum > 0 && maximum <= 2097152, "bounds");
	CHECK(progress.received == offset, "progress");
	CHECK(answer->range_start == offset + 1 && offset + maximum <= sizeof(content), "offset");
	snprintf(expected, sizeof(expected), "Range: bytes=%lu-%lu\r\n", offset, offset + maximum - 1);
	CHECK(!strcmp(answer->headers, expected), "range");
	if (!strcmp(scenario, "crash") && offset)
		exit(0);
	if (!strcmp(scenario, "cancel"))
		map_download_cancel();
	if ((!strcmp(scenario, "interrupted") || !strcmp(scenario, "zip-stored")) && offset)
		return 0;
	answer->status = !strcmp(scenario, "redirect") ? 302 : !strcmp(scenario, "wrong-range") && offset ? 200 : 206;
	answer->body = malloc(maximum + 1);
	memcpy(answer->body, content + offset, maximum);
	answer->size = maximum;
	if (!strcmp(scenario, "short"))
		answer->size--;
	if (!strcmp(scenario, "oversize"))
		answer->size++;
	if (!strncmp(scenario, "zip-", 4) && strcmp(scenario, "zip-direct") &&
		strcmp(scenario, "zip-recover") && strcmp(scenario, "zip-stored"))
		answer->status = 404;
	if ((!strcmp(scenario, "tamper") || !strcmp(scenario, "zip-recover")) && offset)
		answer->body[0] ^= 1;
	offset += maximum;
	return 1;
}

#include "worker.inc"

static void observe_progress(void)
{
	if (!extracted && transfer.state == MAP_DOWNLOAD_EXTRACTING && transfer.progress.received)
	{
		extracted = 1;
		if (!strcmp(scenario, "zip-stop"))
			map_download_cancel();
	}
}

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
		char digest[65];

		CHECK(!rename(transfer.final, "old") && !rename("replacement", transfer.final), "swap after hash");
		CHECK(!map_download_picture_digest(transfer.final, sizeof(content), digest), "replacement inherited artwork");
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

	CASE("recover")
	{
		map_download_recover("maps/");
		return 0;
	}
	CASE("lock")
	{
		FILE *ready;

		CHECK(open_journal(), "could not lock save");
		ready = fopen("ready", "w");
		CHECK(ready && !fclose(ready), "ready");
		getchar();
		close_journal(1);
		return 0;
	}
	CASE("interrupted-remove")
	{
		CHECK(map_download_managed("maps/", folder, "Test Map.map", sizeof(content)), "receipt");
		strcpy(transfer.listing.digest, installation.digest);
		transfer.listing.bytes = installation.bytes;
		CHECK(open_journal() && checkpoint(1, installation.stamp), "removal record");
		CHECK(!rename(transfer.final, "maps/Community Maps/.Test Map.map.removing"), "interrupted removal");
		return 0;
	}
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
	if (!strncmp(case_name, "zip-", 4))
	{
		strcpy(!strcmp(case_name, "zip-hint") ? map->zip_hint : map->halonet, "Test Map.zip");
		map->shared_name = !strcmp(case_name, "zip-only");
	}
	CASE("case")
	{
		strcpy(map->filename, "Test Map.MAP");
		folder = "community MAPS";
	}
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
	CASE("busy")
	{
		CHECK(!worker && state == MAP_DOWNLOAD_STORAGE, "concurrent transfer");
		return 0;
	}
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
	if (!strcmp(case_name, "partial") || !strcmp(case_name, "zip-blocked"))
	{
		FILE *file = fopen(transfer.part, "wb");

		CHECK(file && fputc(1, file) == 1 && !fclose(file), "pre-existing partial");
	}
	worker(NULL);
	state = map_download_poll(&progress);
	if (!strncmp(case_name, "zip-", 4))
	{
		int source = !strcmp(case_name, "zip-secondary") ? 2 : !strcmp(case_name, "zip-tertiary") ? 3 : 1;

		if (!strcmp(case_name, "zip-cancel") || !strcmp(case_name, "zip-stop"))
		{
			CHECK(state == MAP_DOWNLOAD_IDLE && last_source == 1 &&
				(!strcmp(case_name, "zip-stop") ? extracted : zip_requests == 1), "continued after cancel");
		}
		else CASE("zip-large")
			CHECK(state == MAP_DOWNLOAD_ARCHIVE && zip_requests == 3 && last_source == 3, "read oversized ZIP");
		else if (!strcmp(case_name, "zip-bad") || !strcmp(case_name, "zip-digest"))
			CHECK(last_source == 3 && state == (!strcmp(case_name, "zip-bad") ?
				MAP_DOWNLOAD_ARCHIVE : MAP_DOWNLOAD_MISMATCH), "accepted bad archive or skipped mirror");
		else if (!strcmp(case_name, "zip-range") || !strcmp(case_name, "zip-size") ||
			!strcmp(case_name, "zip-absent") || !strcmp(case_name, "zip-whole") || !strcmp(case_name, "zip-overflow"))
			CHECK(state == MAP_DOWNLOAD_NETWORK && last_source == 3, "range check");
		else CASE("zip-direct")
		{
			CHECK(!zip_requests && state == MAP_DOWNLOAD_READY && map_download_install() == MAP_INSTALLED,
				"left working primary");
			return 0;
		}
		else CASE("zip-blocked")
			CHECK(!zip_requests && !offset && state == MAP_DOWNLOAD_STORAGE, "retried local failure");
		else
		{
			CHECK(state == MAP_DOWNLOAD_READY && last_source == source && extracted &&
				progress.source == source && progress.received == sizeof(content), "wrong source or progress");
			CHECK(!strcmp(case_name, "zip-only") ? !offset : offset > 0, "unexpected direct attempt");
			CHECK(map_download_install() == MAP_INSTALLED, "missing install record");
			return 0;
		}
		CHECK(!map_download_install(), "published failed download");
		return 0;
	}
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
		CASE("abandoned")
			return 0;
		if (!strcmp(case_name, "swap") || !strcmp(case_name, "swap-cancel"))
		{
			FILE *file;
			CHECK(!rename(transfer.part, "saved"), "move staged map");
			file = fopen(transfer.part, "wbx");
			CHECK(file && fwrite(content, 1, sizeof(content), file) == sizeof(content) && !fclose(file), "replace stage");
			CASE("swap")
				CHECK(!map_download_install(), "published another process's copy");
			map_download_cancel();
			CHECK(posix_plain_entry(transfer.part, 0), "cancel deleted replacement");
			return 0;
		}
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
			char digest[65];

			CHECK(map_download_install() == expected && !map_download_install(), "install once");
			CHECK(map_download_picture_digest(transfer.progress.destination, copy.bytes, digest) ==
				(expected == MAP_INSTALLED), "picture requires the file's own receipt");
			if (expected == MAP_INSTALLED)
				CHECK(!strcmp(digest, copy.digest) && !installation.selected &&
					!map_download_picture_digest(transfer.progress.destination, copy.bytes - 1, digest),
					"picture changed management state or matched another size");
			return 0;
		}
	}
	map_download_cancel();
	CHECK(!map_download_install(), "installed after cancellation");
	return 0;
}
