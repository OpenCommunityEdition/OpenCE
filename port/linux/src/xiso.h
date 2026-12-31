/*
XISO.H

The maps folder out of an Xbox disc image (xiso.c).
*/

#ifndef __HALO_LINUX_XISO_H
#define __HALO_LINUX_XISO_H

#define XISO_MAXIMUM_ENTRIES 256
/* posix_remove_download can safely remove a name up to 64 bytes. */
#define XISO_STAGED_NAME_LENGTH 64

int xiso_game_file(const char *name);

/* called as the copy goes: the file being copied, and the bytes copied of
all the files' */
typedef void (*xiso_progress_proc)(void *context, const char *file, unsigned long long done,
	unsigned long long total);

/* copies the image's maps folder to <destination>/maps; returns nonzero on
success, or 0 with the reason (for the player) in error. Called from any
thread */
int xiso_extract_maps(const char *image_path, const char *destination, xiso_progress_proc progress, void *context,
	char *error, int error_size);

enum
{
	_xiso_error,
	_xiso_wrong_input,
	_xiso_success,
};

/* called on creation and before each write so recovery can recognise partial files */
typedef int (*xiso_record_proc)(void *context, const char *name, int descriptor, const void *bytes, int size);

/* for launcher preparation, stage the Xbox maps in a new folder under
the caller's private directory. A failed copy can leave partial files. */
int xiso_stage_maps(int descriptor, const char *folder, xiso_record_proc record, xiso_progress_proc progress,
	void *context, char *error, int error_size);

#endif
