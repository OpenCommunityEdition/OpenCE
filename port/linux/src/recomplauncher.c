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
	int recorded;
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
	xiso_progress_proc notify;
	void *context;
	FILE *record;
	int percent;
	long position;
	struct sha256 hash;
	char identity[POSIX_DOWNLOAD_STAMP];
};

/* ---------- identity */

static void progress(struct import_progress *copy, int percent, const char *message)
{
	if (copy->notify)
		return;
	if (percent == 100)
		printf("progress 1 %s\n", message);
	else
		printf("progress %d.%02d %s\n", percent / 100, percent % 100, message);
	fflush(stdout);
}

static void copy_progress(void *context, const char *file, unsigned long long done, unsigned long long total)
{
	struct import_progress *copy = context;
	int percent = 25 + (int)(done * 50 / total);

	if (copy->notify)
		copy->notify(copy->context, file, done, total);
	else if (percent != copy->percent)
	{
		copy->percent = percent;
		progress(copy, percent, "Copying Xbox maps");
	}
}

static void digest_text(const struct sha256 *hash, char *digest)
{
	struct sha256 final = *hash;
	unsigned char bytes[32];
	int index;

	sha256_end(&final, bytes);
	for (index = 0; index < 32; index++)
		snprintf(digest + index * 2, 3, "%02x", bytes[index]);
}

static int file_digest(int descriptor, char *digest, unsigned long long *size, struct import_progress *image)
{
	struct posix_file_information info;
	struct sha256 hash;
	unsigned char *buffer;
	int count, percent = 0;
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
			if (image->notify)
				image->notify(image->context, "Checking the disc image", *size, length);
			else
				progress(image, percent, "Checking the disc image");
		}
	}
	free(buffer);
	if (count || *size != length)
		return 0;
	digest_text(&hash, digest);
	return 1;
}

static int file_order(const void *a, const void *b)
{
	const struct imported_file *first = a;
	const struct imported_file *second = b;

	return strcmp(first->name, second->name);
}

enum
{
	_installed_maps,
	_staged_maps,
	_interrupted_maps
};

/* Never take a path from a receipt. Compare it with the files actually
present, including their sizes and contents. */
static int inventory(const char *folder, struct imported_maps *maps, int kind)
{
	char name[260], path[320], stamp[POSIX_DOWNLOAD_STAMP];
	int index, menu = 0;
	void *directory;

	if (!posix_plain_entry(folder, 1) || !(directory = posix_directory_open(folder)))
		return 0;
	maps->count = 0;
	while (posix_directory_next(directory, name, sizeof(name)))
	{
		if (!strcmp(name, kind == _installed_maps ? RECEIPT : COPYING))
			continue;
		if (maps->count >= XISO_MAXIMUM_ENTRIES + 1 + (kind == _interrupted_maps) ||
			(!xiso_game_file(name) && (kind != _interrupted_maps || strcmp(name, RECEIPT))))
		{
			posix_directory_close(directory);
			return 0;
		}
		maps->files[maps->count].recorded = 0;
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
		ok = file_digest(descriptor, file->digest, &file->size, NULL);
		close(descriptor);
		if (!ok || !posix_download_stamp(path, stamp) || strcmp(file->stamp, stamp))
			return 0;
		if (!strcasecmp(file->name, "ui.map"))
			menu = 1;
	}
	return menu || kind == _interrupted_maps;
}

/* keep both possible prefixes while a write is outstanding. If the game
stops partway through a write, neither matches and we leave the file alone. */
static int record_bytes(void *context, const char *name, int descriptor, const void *bytes, int size)
{
	struct import_progress *copy = context;
	char before[DIGEST_SIZE], after[DIGEST_SIZE];

	if (!copy->record)
		copy->record = fopen(STAGE "/" COPYING, "wbx");
	if (!copy->record)
		return 0;
	if (descriptor >= 0)
	{
		if (!posix_download_identity(descriptor, NULL, copy->identity))
			return 0;
		copy->position = ftell(copy->record);
		if (copy->position < 0)
			return 0;
		sha256_begin(&copy->hash);
	}
	else if (fseek(copy->record, copy->position, SEEK_SET))
		return 0;
	digest_text(&copy->hash, before);
	sha256_add(&copy->hash, bytes, size);
	digest_text(&copy->hash, after);
	return fprintf(copy->record, "%s %s %s %s\n", before, after, copy->identity, name) > 0 &&
		!fflush(copy->record);
}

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
		snprintf(expected, sizeof(expected), RECEIPT_VERSION "%s\n", maps->image);
		if (!record_bytes(copy, RECEIPT, fileno(file), expected, (int)strlen(expected)) || fputs(expected, file) < 0)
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
		if (writing)
		{
			if (!record_bytes(copy, RECEIPT, -1, expected, (int)strlen(expected)) || fputs(expected, file) < 0)
				goto done;
		}
		else if (!fgets(line, sizeof(line), file) || strcmp(line, expected))
			goto done;
	}
	ok = writing || (fgetc(file) == EOF && !ferror(file) && posix_download_stamp(path, stamp) &&
		!strcmp(stamp, maps->receipt_stamp));
done:
	return fclose(file) == 0 && ok;
}

/* ---------- interrupted copies */

static struct imported_file *find_file(struct imported_maps *maps, const char *name)
{
	int index;

	for (index = 0; index < maps->count; index++)
	{
		if (!strcmp(name, maps->files[index].name))
			return &maps->files[index];
	}
	return NULL;
}

/* The journal describes every file we created. Check the whole directory
before removing anything, even if only the last file was interrupted. */
static int recorded_files(struct imported_maps *maps, int remove_files)
{
	char line[420], path[320], identity[POSIX_DOWNLOAD_STAMP], record_stamp[POSIX_DOWNLOAD_STAMP];
	FILE *record;
	int index, count = 0, ok = 0;

	if (!posix_plain_entry(STAGE, 1) || !posix_download_stamp(STAGE "/" COPYING, record_stamp))
		return 0;
	if (remove_files)
	{
		if (!inventory(STAGE, maps, _interrupted_maps))
			return 0;
	}
	else
	{
		struct imported_file *file = &maps->files[maps->count];
		int descriptor;

		strcpy(file->name, RECEIPT);
		file->recorded = 0;
		if (!posix_download_stamp(STAGE "/" RECEIPT, maps->receipt_stamp))
			return 0;
		descriptor = open(STAGE "/" RECEIPT, O_RDONLY | O_CLOEXEC);
		if (descriptor < 0)
			return 0;
		ok = file_digest(descriptor, file->digest, &file->size, NULL);
		close(descriptor);
		if (!ok)
			return 0;
		maps->count++;
	}
	record = fopen(STAGE "/" COPYING, "rb");
	if (!record)
		return 0;
	ok = 0;
	while (fgets(line, sizeof(line), record))
	{
		struct imported_file *file;
		char *id = line + DIGEST_SIZE * 2, *name, *end;

		if (strlen(line) <= DIGEST_SIZE * 2 || line[DIGEST_SIZE - 1] != ' ' || id[-1] != ' ')
			goto done;
		line[DIGEST_SIZE - 1] = id[-1] = 0;
		name = strchr(id, ' ');
		end = strchr(id, '\n');
		if (!name || !end || count >= maps->count)
			goto done;
		*end = 0;
		*name++ = 0;
		file = find_file(maps, name);
		if (!file || file->recorded || (strcmp(file->digest, line + DIGEST_SIZE) &&
			(!remove_files || strcmp(file->digest, line))))
			goto done;
		snprintf(path, sizeof(path), STAGE "/%s", name);
		if (!posix_download_identity(-1, path, identity) || strcmp(identity, id))
			goto done;
		file->recorded = 1;
		count++;
	}
	ok = !ferror(record) && count && count == maps->count;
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
	else
		maps->count--;
	return posix_remove_download(STAGE "/" COPYING, record_stamp);
}

/* Check the identities and write times again across the directory rename.
Hashing the previous installation can take long enough for files to change. */
static int unchanged(const char *folder, struct imported_maps *maps)
{
	char name[260], path[320], stamp[POSIX_DOWNLOAD_STAMP];
	void *directory;
	int count = 0;

	if (!posix_plain_entry(folder, 1) || !(directory = posix_directory_open(folder)))
		return 0;
	while (posix_directory_next(directory, name, sizeof(name)))
	{
		struct imported_file *file = find_file(maps, name);
		const char *expected;

		if (count >= maps->count + 1)
		{
			count = -1;
			break;
		}
		if (file)
			expected = file->stamp;
		else if (!strcmp(name, RECEIPT))
			expected = maps->receipt_stamp;
		else
			break;
		snprintf(path, sizeof(path), "%s/%s", folder, name);
		if (!posix_download_stamp(path, stamp) || strcmp(stamp, expected))
			break;
		count++;
	}
	posix_directory_close(directory);
	return count == maps->count + 1;
}

static int remove_copy(const char *folder, struct imported_maps *maps)
{
	char path[320];
	int index;

	if (!unchanged(folder, maps))
		return 0;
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
	return inventory(folder, maps, _installed_maps) && receipt(folder, maps, NULL) && unchanged(folder, maps);
}

/* Check the current installation last. It must still be complete before
we discard either a previous installation or an unpublished copy. */
static int recover_copy(const char *folder, struct imported_maps *maps, struct imported_maps *fallback)
{
	if (!installed(folder, fallback))
		return 0;
	if (!posix_plain_entry(MAPS, 1))
		return recomplauncher_move_maps(folder, MAPS);
	return installed(MAPS, maps) && remove_copy(folder, fallback);
}

static int recover(struct imported_maps *maps, struct imported_maps *fallback)
{
	if (posix_plain_entry(PREVIOUS, 1) && !recover_copy(PREVIOUS, maps, fallback))
		return 0;
	if (!posix_plain_entry(STAGE, 1))
		return 1;
	if (posix_plain_entry(STAGE "/" COPYING, 0))
		return recorded_files(maps, 1) && !rmdir(STAGE);
	return recover_copy(STAGE, maps, fallback);
}

/* ---------- preparation */

static int image_unchanged(int image, const struct posix_file_information *before)
{
	struct posix_file_information after;

	return !posix_fstat(image, &after) && before->size_low == after.size_low && before->size_high == after.size_high &&
		before->modification_seconds == after.modification_seconds &&
		before->modification_nanoseconds == after.modification_nanoseconds;
}

static int prepare_maps(int image, struct imported_maps *maps, struct imported_maps *previous,
	struct import_progress *copy, char *error, int error_size)
{
	char digest[DIGEST_SIZE];
	unsigned long long size;
	struct posix_file_information before;
	int replacing, result, recorded;

	progress(copy, 0, "Checking the maps folder");
	if (!recover(maps, previous))
	{
		snprintf(error, error_size, "Move the interrupted OpenCE staging or previous folder aside and retry setup.");
		return _xiso_error;
	}
	replacing = posix_plain_entry(MAPS, 1);
	if (replacing && !installed(MAPS, maps))
	{
		snprintf(error, error_size, "The maps folder is incomplete or has other files. Move it aside before setting up again.");
		return _xiso_error;
	}
	if (image >= 0 && (posix_fstat(image, &before) || !file_digest(image, digest, &size, copy) ||
		!image_unchanged(image, &before)))
	{
		snprintf(error, error_size, "Could not read the Xbox disc image or it changed during setup.");
		return _xiso_error;
	}
	if (replacing && (image < 0 || !strcmp(maps->image, digest)))
	{
		if (!unchanged(MAPS, maps))
		{
			snprintf(error, error_size, "The maps folder changed during setup. Check it before trying again.");
			return _xiso_error;
		}
		progress(copy, 100, "Already built");
		return _xiso_success;
	}
	if (image < 0)
	{
		snprintf(error, error_size, "Choose your original Xbox Halo disc image.");
		return _xiso_wrong_input;
	}

	result = xiso_stage_maps(image, STAGE, record_bytes, copy_progress, copy, error, error_size);
	recorded = copy->record != NULL;
	if (result == _xiso_success)
	{
		progress(copy, 80, "Checking the extracted maps");
		strcpy(maps->image, digest);
		if (!image_unchanged(image, &before) || !inventory(STAGE, maps, _staged_maps) ||
			!receipt(STAGE, maps, copy))
		{
			result = _xiso_error;
			snprintf(error, error_size, "Could not verify the copy. Check the image and free space before trying again.");
		}
	}
	if (copy->record && fclose(copy->record))
	{
		snprintf(error, error_size, "Could not write the map inventory. Check free space and permissions.");
		return _xiso_error;
	}
	if (result != _xiso_success)
	{
		if (recorded && recorded_files(maps, 1))
			rmdir(STAGE);
		return result;
	}
	if (!recorded_files(maps, 0))
	{
		snprintf(error, error_size, "Could not verify the extracted files. Check free space and retry setup.");
		return _xiso_error;
	}
	progress(copy, 95, "Installing Xbox maps");
	if ((replacing && !installed(MAPS, previous)) || !unchanged(STAGE, maps) ||
		(replacing && !recomplauncher_move_maps(MAPS, PREVIOUS)))
	{
		snprintf(error, error_size, "Maps changed or could not be moved. Check both folders before retrying setup.");
		return _xiso_error;
	}
	if (!recomplauncher_move_maps(STAGE, MAPS))
	{
		if (replacing)
			recomplauncher_move_maps(PREVIOUS, MAPS);
		snprintf(error, error_size, "Could not install the Xbox maps. Check the data folder and retry setup.");
		return _xiso_error;
	}
	/* (a quick edit to a staged file can keep its size and write time.
	Check the new copy against its receipt before discarding the old one.) */
	if (!unchanged(MAPS, maps) || (replacing && (!installed(MAPS, maps) || strcmp(maps->image, digest))))
	{
		if (replacing && recomplauncher_move_maps(MAPS, STAGE))
			recomplauncher_move_maps(PREVIOUS, MAPS);
		snprintf(error, error_size, "The installed files changed. Check the maps and staging folders before retrying setup.");
		return _xiso_error;
	}
	if (replacing && !remove_copy(PREVIOUS, previous))
		fprintf(stderr, "The previous maps are still in " PREVIOUS ". Check the folder before removing it.\n");
	progress(copy, 100, "Xbox maps ready");
	return _xiso_success;
}

int recomplauncher_prepare(int image, xiso_progress_proc notify, void *context, char *error, int error_size)
{
	struct imported_maps *maps = calloc(2, sizeof(*maps));
	struct import_progress copy = { 0 };
	int result;

	if (!maps)
	{
		snprintf(error, error_size, "Out of memory while preparing Xbox maps.");
		return _xiso_error;
	}
	copy.notify = notify;
	copy.context = context;
	result = prepare_maps(image, maps, maps + 1, &copy, error, error_size);
	free(maps);
	return result;
}

#endif
