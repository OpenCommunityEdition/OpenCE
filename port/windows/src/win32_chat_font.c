/*
WIN32_CHAT_FONT.C

Read the system's Song typeface for the chat HUD (text_hires.c).
*/

#include <windows.h>
#include <SDL3/SDL.h>
#include <string.h>

unsigned char *win32_chat_font_load(void)
{
	static wchar_t const name[] = L"\\Fonts\\simsun.ttc";
	wchar_t path[MAX_PATH];
	char utf8[MAX_PATH * 3];
	UINT length = GetSystemWindowsDirectoryW(path, SDL_arraysize(path));

	if (!length || length > SDL_arraysize(path) - SDL_arraysize(name))
		return NULL;
	memcpy(path + length, name, sizeof(name));
	if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof(utf8), NULL, NULL))
		return NULL;
	return SDL_LoadFile(utf8, NULL);
}
