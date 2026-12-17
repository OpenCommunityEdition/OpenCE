/*
LEGACY_LAUNCHER.C

Older releases restart halo.exe after installing an update. Existing
shortcuts and server scripts can still use it after moving the folder.
*/

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

int main(void)
{
	static wchar_t path[32768], command[32768];
	const wchar_t *tail = GetCommandLineW();
	wchar_t *name;
	STARTUPINFOW startup = { sizeof(startup) };
	PROCESS_INFORMATION child;
	DWORD status = 1;
	DWORD length = GetModuleFileNameW(NULL, path, ARRAYSIZE(path));
	int quoted = 0;

	if (!length || length >= ARRAYSIZE(path))
		return 1;
	name = wcsrchr(path, L'\\');
	if (!name || !_wcsicmp(name + 1, L"OpenCE.exe") ||
		(name + 1 - path) + ARRAYSIZE(L"OpenCE.exe") > ARRAYSIZE(path))
		return 1;
	memcpy(name + 1, L"OpenCE.exe", sizeof(L"OpenCE.exe"));

	/* Replace just argv[0]. The game parses the original quoting, empty
	   arguments and Unicode invite URLs. */
	while (*tail && (quoted || (*tail != L' ' && *tail != L'\t')))
	{
		if (*tail == L'"')
			quoted = !quoted;
		tail++;
	}
	if (swprintf(command, ARRAYSIZE(command), L"\"%ls\"%ls", path, tail) < 0)
		return 1;
	if (!CreateProcessW(path, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &child))
	{
		fprintf(stderr, "Could not start OpenCE.exe beside halo.exe (Windows error %lu).\n", GetLastError());
		return 1;
	}
	CloseHandle(child.hThread);
	if (WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0)
		GetExitCodeProcess(child.hProcess, &status);
	CloseHandle(child.hProcess);
	return (int)status;
}
