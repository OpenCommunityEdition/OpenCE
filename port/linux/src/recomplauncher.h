/*
RECOMPLAUNCHER.H

Desktop startup and disc preparation for RecompLauncher.
*/

#ifndef __HALO_RECOMPLAUNCHER_H
#define __HALO_RECOMPLAUNCHER_H

#if defined(HALO_ANDROID) || defined(HALO_WEB)
#define recomplauncher_managed() 0
#else
#include "xiso.h"

int recomplauncher_managed(void);
int recomplauncher_preparing(void);
void recomplauncher_start(void);
int recomplauncher_prepare(int image, xiso_progress_proc notify, void *context, char *error, int error_size);
int recomplauncher_import(const char *path, xiso_progress_proc notify, void *context, char *error, int error_size);
int recomplauncher_move_maps(const char *from, const char *to);
#endif

#endif
