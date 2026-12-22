/*
WIN32_WINDOW.C

Keep borderless OpenGL windows on the desktop. NVIDIA's driver treats
SDL's WS_POPUP fullscreen window as exclusive even without a display mode,
which blanks the monitor when the player switches to another application.
Also the bits a channel Windows sends a display (display.color_depth).
*/

#include <windows.h>
#include <SDL3/SDL.h>

#define MAXIMUM_DISPLAY_PATHS 32

/* the bits a channel of the window's display (the primary one for NULL) as
Windows drives it: 10 only where its output is set so, whatever the monitor
could take; the fewest of displays that show the same. 0 where Windows does
not say (before Windows 10). */
int win32_display_color_bits(SDL_Window *window)
{
	static DISPLAYCONFIG_PATH_INFO paths[MAXIMUM_DISPLAY_PATHS];
	static DISPLAYCONFIG_MODE_INFO modes[MAXIMUM_DISPLAY_PATHS * 3];
	UINT32 path_count = MAXIMUM_DISPLAY_PATHS, mode_count = MAXIMUM_DISPLAY_PATHS * 3, index;
	POINT origin = { 0, 0 };
	MONITORINFOEXW monitor;
	HWND handle = window ? SDL_GetPointerProperty(SDL_GetWindowProperties(window),
		SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL) : NULL;
	int bits = 0;

	monitor.cbSize = sizeof(monitor);
	if (!GetMonitorInfoW(handle ? MonitorFromWindow(handle, MONITOR_DEFAULTTOPRIMARY) :
		MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY), (MONITORINFO *)&monitor))
		return 0;
	if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths, &mode_count, modes, NULL) != ERROR_SUCCESS)
		return 0;
	for (index = 0; index < path_count; index++)
	{
		DISPLAYCONFIG_SOURCE_DEVICE_NAME source = { 0 };
		DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color = { 0 };

		source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
		source.header.size = sizeof(source);
		source.header.adapterId = paths[index].sourceInfo.adapterId;
		source.header.id = paths[index].sourceInfo.id;
		if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS ||
			lstrcmpiW(source.viewGdiDeviceName, monitor.szDevice))
			continue;
		color.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
		color.header.size = sizeof(color);
		color.header.adapterId = paths[index].targetInfo.adapterId;
		color.header.id = paths[index].targetInfo.id;
		if (DisplayConfigGetDeviceInfo(&color.header) != ERROR_SUCCESS || !color.bitsPerColorChannel)
			continue;
		if (!bits || (int)color.bitsPerColorChannel < bits)
			bits = (int)color.bitsPerColorChannel;
	}
	return bits;
}

void win32_window_borderless_apply(SDL_Window *window)
{
	HWND handle;
	LONG_PTR style;

	if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) || SDL_GetWindowFullscreenMode(window))
		return;
	handle = SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
	if (!handle)
		return;
	style = GetWindowLongPtr(handle, GWL_STYLE);
	if (!(style & WS_POPUP) && !(GetWindowLongPtr(handle, GWL_EXSTYLE) & WS_EX_TOPMOST))
		return;
	SetWindowLongPtr(handle, GWL_STYLE, style & ~WS_POPUP);
	SetWindowPos(handle, HWND_NOTOPMOST, 0, 0, 0, 0,
		SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
