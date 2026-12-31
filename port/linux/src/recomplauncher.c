/*
RECOMPLAUNCHER.C

Desktop preparation (RecompLauncher developer guide, prepare and
keeps_copy). Only a complete maps folder gets published. The receipt
describes this import, not whether the original disc is unmodified.
*/

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)

#include "recomplauncher.h"
#include "posix.h"
#include "sha256.h"
#include "xiso.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif

#define MAPS "maps"
#define STAGE ".opence-staging"
#define PREVIOUS ".opence-previous"
#define RECEIPT ".opence-prepared"
#define COPYING ".opence-copying"
#define RECEIPT_VERSION "OpenCE maps 1 "
#define DIGEST_SIZE 65

struct imported_file
{
	char name[XISO_STAGED_NAME_LENGTH + 1];
	char stamp[POSIX_DOWNLOAD_STAMP];
	char digest[DIGEST_SIZE];
	unsigned long long size;
};

struct imported_maps
{
	char image[DIGEST_SIZE];
	char receipt_stamp[POSIX_DOWNLOAD_STAMP];
	int count;
	/* (the disc's files, optional loading picture and receipt during recovery) */
	struct imported_file files[XISO_MAXIMUM_ENTRIES + 2];
};

struct import_progress
{
	FILE *record;
	int percent;
};

/* ---------- identity */

static void progress(int percent, const char *message)
{
	printf("progress %d.%02d %s\n", percent / 100, percent % 100, message);
	fflush(stdout);
}

static void copy_progress(void *context, const char *file, unsigned long long done, unsigned long long total)
{
	struct import_progress *copy = context;
	int percent = 25 + (int)(done * 50 / total);

	if (percent != copy->percent)
	{
		copy->percent = percent;
		progress(percent, "Copying Xbox maps");
	}
}

static int file_digest(int descriptor, char *digest, unsigned long long *size, int image)
{
	struct posix_file_information info;
	struct sha256 hash;
	unsigned char bytes[32], *buffer;
	int count, index, percent = 0;
	unsigned long long length;

	if (posix_fstat(descriptor, &info) || (info.flags & _posix_file_is_directory))
		return 0;
	length = ((unsigned long long)info.size_high << 32) | info.size_low;
	buffer = malloc(1024 * 1024);
	if (!buffer)
		return 0;
	sha256_begin(&hash);
	*size = 0;
	for (;;)
	{
		count = (int)read(descriptor, buffer, 1024 * 1024);
		if (count < 0 && errno == EINTR)
			continue;
		if (count <= 0)
			break;
		sha256_add(&hash, buffer, count);
		*size += count;
		if (*size > length)
			break;
		if (image && *size / (length / 25 + 1) > (unsigned)percent)
		{
			percent = (int)(*size / (length / 25 + 1));
			progress(percent, "Checking the disc image");
		}
	}
	free(buffer);
	if (count || *size != length)
		return 0;
	sha256_end(&hash, bytes);
	for (index = 0; index < 32; index++)
		snprintf(digest + index * 2, 3, "%02x", bytes[index]);
	return 1;
}

static int file_order(const void *a, const void *b)
{
	const struct imported_file *first = a;
	const struct imported_file *second = b;

	return strcmp(first->name, second->name);
}

/* Never take a path from a receipt. Compare it with the files actually
present, including their sizes and contents. */
static int inventory(const char *folder, struct imported_maps *maps, int staging)
{
	char name[260], path[320], stamp[POSIX_DOWNLOAD_STAMP];
	int index, menu = 0;
	void *directory;

	if (!posix_plain_entry(folder, 1) || !(directory = posix_directory_open(folder)))
		return 0;
	maps->count = 0;
	while (posix_directory_next(directory, name, sizeof(name)))
	{
		if (!strcmp(name, staging ? COPYING : RECEIPT))
			continue;
		if (maps->count >= XISO_MAXIMUM_ENTRIES + 1 || !xiso_game_file(name))
		{
			posix_directory_close(directory);
			return 0;
		}
		strcpy(maps->files[maps->count++].name, name);
	}
	posix_directory_close(directory);
	qsort(maps->files, maps->count, sizeof(maps->files[0]), file_order);
	for (index = 0; index < maps->count; index++)
	{
		struct imported_file *file = &maps->files[index];
		int descriptor, ok;

		snprintf(path, sizeof(path), "%s/%s", folder, file->name);
		if (!posix_download_stamp(path, file->stamp))
			return 0;
		descriptor = open(path, O_RDONLY | O_CLOEXEC);
		if (descriptor < 0)
			return 0;
		ok = file_digest(descriptor, file->digest, &file->size, 0);
		close(descriptor);
		if (!ok || !posix_download_stamp(path, stamp) || strcmp(file->stamp, stamp))
			return 0;
		if (!strcasecmp(file->name, "ui.map"))
			menu = 1;
	}
	return menu;
}

static int created(void *context, const char *name, int descriptor);

static int receipt(const char *folder, struct imported_maps *maps, struct import_progress *copy)
{
	char path[320], line[420], expected[420], stamp[POSIX_DOWNLOAD_STAMP];
	FILE *file;
	int index, ok = 0, writing = copy != NULL;

	snprintf(path, sizeof(path), "%s/" RECEIPT, folder);
	if (!writing && !posix_download_stamp(path, maps->receipt_stamp))
		return 0;
	file = fopen(path, writing ? "wbx" : "rb");
	if (!file)
		return 0;
	if (writing)
	{
		if (!created(copy, RECEIPT, fileno(file)) || fprintf(file, RECEIPT_VERSION "%s\n", maps->image) < 0)
			goto done;
	}
	else
	{
		if (!fgets(line, sizeof(line), file) || strncmp(line, RECEIPT_VERSION, sizeof(RECEIPT_VERSION) - 1))
			goto done;
		if (strspn(line + sizeof(RECEIPT_VERSION) - 1, "0123456789abcdef") != 64 ||
			strcmp(line + sizeof(RECEIPT_VERSION) - 1 + 64, "\n"))
			goto done;
		memcpy(maps->image, line + sizeof(RECEIPT_VERSION) - 1, 64);
		maps->image[64] = 0;
	}
	for (index = 0; index < maps->count; index++)
	{
		struct imported_file *entry = &maps->files[index];

		snprintf(expected, sizeof(expected), "%s %llu %s\n", entry->digest, entry->size, entry->name);
		if (writing ? fputs(expected, file) < 0 : !fgets(line, sizeof(line), file) || strcmp(line, expected))
			goto done;
	}
	ok = writing || (fgetc(file) == EOF && !ferror(file) && posix_download_stamp(path, stamp) &&
		!strcmp(stamp, maps->receipt_stamp));
done:
	return fclose(file) == 0 && ok;
}

/* ---------- interrupted copies */

/* Write the identity of each newly created file before copying its first
byte. On retry, do not delete a replacement with the same name. */
static int created(void *context, const char *name, int descriptor)
{
	struct import_progress *copy = context;
	char identity[POSIX_DOWNLOAD_STAMP];

	if (!copy->record)
		copy->record = fopen(STAGE "/" COPYING, "wbx");
	return copy->record && posix_download_identity(descriptor, NULL, identity) &&
		fprintf(copy->record, "%s %s\n", identity, name) > 0 && !fflush(copy->record);
}

static int recorded_files(struct imported_maps *maps, int remove_files)
{
	char line[420], path[320], identity[POSIX_DOWNLOAD_STAMP];
	char record_stamp[POSIX_DOWNLOAD_STAMP];
	FILE *record;
	int index, count = 0, ok = 0;

	if (!posix_plain_entry(STAGE, 1) || !posix_download_stamp(STAGE "/" COPYING, record_stamp))
		return 0;
	record = fopen(STAGE "/" COPYING, "rb");
	if (!record)
		return 0;
	while (fgets(line, sizeof(line), record))
	{
		char *name = strchr(line, ' ');
		char *end = strchr(line, '\n');

		struct imported_file *file;

		if (!name || !end || count >= XISO_MAXIMUM_ENTRIES + 2)
			goto done;
		*end = 0;
		*name++ = 0;
		if (strcmp(name, RECEIPT) && !xiso_game_file(name))
			goto done;
		for (index = 0; index < count; index++)
		{
			if (!strcmp(name, maps->files[index].name))
				goto done;
		}
		file = &maps->files[count++];
		strcpy(file->name, name);
		snprintf(path, sizeof(path), STAGE "/%s", name);
		if (!posix_download_stamp(path, file->stamp) || !posix_download_identity(-1, path, identity) ||
			strcmp(identity, line))
			goto done;
	}
	ok = !ferror(record) && count && (remove_files || count == maps->count + 1);
done:
	fclose(record);
	if (!ok)
		return 0;
	if (remove_files)
	{
		for (index = 0; index < count; index++)
		{
			snprintf(path, sizeof(path), STAGE "/%s", maps->files[index].name);
			if (!posix_remove_download(path, maps->files[index].stamp))
				return 0;
		}
	}
	return posix_remove_download(STAGE "/" COPYING, record_stamp);
}

static int remove_copy(const char *folder, struct imported_maps *maps)
{
	char path[320];
	int index;

	for (index = 0; index < maps->count; index++)
	{
		snprintf(path, sizeof(path), "%s/%s", folder, maps->files[index].name);
		if (!posix_remove_download(path, maps->files[index].stamp))
			return 0;
	}
	snprintf(path, sizeof(path), "%s/" RECEIPT, folder);
	return posix_remove_download(path, maps->receipt_stamp) && !rmdir(folder);
}

static int installed(const char *folder, struct imported_maps *maps)
{
	return inventory(folder, maps, 0) && receipt(folder, maps, NULL);
}

static int recover(struct imported_maps *maps)
{
	if (posix_plain_entry(PREVIOUS, 1))
	{
		int current = posix_plain_entry(MAPS, 1);

		if ((current && !installed(MAPS, maps)) || !installed(PREVIOUS, maps))
			return 0;
		if (current ? !remove_copy(PREVIOUS, maps) : !recomplauncher_move_maps(PREVIOUS, MAPS))
			return 0;
	}
	if (!posix_plain_entry(STAGE, 1))
		return 1;
	if (posix_plain_entry(STAGE "/" COPYING, 0))
		return recorded_files(maps, 1) && !rmdir(STAGE);
	if (!installed(STAGE, maps))
		return 0;
	if (!posix_plain_entry(MAPS, 1))
		return recomplauncher_move_maps(STAGE, MAPS);
	return remove_copy(STAGE, maps);
}

/* ---------- preparation */

static int prepare_maps(int image, struct imported_maps *maps)
{
	struct import_progress copy = { 0 };
	char digest[DIGEST_SIZE], error[512];
	unsigned long long size;
	struct posix_file_information before, after;
	int replacing, result, recorded;

	progress(0, "Checking the maps folder");
	if (!recover(maps))
	{
		fprintf(stderr, "Move the interrupted OpenCE staging or previous folder aside and retry setup.\n");
		return 0;
	}
	replacing = posix_plain_entry(MAPS, 1);
	if (replacing && !installed(MAPS, maps))
	{
		fprintf(stderr, "The maps folder is incomplete or has other files. Move it aside before setting up again.\n");
		return 0;
	}
	if (image >= 0 && (posix_fstat(image, &before) || !file_digest(image, digest, &size, 1)))
	{
		fprintf(stderr, "Could not read the Xbox disc image.\n");
		return 0;
	}
	if (replacing && (image < 0 || !strcmp(maps->image, digest)))
	{
		puts("progress 1 Already built");
		return 1;
	}
	if (image < 0)
	{
		puts("wrong-input game Choose your original Xbox Halo disc image.");
		return 0;
	}

	result = xiso_stage_maps(image, STAGE, created, copy_progress, &copy, error, sizeof(error));
	recorded = copy.record != NULL;
	if (result == _xiso_success)
	{
		progress(80, "Checking the extracted maps");
		strcpy(maps->image, digest);
		if (posix_fstat(image, &after) || before.size_low != after.size_low || before.size_high != after.size_high ||
			before.modification_seconds != after.modification_seconds ||
			before.modification_nanoseconds != after.modification_nanoseconds ||
			!inventory(STAGE, maps, 1) || !receipt(STAGE, maps, &copy))
		{
			result = _xiso_error;
			strcpy(error, "Could not verify the copy. Check the image and free space before trying again.");
		}
	}
	if (copy.record && fclose(copy.record))
	{
		fprintf(stderr, "Could not write the map inventory. Check free space and permissions.\n");
		return 0;
	}
	if (result != _xiso_success)
	{
		if (recorded && recorded_files(maps, 1))
			rmdir(STAGE);
		if (result == _xiso_wrong_input)
			printf("wrong-input game %s\n", error);
		else
			fprintf(stderr, "%s\n", error);
		return 0;
	}
	if (!recorded_files(maps, 0))
	{
		fprintf(stderr, "Could not verify the extracted files. Check free space and retry setup.\n");
		return 0;
	}
	progress(95, "Installing Xbox maps");
	if (replacing && (!installed(MAPS, maps) || !recomplauncher_move_maps(MAPS, PREVIOUS)))
	{
		fprintf(stderr, "Could not move the existing Xbox maps aside. Close OpenCE and retry setup.\n");
		return 0;
	}
	if (!recomplauncher_move_maps(STAGE, MAPS))
	{
		if (replacing)
			recomplauncher_move_maps(PREVIOUS, MAPS);
		fprintf(stderr, "Could not install the Xbox maps. Check the data folder and retry setup.\n");
		return 0;
	}
	if (replacing && !remove_copy(PREVIOUS, maps))
		fprintf(stderr, "The previous maps are still in " PREVIOUS ". Check the folder before removing it.\n");
	puts("progress 1 Xbox maps ready");
	return 1;
}

int recomplauncher_prepare(int image)
{
	struct imported_maps *maps = calloc(1, sizeof(*maps));
	int result;

	if (!maps)
	{
		fprintf(stderr, "Out of memory while preparing Xbox maps.\n");
		return 0;
	}
	result = prepare_maps(image, maps);
	free(maps);
	return result;
}

#endif
