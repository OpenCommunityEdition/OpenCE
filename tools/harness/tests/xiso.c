/*
XISO.C

The desktop disc image reader with a temporary destination and no game.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#include "posix.h"
#include "xiso.h"
#include "under_test.inc"

static int full;

int posix_disk_space(const char *path, posix_ulong *low, posix_ulong *high, posix_ulong *total, posix_ulong *upper)
{
	*low = *total = 0;
	*high = *upper = !full;
	return 0;
}

int posix_make_directory(const char *path)
{
#ifdef _WIN32
	return _mkdir(path);
#else
	return mkdir(path, 0755);
#endif
}

void *posix_directory_open(const char *path)
{
	/* (the picker may clear maps.partial, preparation must never try) */
	if (strcmp(path, "./maps.partial"))
		exit(4);
	return NULL;
}

int posix_directory_next(void *directory, char *name, posix_ulong size)
{
	return 0;
}

void posix_directory_close(void *directory)
{
}

void platform_log(const char *format, ...)
{
}

static int record(void *context, const char *name, int descriptor, const void *data, int size)
{
	if (!strcmp(name, "loading.tga"))
	{
		/* (the journal succeeded, but writing the picture itself will fail) */
		int input = open("disc image.iso", O_RDONLY);

		if (input < 0 || dup2(input, descriptor) < 0)
			exit(4);
		close(input);
	}
	return 1;
}

static void progress(void *context, const char *file, unsigned long long done, unsigned long long total)
{
	printf("%llu/%llu\n", done, total);
	if (context && done < total)
	{
		FILE *other = fopen("stage/next.map", "wb");

		if (!other || fputs("mine", other) < 0 || fclose(other))
			exit(4);
	}
}

int main(int argc, char **argv)
{
	char error[256] = "";
	int descriptor, result;

#ifdef _WIN32
	_set_fmode(_O_BINARY);
#endif
	if (!strcmp(argv[1], "picker"))
		return !xiso_extract_maps("disc image.iso", ".", progress, NULL, error, sizeof(error));
	full = !strcmp(argv[1], "full");
	descriptor = open("disc image.iso", O_RDONLY);
	if (descriptor < 0)
		return 3;
	result = xiso_stage_maps(descriptor, "stage", !strcmp(argv[1], "picture") ? record : NULL, progress,
		!strcmp(argv[1], "conflict") ? argv : NULL, error, sizeof(error));
	close(descriptor);
	if (result == _xiso_success)
		return 0;
	fprintf(stderr, "%s\n", error);
	return result == _xiso_wrong_input ? 2 : 3;
}
