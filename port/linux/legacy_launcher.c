/*
LEGACY_LAUNCHER.C

Older updaters, shortcuts and server scripts start the game as halo.
*/

#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* The old updater installed a newly added file as 0644. Give the new
   executable the launcher's ordinary permissions once. Only change our
   own regular ELF file and never follow a link to another file. */
static int make_executable(const char *path)
{
	struct stat launcher, game;
	unsigned char magic[4];
	int fd, ok;

	fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		return 0;
	ok = fstat(fd, &game) == 0 && S_ISREG(game.st_mode) && game.st_nlink == 1 &&
		game.st_uid == geteuid() && (game.st_mode & 07777) == 0644 &&
		read(fd, magic, sizeof(magic)) == sizeof(magic) && !memcmp(magic, "\177ELF", sizeof(magic)) &&
		stat("/proc/self/exe", &launcher) == 0 && fchmod(fd, launcher.st_mode & 0777) == 0;
	close(fd);
	return ok;
}

int main(int argc, char **argv)
{
	char path[PATH_MAX], *name;
	struct stat game, launcher;
	ssize_t length = readlink("/proc/self/exe", path, sizeof(path));

	if (!argc || length <= 0 || length >= (ssize_t)sizeof(path))
		return 1;
	path[length] = 0;
	name = strrchr(path, '/');
	if (!name || !strcmp(name + 1, "opence") || name + 1 - path + sizeof("opence") > sizeof(path))
		return 1;
	memcpy(name + 1, "opence", sizeof("opence"));
	if (lstat(path, &game) != 0 || !S_ISREG(game.st_mode) ||
		stat("/proc/self/exe", &launcher) != 0 ||
		(game.st_dev == launcher.st_dev && game.st_ino == launcher.st_ino))
	{
		fprintf(stderr, "Expected the opence executable beside halo.\n");
		return 1;
	}
	argv[0] = path;
	execv(path, argv);
	if (errno == EACCES && make_executable(path))
		execv(path, argv);
	perror("Could not start opence beside halo");
	return 1;
}
