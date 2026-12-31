/* Exercise the install and rollback code in a disposable game directory. */
#include <assert.h>
#define STAGED(name) UPDATE_DIRECTORY PATH_SEPARATOR name

static void write_file(const char *path, int value)
{
	FILE *file = fopen(path, "wb");
	assert(file);
	assert(fputc(value, file) == value);
	assert(fclose(file) == 0);
}

static int contents(const char *path)
{
	FILE *file = fopen(path, "rb");
	int value;

	if (!file)
		return EOF;
	value = fgetc(file);
	fclose(file);
	return value;
}

int main(void)
{
	char names[3][256] = { UPDATE_GAME, UPDATE_LAUNCHER, UPDATE_GAME };
	char error[512];

	assert(update_make_directory(UPDATE_DIRECTORY));
	write_file("config.toml", 'C');
	write_file("profile.sav", 'S');
	write_file(UPDATE_LAUNCHER, 'A');
	write_file(STAGED(UPDATE_GAME), 'B');
	assert(!updater_replace_files(names, 1, error, sizeof(error)));
	assert(!updater_replace_files(names + 1, 1, error, sizeof(error)));
	assert(!updater_replace_files(names, 3, error, sizeof(error)));
	assert(contents(STAGED(UPDATE_GAME)) == 'B');

	/* Failure at the second file must remove the newly added first one. */
	assert(!updater_install(0, error, sizeof(error)));
	assert(contents(UPDATE_GAME) == EOF);
	assert(contents(UPDATE_LAUNCHER) == 'A');

	/* A failed restart restores the executables and the old manifest. */
	assert(zip_name_allowed("recomplauncher.json"));
	write_file("recomplauncher.json", 'M');
	write_file(STAGED("recomplauncher.json"), 'N');
	write_file(UPDATE_GAME, 'G');
#ifndef _WIN32
	assert(!chmod(UPDATE_LAUNCHER, 0644));
#endif
	write_file(STAGED(UPDATE_GAME), 'B');
	write_file(STAGED(UPDATE_LAUNCHER), 'L');
	assert(!updater_install(1, error, sizeof(error)));
	assert(strstr(error, "could not start " UPDATE_GAME));
	assert(contents(UPDATE_GAME) == 'G');
	assert(contents("recomplauncher.json") == 'M');
	assert(contents(UPDATE_LAUNCHER) == 'A');

#ifndef _WIN32
	{
		struct stat info;

		assert(!stat(UPDATE_LAUNCHER, &info) && (info.st_mode & 0777) == 0644);
	}
#endif

	/* A dedicated server leaves its restart to the supervisor. */
	assert(updater_install(0, error, sizeof(error)));
	assert(contents(UPDATE_GAME) == 'B');
	assert(contents(UPDATE_LAUNCHER) == 'L');
	assert(contents("recomplauncher.json") == 'N');
	assert(contents("recomplauncher.json.old") == 'M');
	assert(contents(UPDATE_GAME ".old") == 'G');
	assert(contents(UPDATE_LAUNCHER ".old") == 'A');
#ifndef _WIN32
	assert(!access(UPDATE_GAME, X_OK) && !access(UPDATE_LAUNCHER, X_OK));
#endif
	updater_clean_up();
	assert(contents("recomplauncher.json.old") == EOF);
	assert(contents("recomplauncher.json") == 'N');
	assert(contents("config.toml") == 'C');
	assert(contents("profile.sav") == 'S');
	puts("Updater rollback and server install passed");
	return 0;
}
