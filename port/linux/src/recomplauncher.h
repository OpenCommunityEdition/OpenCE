/*
RECOMPLAUNCHER.H

Desktop startup and disc preparation for RecompLauncher.
*/

#ifndef __HALO_RECOMPLAUNCHER_H
#define __HALO_RECOMPLAUNCHER_H

int recomplauncher_preparing(void);
void recomplauncher_start(void);
int recomplauncher_prepare(int image);
int recomplauncher_move_maps(const char *from, const char *to);

#endif
