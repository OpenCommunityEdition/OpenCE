/*
DRIVER_THREADING.H

The desktop driver's choice is made before SDL can open the first display.
*/

#ifndef DRIVER_THREADING_H
#define DRIVER_THREADING_H
#if !defined(HALO_ANDROID) && !defined(HALO_WEB) && !defined(HALO_MACOS)
int driver_threading_start(void);
void driver_threading_context(const char *vendor);

#ifdef _WIN32
/* what the game asks of NVIDIA's driver: its OpenGL threads, and frames
presented through DXGI */
#define DRIVER_THREADING 1
#define DRIVER_DXGI_PRESENT 2

/* win32_threading.c, built with the Windows headers. The requests in
effect, or less than 0 while another copy of the game starts */
int win32_threading_start(int requests);
int win32_threading_finish(void);
/* win32_window.c: whether Windows has HDR on, on any display */
int win32_display_hdr(void);
#endif
#else
#ifdef HALO_MACOS
#define driver_threading_start() 1
#endif
#define driver_threading_context(vendor) ((void)0)
#endif

#endif
