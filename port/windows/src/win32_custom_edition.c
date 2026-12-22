/*
WIN32_CUSTOM_EDITION.C

The installation directory registered by Halo Custom Edition.
*/

#include <windows.h>
#include "posix.h"

int win32_custom_edition_root(int view, char *path, unsigned long size)
{
	DWORD flags = view == 32 ? RRF_SUBKEY_WOW6432KEY : RRF_SUBKEY_WOW6464KEY;

	/* Despite its name, EXE Path holds the directory containing haloce.exe. */
	return RegGetValueA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Microsoft Games\\Halo CE",
		"EXE Path", RRF_RT_REG_SZ | flags, NULL, path, &size) == ERROR_SUCCESS && path[0];
}
