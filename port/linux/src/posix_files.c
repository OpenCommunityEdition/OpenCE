/*
POSIX_FILES.C

glibc file system helpers for the platform layer (see posix.h). Built with
the host ABI and _FILE_OFFSET_BITS=64.
*/

#include <dirent.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#ifndef HALO_WEB
#include <sys/syscall.h>
#include <sys/file.h>
#else
#include <emscripten/threading.h>
void web_js_download_lock(int *slot, int id);
static int download_owner;
#endif
#include <unistd.h>

#include "posix.h"

#ifdef __APPLE__
/* (Darwin's names for the times of struct stat) */
#define st_atim st_atimespec
#define st_mtim st_mtimespec
#define st_ctim st_ctimespec
#endif

static void split64(unsigned long long value, posix_ulong *low, posix_ulong *high)
{
	*low = (posix_ulong)(value & 0xffffffffULL);
	*high = (posix_ulong)(value >> 32);
}

static void fill_information(const struct stat *st, struct posix_file_information *information)
{
	memset(information, 0, sizeof(*information));
	if (S_ISDIR(st->st_mode))
		information->flags |= _posix_file_is_directory;
	if (!(st->st_mode & S_IWUSR))
		information->flags |= _posix_file_is_read_only;
	split64((unsigned long long)st->st_size, &information->size_low, &information->size_high);
	information->modification_seconds = (posix_ulong)st->st_mtim.tv_sec;
	information->modification_nanoseconds = (posix_ulong)st->st_mtim.tv_nsec;
	information->access_seconds = (posix_ulong)st->st_atim.tv_sec;
	information->access_nanoseconds = (posix_ulong)st->st_atim.tv_nsec;
#ifdef __APPLE__
	/* (macOS, the macOS port's host: the creation time itself) */
	information->creation_seconds = (posix_ulong)st->st_birthtimespec.tv_sec;
	information->creation_nanoseconds = (posix_ulong)st->st_birthtimespec.tv_nsec;
#else
	/* Linux has no portable creation time; the change time is the closest */
	information->creation_seconds = (posix_ulong)st->st_ctim.tv_sec;
	information->creation_nanoseconds = (posix_ulong)st->st_ctim.tv_nsec;
#endif
}

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
int posix_open_file_path(int descriptor, char *path, posix_ulong size, int single_link)
{
	char link[64];
	struct stat info;
	ssize_t length;

	if (fstat(descriptor, &info) || !S_ISREG(info.st_mode) || (single_link && info.st_nlink != 1))
		return 0;
	snprintf(link, sizeof(link), "/proc/self/fd/%d", descriptor);
	length = readlink(link, path, size);
	if (length <= 0 || (size_t)length >= size)
		return 0;
	path[length] = 0;
	return 1;
}
#endif

void posix_download_unlock(int descriptor)
{
	if (descriptor >= 0)
		close(descriptor);
#ifdef HALO_WEB
	web_js_download_lock(NULL, download_owner);
#endif
}

int posix_download_lock(const char *path)
{
	struct stat info;
	int fd;
#ifdef HALO_WEB
	static int slot;

	/* (the launcher's shared game lock permits multiple running tabs) */
	download_owner = download_owner == 0x7fffffff ? 1 : download_owner + 1;
	__atomic_store_n(&slot, download_owner, __ATOMIC_RELEASE);
	web_js_download_lock(&slot, download_owner);
	emscripten_futex_wait(&slot, download_owner, 3000);
	if (__atomic_exchange_n(&slot, 0, __ATOMIC_ACQ_REL) != -download_owner)
		return -1;
#endif
	fd = open(path, O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd >= 0 && !fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_nlink == 1
#ifndef HALO_WEB
		&& !flock(fd, LOCK_EX | LOCK_NB)
#endif
		)
		return fd;
	posix_download_unlock(fd);
	return -1;
}

int posix_download_identity(int descriptor, const char *path, char *identity)
{
	struct stat info;

	if ((descriptor >= 0 ? fstat(descriptor, &info) : lstat(path, &info)) ||
		!S_ISREG(info.st_mode) || info.st_nlink != 1)
		return 0;
	snprintf(identity, POSIX_DOWNLOAD_STAMP, "file-%llx-%llx",
		(unsigned long long)info.st_dev, (unsigned long long)info.st_ino);
	return 1;
}

#ifndef HALO_WEB
static int rename_exclusive(int src, const char *from, int dst, const char *to)
{
#ifdef __APPLE__
	return renameatx_np(src, from, dst, to, RENAME_EXCL);
#else
	return syscall(SYS_renameat2, src, from, dst, to, 1);
#endif
}

static int download_stamp(const struct stat *info, char *stamp)
{
	if (!S_ISREG(info->st_mode) || info->st_nlink != 1)
		return 0;
	snprintf(stamp, POSIX_DOWNLOAD_STAMP, "file-%llx-%llx-%llx-%llx.%lx-%llx.%lx",
		(unsigned long long)info->st_dev, (unsigned long long)info->st_ino, (unsigned long long)info->st_size,
		(unsigned long long)info->st_mtim.tv_sec, (unsigned long)info->st_mtim.tv_nsec,
		(unsigned long long)info->st_ctim.tv_sec, (unsigned long)info->st_ctim.tv_nsec);
	return 1;
}

int posix_download_stamp(const char *path, char *stamp)
{
	struct stat info;

	return !lstat(path, &info) && download_stamp(&info, stamp);
}

/* Only ctime may change when the kernel moves a file within its directory. */
static int renamed_download(const char *path, const char *expected)
{
	char stamp[POSIX_DOWNLOAD_STAMP];
	char *change;

	if (!posix_download_stamp(path, stamp))
		return 0;
	change = strrchr(stamp, '-');
	return change && !strncmp(stamp, expected, change + 1 - stamp);
}

int posix_publish_file(const char *from, const char *to, const char *expected)
{
	char stamp[POSIX_DOWNLOAD_STAMP];

	if (!posix_download_stamp(from, stamp) || strcmp(stamp, expected) ||
		rename_exclusive(AT_FDCWD, from, AT_FDCWD, to))
		return 0;
	/* A replacement at the destination belongs to someone else. */
	return renamed_download(to, expected);
}

int posix_download_restore(const char *path, const char *expected)
{
	char temporary[1100];
	const char *name = strrchr(path, '/');

	if (!name || strlen(path) >= 1024)
		return 0;
	snprintf(temporary, sizeof(temporary), "%.*s.%s.removing", (int)(name + 1 - path), path, name + 1);
	if (renamed_download(temporary, expected) &&
		rename_exclusive(AT_FDCWD, temporary, AT_FDCWD, path))
		return 0;
	return renamed_download(path, expected);
}

int posix_remove_download(const char *path, const char *expected)
{
	char directory[1024], temporary[96], stamp[POSIX_DOWNLOAD_STAMP];
	char *name;
	struct stat before, after;
	int fd, removed = 0;

	if (strlen(path) >= sizeof(directory))
		return 0;
	strcpy(directory, path);
	name = strrchr(directory, '/');
	if (!name || strlen(name) > 65)
		return 0;
	*name++ = 0;
	fd = open(directory, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (fd < 0)
		return 0;
	/* Move the name aside without replacing anything. A new file at
	the original name must survive, even if another install creates it
	while we check the inode. A rename changes ctime. */
	snprintf(temporary, sizeof(temporary), ".%s.removing", name);
	if (!fstatat(fd, name, &before, AT_SYMLINK_NOFOLLOW) && download_stamp(&before, stamp) &&
		!strcmp(stamp, expected) && !rename_exclusive(fd, name, fd, temporary))
	{
		if (!fstatat(fd, temporary, &after, AT_SYMLINK_NOFOLLOW) && S_ISREG(after.st_mode) &&
			after.st_nlink == 1 && before.st_dev == after.st_dev && before.st_ino == after.st_ino &&
			before.st_size == after.st_size && before.st_mtim.tv_sec == after.st_mtim.tv_sec &&
			before.st_mtim.tv_nsec == after.st_mtim.tv_nsec)
			removed = !unlinkat(fd, temporary, 0);
		if (!removed && rename_exclusive(fd, temporary, fd, name))
			fprintf(stderr, "community maps: could not restore %s/%s to %s\n", directory, temporary, name);
	}
	close(fd);
	return removed;
}
#else
int posix_download_restore(const char *path, const char *expected)
{
	return 0;
}

int posix_publish_file(const char *from, const char *to, const char *expected)
{
	char stamp[POSIX_DOWNLOAD_STAMP];
	struct stat info;

	/* The transfer lock excludes other browser installs. CE imports
	require the exclusive game lock. Avoid leaving an empty reservation. */
	return posix_download_stamp(from, stamp) && !strcmp(stamp, expected) &&
		lstat(to, &info) && errno == ENOENT && !rename(from, to);
}

/* WasmFS inodes last only for one session. Ask OPFS for the persisted
modification time. The game thread serializes these local checks. */
void web_js_download_stamp(char *path, int *slot, int id);

int posix_download_stamp(const char *path, char *stamp)
{
	static int slot[3], sequence;
	char *copy = strdup(path);
	int id;

	if (!copy || !posix_plain_entry(path, 0))
	{
		free(copy);
		return 0;
	}
	id = sequence = sequence == 0x7fffffff ? 1 : sequence + 1;
	__atomic_store_n(slot, id, __ATOMIC_RELEASE);
	web_js_download_stamp(copy, slot, id);
	emscripten_futex_wait(slot, id, 3000);
	if (__atomic_load_n(slot, __ATOMIC_ACQUIRE) != -id)
		return 0;
	snprintf(stamp, POSIX_DOWNLOAD_STAMP, "opfs-%08x%08x", (unsigned int)slot[1], (unsigned int)slot[2]);
	return 1;
}

int posix_remove_download(const char *path, const char *expected)
{
	char stamp[POSIX_DOWNLOAD_STAMP];

	return posix_download_stamp(path, stamp) && !strcmp(stamp, expected) && !unlink(path);
}
#endif

int posix_plain_entry(const char *path, int directory)
{
	struct stat st;

	if (lstat(path, &st) != 0)
		return 0;
	return directory ? S_ISDIR(st.st_mode) : S_ISREG(st.st_mode);
}

int posix_stat(const char *path, struct posix_file_information *information)
{
	struct stat st;

	if (stat(path, &st) != 0)
		return -1;
	fill_information(&st, information);
	return 0;
}

int posix_fstat(int descriptor, struct posix_file_information *information)
{
	struct stat st;

	if (fstat(descriptor, &st) != 0)
		return -1;
	fill_information(&st, information);
	return 0;
}

int posix_set_file_times(const char *path,
	posix_ulong access_seconds, posix_ulong access_nanoseconds,
	posix_ulong modification_seconds, posix_ulong modification_nanoseconds)
{
	struct timespec times[2];

	times[0].tv_sec = (time_t)access_seconds;
	times[0].tv_nsec = access_seconds ? (long)access_nanoseconds : UTIME_OMIT;
	times[1].tv_sec = (time_t)modification_seconds;
	times[1].tv_nsec = modification_seconds ? (long)modification_nanoseconds : UTIME_OMIT;
	return utimensat(AT_FDCWD, path, times, 0);
}

int posix_seek(int descriptor, posix_long offset_low, posix_long offset_high, int whence,
	posix_ulong *position_low, posix_ulong *position_high)
{
	off_t offset = (off_t)(((unsigned long long)(posix_ulong)offset_high << 32) | (posix_ulong)offset_low);
	off_t result = lseek(descriptor, offset, whence);

	if (result == (off_t)-1)
		return -1;
	split64((unsigned long long)result, position_low, position_high);
	return 0;
}

int posix_truncate(int descriptor, posix_ulong size_low, posix_ulong size_high)
{
	return ftruncate(descriptor, (off_t)(((unsigned long long)size_high << 32) | size_low));
}

int posix_disk_space(const char *path,
	posix_ulong *free_low, posix_ulong *free_high,
	posix_ulong *total_low, posix_ulong *total_high)
{
	struct statvfs st;

	if (statvfs(path, &st) != 0)
		return -1;
	split64((unsigned long long)st.f_bavail * st.f_frsize, free_low, free_high);
	split64((unsigned long long)st.f_blocks * st.f_frsize, total_low, total_high);
	return 0;
}

int posix_set_read_only(const char *path, int read_only)
{
	struct stat st;
	mode_t mode;

	if (stat(path, &st) != 0)
		return -1;
	mode = st.st_mode & 07777;
	mode = read_only ? (mode & ~(mode_t)0222) : (mode | S_IWUSR);
	return chmod(path, mode);
}

int posix_make_directory(const char *path)
{
#ifdef __ANDROID__
	/* readable by the shell user (adb), for managing saves in the app's
	external storage (port/android/host/host_main.c) */
	if (mkdir(path, 0775) != 0)
		return -1;
	chmod(path, 02775);
	return 0;
#else
	return mkdir(path, 0755);
#endif
}

#ifdef __LP64__
/* The Android port calls this file from 32-bit guest code, which cannot
hold a 64-bit DIR pointer: directory streams are small handles there. */
#include <pthread.h>

#define DIRECTORY_HANDLE_COUNT 64

static DIR *directory_handles[DIRECTORY_HANDLE_COUNT];
static pthread_mutex_t directory_handle_lock = PTHREAD_MUTEX_INITIALIZER;

static void *directory_handle_new(DIR *directory)
{
	unsigned long index;

	if (!directory)
		return NULL;
	pthread_mutex_lock(&directory_handle_lock);
	for (index = 0; index < DIRECTORY_HANDLE_COUNT; index++)
	{
		if (!directory_handles[index])
		{
			directory_handles[index] = directory;
			pthread_mutex_unlock(&directory_handle_lock);
			return (void *)(index + 1);
		}
	}
	pthread_mutex_unlock(&directory_handle_lock);
	closedir(directory);
	return NULL;
}

static DIR *directory_from_handle(void *handle, int release)
{
	unsigned long index = (unsigned long)handle - 1;
	DIR *directory = NULL;

	if (index >= DIRECTORY_HANDLE_COUNT)
		return NULL;
	pthread_mutex_lock(&directory_handle_lock);
	directory = directory_handles[index];
	if (release)
		directory_handles[index] = NULL;
	pthread_mutex_unlock(&directory_handle_lock);
	return directory;
}
#else
#define directory_handle_new(directory) ((void *)(directory))
#define directory_from_handle(handle, release) ((DIR *)(handle))
#endif

void *posix_directory_open(const char *path)
{
	return directory_handle_new(opendir(path));
}

int posix_directory_next(void *directory, char *name, posix_ulong name_size)
{
	DIR *stream = directory_from_handle(directory, 0);
	struct dirent *entry;

	if (!stream)
		return 0;
	while ((entry = readdir(stream)) != NULL)
	{
		if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
			continue;
		if (strlen(entry->d_name) + 1 > name_size)
			continue;
		strcpy(name, entry->d_name);
		return 1;
	}
	return 0;
}

void posix_directory_close(void *directory)
{
	DIR *stream = directory_from_handle(directory, 1);

	if (stream)
		closedir(stream);
}

int posix_find_entry_case_insensitive(const char *directory, const char *name,
	char *result, posix_ulong result_size)
{
	DIR *handle = opendir(*directory ? directory : ".");
	struct dirent *entry;
	int found = 0;

	if (!handle)
		return 0;
	while ((entry = readdir(handle)) != NULL)
	{
		if (!strcasecmp(entry->d_name, name) && strlen(entry->d_name) + 1 <= result_size)
		{
			strcpy(result, entry->d_name);
			found = 1;
			break;
		}
	}
	closedir(handle);
	return found;
}
