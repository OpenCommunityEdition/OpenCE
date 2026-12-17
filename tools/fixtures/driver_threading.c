/*
DRIVER_THREADING.C

The setting must be in effect before the first context, even if SDL
starts twice. A launcher or an existing driver profile takes precedence.
*/

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#undef _WIN32
#endif
#ifdef TEST_WINDOWS
#define _WIN32 1
#endif

static const char *choice, *inherited;
static int server, headless, denied, failed, busy, messages, cleanups, starts;
#ifdef TEST_WINDOWS
static int requested_on;
#endif

#ifndef TEST_WINDOWS
static char *environment(const char *name)
{
	assert(!strcmp(name, "__GL_THREADED_OPTIMIZATIONS"));
	return (char *)inherited;
}

int SDL_setenv_unsafe(const char *key, const char *value, int replace)
{
	assert(!replace && !environment(key) && !strcmp(value, "1"));
	starts++;
	if (denied)
		return -1;
	inherited = value;
	return 0;
}

int SDL_unsetenv_unsafe(const char *key)
{
	cleanups++;
	assert(!strcmp(environment(key), "1"));
	if (failed)
		return -1;
	inherited = NULL;
	return 0;
}

#define getenv environment
#endif
#include "../../port/linux/src/driver_threading.c"
#include "settings.inc"

#ifdef TEST_WINDOWS
int win32_threading_start(int on)
{
	starts++;
	requested_on = on;
	return busy ? -1 : !on || !denied;
}
int win32_threading_finish(void) { cleanups++; return !failed; }
#endif
int config_server_mode_enabled(void) { return server; }
int config_boolean(const char *name) { assert(!strcmp(name, "debug.null_renderer")); return headless; }
const char *config_string(const char *name) { assert(!strcmp(name, "display.nvidia_threading")); return choice; }
void platform_show_message(const char *title, const char *message) { messages++; }
void platform_log(const char *format, ...) {}

int main(int argc, char **argv)
{
	const char *test = argv[1];
	const char *vendor = "NVIDIA Corporation";
	const char *original = NULL;
	int on;
	unsigned i;

	for (i = 0; i < sizeof(config_settings) / sizeof(config_settings[0]); i++)
		if (!strcmp(config_settings[i].name, THREADING_SETTING))
		{
			assert(!strcmp(config_settings[i].default_value, "\"on\""));
			assert(!strcmp(config_settings[i].environment, "HALO_NVIDIA_THREADING"));
			break;
		}
	assert(i < sizeof(config_settings) / sizeof(config_settings[0]));
	server = !strcmp(test, "server");
	headless = !strcmp(test, "headless");
	denied = !strcmp(test, "denied");
	failed = !strcmp(test, "cleanup");
	busy = !strcmp(test, "busy");
	if (!strcmp(test, "unsupported")) vendor = "Intel";
	if (!strcmp(test, "amd")) vendor = "ATI Technologies Inc.";
	if (!strcmp(test, "no-context")) vendor = NULL;
	if (!strcmp(test, "inherited-on")) original = "1";
	if (!strcmp(test, "inherited-off")) original = "0";
	inherited = original;
	choice = !strcmp(test, "auto") || !strcmp(test, "invalid") ? test : "on";
	on = !strcmp(choice, "on");
	if (busy)
	{
		assert(!driver_threading_start() && !cleanups);
		return 0;
	}
	assert(driver_threading_start());
	assert(driver_threading_start());
	if (server || headless || original)
		assert(!starts && inherited == original);
	else
	{
#ifdef TEST_WINDOWS
		assert(starts == 1 && requested_on == on);
#else
		assert(starts == on);
		assert(on && !denied ? inherited && !strcmp(inherited, "1") : !inherited);
#endif
	}
	driver_threading_context(vendor);
	driver_threading_context(vendor);
	assert(messages == failed);
#ifdef TEST_WINDOWS
	assert(cleanups == (!server && !headless));
#else
	assert(cleanups == (starts && !denied));
	if (!failed) assert(inherited == original);
#endif
	return 0;
}
