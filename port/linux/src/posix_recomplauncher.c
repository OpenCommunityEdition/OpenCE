/*
POSIX_RECOMPLAUNCHER.C

RecompLauncher's desktop setup command. The player's image and library
can have names outside the Windows code page. Open the image first, then
work with relative ASCII names in the launcher's existing data directory.
*/

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)

#include "recomplauncher.h"
#include "posix.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#else
#include <strings.h>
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

int recomplauncher_managed(void)
{
	static int managed = -1;

	if (managed < 0)
	{
		const char *launcher = getenv("RECOMPLAUNCHER");

		managed = launcher && !strcmp(launcher, "1");
	}
	return managed;
}

/* A restored profile can contain links below UDATA. Check the actual
names, including the spellings a case-insensitive Xbox lookup can find. */
static int writable_folder(char *path, size_t size)
{
	char name[256], identity[POSIX_DOWNLOAD_STAMP];
	size_t length = strlen(path);
	int mods = !strcasecmp(path, "mods");
	int custom_maps = !strncasecmp(path, "custom_maps", 11);
	void *folder = posix_directory_open(path);
	int ok = 1;

	if (!folder)
		return 0;
	while (ok && posix_directory_next(folder, name, sizeof(name)))
	{
		/* Leave the mod packages and the existing maps to their readers. */
		if (mods && strcasecmp(name, "load_order.toml") && strcasecmp(name, "load_order.toml.new"))
			continue;
		if (custom_maps && strlen(name) >= 4 && !strcasecmp(name + strlen(name) - 4, ".map"))
			continue;
		if (length + strlen(name) + 2 > size)
		{
			ok = 0;
			break;
		}
		snprintf(path + length, size - length, "/%s", name);
		if (posix_plain_entry(path, 1))
			ok = writable_folder(path, size);
		else
			ok = posix_download_identity(-1, path, identity);
		path[length] = 0;
	}
	posix_directory_close(folder);
	return ok;
}

static int game_folders(void)
{
	char name[1024], identity[POSIX_DOWNLOAD_STAMP];
	void *folder = posix_directory_open(".");
	int ok = 1;

	if (!folder)
		return 0;
	while (ok && posix_directory_next(folder, name, sizeof(name)))
	{
		if (!strcasecmp(name, "saves") || !strcasecmp(name, "cache") || !strcasecmp(name, "logs") ||
			!strcasecmp(name, "screenshots") || !strcasecmp(name, "profiles") || !strcasecmp(name, "gametypes") ||
			!strcasecmp(name, "mods") || !strcasecmp(name, "custom_maps"))
			ok = posix_plain_entry(name, 1) && writable_folder(name, sizeof(name));
		else if (!strcasecmp(name, "maps") || !strcasecmp(name, "mcc_maps") || !strcasecmp(name, "mcc_staging"))
			ok = posix_plain_entry(name, 1);
		else if (!strcasecmp(name, "config.toml") || !strcasecmp(name, "player.key") ||
			!strcasecmp(name, "publisher.key") || !strncasecmp(name, "pass-", 5) ||
			!strcasecmp(name, "state.data") || !strcasecmp(name, "camera.txt") || !strcasecmp(name, "hs_doc.txt"))
			ok = posix_download_identity(-1, name, identity);
	}
	posix_directory_close(folder);
	return ok && (!posix_make_directory("logs") || posix_plain_entry("logs", 1)) &&
		(!posix_make_directory("cache") || posix_plain_entry("cache", 1));
}

static int regular_image(int image)
{
#ifdef _WIN32
	return GetFileType((HANDLE)_get_osfhandle(image)) == FILE_TYPE_DISK;
#else
	struct stat info;

	return !fstat(image, &info) && S_ISREG(info.st_mode);
#endif
}

/* SDL gives the picker a UTF-8 path, even on Windows. */
int recomplauncher_import(const char *path, xiso_progress_proc notify, void *context, char *error, int error_size)
{
	int image, result = _xiso_error;
#ifdef _WIN32
	wchar_t wide[1024];

	image = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, 1024) ?
		_wopen(wide, _O_RDONLY | _O_NOINHERIT | _O_BINARY) : -1;
#else
	image = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
#endif
	if (image < 0 || !regular_image(image))
		snprintf(error, error_size, "Could not open the Xbox disc image.");
	else
		result = recomplauncher_prepare(image, notify, context, error, error_size);
	if (image >= 0)
		close(image);
	return result == _xiso_success;
}

static void library_error(const char *message)
{
#ifdef _WIN32
	/* A normal launch of the Windows release has no console or log yet. */
	if (__argc == 1 && _fileno(stderr) < 0)
		MessageBoxA(NULL, message, "OpenCE", MB_OK | MB_ICONERROR);
	else
#endif
		fprintf(stderr, "%s\n", message);
	exit(EXIT_FAILURE);
}

/* The same nonblocking lock protects the installed maps during play.
The OS releases it even if the launcher cancels setup. */
void recomplauncher_start(void)
{
	static int entered;
	int image = -1, prepare, lock, result;

	if (entered)
		return;
	if (!recomplauncher_managed())
	{
		if (!recomplauncher_preparing())
			return;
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
	if (image >= 0 && !regular_image(image))
	{
		fprintf(stderr, "Choose a regular Xbox disc image file.\n");
		exit(EXIT_FAILURE);
	}
	if (!enter_data())
		library_error("RecompLauncher needs an existing, absolute data folder without links.");
	lock = posix_download_lock(".opence.lock");
	if (lock < 0)
		library_error("Close OpenCE and check that the RecompLauncher data folder is writable.");
	if (prepare)
	{
		char error[512];

		result = recomplauncher_prepare(image, NULL, NULL, error, sizeof(error));
		if (result == _xiso_wrong_input)
			printf("wrong-input game %s\n", error);
		else if (result != _xiso_success)
			fprintf(stderr, "%s\n", error);
		if (image >= 0)
			close(image);
		posix_download_unlock(lock);
		exit(result == _xiso_success ? EXIT_SUCCESS : EXIT_FAILURE);
	}
	if (!game_folders())
		library_error("Check that the RecompLauncher game folders and settings are writable and not links.");
	entered = 1;
}

#endif
