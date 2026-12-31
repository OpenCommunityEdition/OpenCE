/*
POSIX_RECOMPLAUNCHER.C

RecompLauncher's desktop setup command. The player's image and library
can have names outside the Windows code page. Open the image first, then
work with relative ASCII names in the launcher's existing data directory.
*/

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)

#include "recomplauncher.h"
#include "posix.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <direct.h>
#include <wchar.h>
#else
#include <sys/syscall.h>
#endif

/* ---------- the command line */

#ifdef _WIN32

static int prepare_arguments(int *image)
{
	int count, index, prepare = 0;
	wchar_t **args = CommandLineToArgvW(GetCommandLineW(), &count);

	if (!args)
		return -1;
	for (index = 1; index < count; index++)
	{
		if (!wcscmp(args[index], L"--prepare"))
			prepare = 1;
	}
	if (prepare && image)
	{
		if (wcscmp(args[1], L"--prepare") || count > 3 ||
			(count == 3 && (wcsncmp(args[2], L"--game=", 7) || !args[2][7])))
			prepare = -1;
		else if (count == 3)
		{
			*image = _wopen(args[2] + 7, _O_RDONLY | _O_NOINHERIT | _O_BINARY);
			if (*image < 0)
				prepare = -2;
		}
	}
	LocalFree(args);
	return prepare;
}

static int enter_data(void)
{
	wchar_t path[MAX_PATH];
	DWORD length = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", path, MAX_PATH);
	DWORD index;

	if (length < 4 || length >= MAX_PATH || path[1] != L':' || (path[2] != L'\\' && path[2] != L'/'))
		return 0;
	for (index = 3; index <= length; index++)
	{
		wchar_t separator = path[index];
		DWORD attributes;

		if (separator && separator != L'/' && separator != L'\\')
			continue;
		if (index == 3 || path[index - 1] == L'.' || path[index - 1] == L' ')
			return 0;
		path[index] = 0;
		attributes = GetFileAttributesW(path);
		if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
			(attributes & FILE_ATTRIBUTE_REPARSE_POINT))
			return 0;
		path[index] = separator;
	}
	return SetCurrentDirectoryW(path) != 0;
}

#else

static int prepare_arguments(int *image)
{
	FILE *command = fopen("/proc/self/cmdline", "rb");
	char *text = NULL, *game = NULL;
	size_t capacity = 0;
	int index = 0, prepare = 0, invalid = 0;

	if (!command)
		return 0;
	while (getdelim(&text, &capacity, 0, command) > 0)
	{
		if (index && !strcmp(text, "--prepare"))
		{
			prepare = 1;
			if (index != 1)
				invalid = 1;
		}
		else if (index == 2 && !strncmp(text, "--game=", 7) && text[7])
			game = strdup(text + 7);
		else if (index)
			invalid = 1;
		index++;
	}
	if (!feof(command) || (index == 3 && !game))
		invalid = 1;
	fclose(command);
	free(text);
	if (prepare && image)
	{
		if (invalid)
			prepare = -1;
		else if (game)
		{
			*image = open(game, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
			if (*image < 0)
				prepare = -2;
		}
	}
	free(game);
	return prepare;
}

static int enter_data(void)
{
	const char *root = getenv("RECOMPLAUNCHER_DATA");
	char path[1024], *component, *next;
	int directory, child, ok = 0;

	if (!root || root[0] != '/' || !root[1] || strlen(root) >= sizeof(path))
		return 0;
	strcpy(path, root);
	directory = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (directory < 0)
		return 0;
	component = path + 1;
	while ((next = strsep(&component, "/")) != NULL)
	{
		if (!*next || !strcmp(next, ".") || !strcmp(next, ".."))
			goto done;
		child = openat(directory, next, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
		if (child < 0)
			goto done;
		close(directory);
		directory = child;
	}
	ok = fchdir(directory) == 0;
done:
	close(directory);
	return ok;
}

#endif

/* ---------- the managed directory */

int recomplauncher_move_maps(const char *from, const char *to)
{
	if (!posix_plain_entry(from, 1))
		return 0;
#ifdef _WIN32
	return MoveFileA(from, to) != 0;
#else
	return syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, 1) == 0;
#endif
}

#ifndef _WIN32
int recomplauncher_preparing(void)
{
	return prepare_arguments(NULL) > 0;
}
#endif

/* The same nonblocking lock protects the installed maps during play.
The OS releases it even if the launcher cancels setup. */
void recomplauncher_start(void)
{
	const char *launcher = getenv("RECOMPLAUNCHER");
	int managed = launcher && !strcmp(launcher, "1");
	int image = -1, prepare, lock, result;
#ifdef _WIN32
	wchar_t original[MAX_PATH];
	DWORD length;
#else
	int original = -1;
#endif

	if (!managed && !recomplauncher_preparing())
		return;
	if (!managed)
	{
		fprintf(stderr, "Start setup from RecompLauncher.\n");
		exit(EXIT_FAILURE);
	}
	prepare = prepare_arguments(&image);
	if (prepare < 0)
	{
		fprintf(stderr, "%s\n", prepare == -2 ? "Could not open the Xbox disc image." :
			"Use --prepare with only an optional --game=<disc image>.");
		exit(EXIT_FAILURE);
	}
	if (image >= 0)
	{
#ifdef _WIN32
		if (GetFileType((HANDLE)_get_osfhandle(image)) != FILE_TYPE_DISK)
#else
		struct stat info;

		if (fstat(image, &info) != 0 || !S_ISREG(info.st_mode))
#endif
		{
			fprintf(stderr, "Choose a regular Xbox disc image file.\n");
			exit(EXIT_FAILURE);
		}
	}
	if (!prepare)
	{
#ifdef _WIN32
		length = GetCurrentDirectoryW(MAX_PATH, original);
		if (!length || length >= MAX_PATH)
			exit(EXIT_FAILURE);
#else
		original = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (original < 0)
			exit(EXIT_FAILURE);
#endif
	}
	if (!enter_data())
	{
		fprintf(stderr, "RecompLauncher needs an existing, absolute data folder without links.\n");
		exit(EXIT_FAILURE);
	}
	lock = posix_download_lock(".opence.lock");
	if (lock < 0)
	{
		fprintf(stderr, "Close OpenCE and check that the RecompLauncher data folder is writable.\n");
		exit(EXIT_FAILURE);
	}
	if (prepare)
	{
		result = recomplauncher_prepare(image);
		if (image >= 0)
			close(image);
		posix_download_unlock(lock);
		exit(result ? EXIT_SUCCESS : EXIT_FAILURE);
	}
#ifdef _WIN32
	if (!SetCurrentDirectoryW(original))
		exit(EXIT_FAILURE);
#else
	if (fchdir(original))
		exit(EXIT_FAILURE);
	close(original);
#endif
}

#endif
