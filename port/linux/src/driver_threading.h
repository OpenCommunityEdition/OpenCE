/*
DRIVER_THREADING.H

The desktop driver's choice is made before SDL can open the first display.
*/

#ifndef DRIVER_THREADING_H
#define DRIVER_THREADING_H

#if !defined(HALO_ANDROID) && !defined(HALO_WEB)
int driver_threading_start(void);
void driver_threading_context(const char *vendor);

#ifdef _WIN32
/* win32_threading.c, built with the Windows headers */
int win32_threading_start(int request);
int win32_threading_finish(void);
#endif
#else
#define driver_threading_context(vendor) ((void)0)
#endif

#endif
