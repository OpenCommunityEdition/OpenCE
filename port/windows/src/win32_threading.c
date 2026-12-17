/*
WIN32_THREADING.C

The NVIDIA OpenGL driver reads the application profile at initialisation.
Create a temporary profile only for an unclaimed OpenCE.exe. Read it back
in a new session, then remove it after the first context. A per-user
receipt allows the next start to recover an interrupted initialisation.

Interface numbers and versioned layouts from NVIDIA's public NVAPI Driver
Settings reference (nvapi_interface.h, nvapi.h, NvApiDriverSettings.h).
No NVAPI import library or driver redistributable is needed.
*/

#include <windows.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "driver_threading.h"

void platform_log(const char *format, ...);

#define APP_NAME L"opence.exe"
#define OWNER_KEY L"Software\\OpenCE"
#define OWNER_VALUE L"PendingOpenGLProfile"
#define THREAD_CONTROL 0x20c1221e
#define THREAD_ON 1
#define APPLICATION_MISSING (-166)
#define SETTING_MISSING (-160)
#define PROFILE_CHANGED 1
#define VERSION(object, version) ((DWORD)sizeof(object) | ((version) << 16))

typedef wchar_t driver_string[2048];

struct driver_profile
{
	DWORD version;
	driver_string name;
	DWORD gpu, predefined, applications, settings;
};

struct driver_application
{
	DWORD version, predefined;
	driver_string name, title, launcher, folder;
	DWORD flags;
	driver_string command;
};

/* the largest member of each value union is a length and 4096 bytes */
struct driver_setting
{
	DWORD version;
	driver_string name;
	DWORD id, type, location, predefined, valid;
	DWORD original[1025], current[1025];
};

struct driver_api
{
	int (__cdecl *initialize)(void);
	int (__cdecl *unload)(void);
	int (__cdecl *create_session)(void **);
	int (__cdecl *destroy_session)(void *);
	int (__cdecl *load)(void *);
	int (__cdecl *save)(void *);
	int (__cdecl *find)(void *, const wchar_t *, void **, struct driver_application *);
	int (__cdecl *info)(void *, void *, struct driver_profile *);
	int (__cdecl *create_profile)(void *, struct driver_profile *, void **);
	int (__cdecl *create_application)(void *, void *, struct driver_application *);
	int (__cdecl *set)(void *, void *, struct driver_setting *);
	int (__cdecl *get)(void *, void *, DWORD, struct driver_setting *);
	int (__cdecl *remove)(void *, void *);
};

static struct driver_api api;
static HMODULE library;
static HANDLE startup_lock;
static int initialized;
static DWORD receipt[4];
static int pending;

static int load_driver(void)
{
	void *(__cdecl *query)(DWORD);

	library = LoadLibraryExW(L"nvapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (!library)
		return 0;
	query = (void *(__cdecl *)(DWORD))GetProcAddress(library, "nvapi_QueryInterface");
	if (!query)
		return 0;
#define ENTRY(member, number) if (!(api.member = query(number))) return 0
	ENTRY(initialize, 0x0150e828);
	ENTRY(unload, 0xd22bdd7e);
	ENTRY(create_session, 0x0694d52e);
	ENTRY(destroy_session, 0xdad9cff8);
	ENTRY(load, 0x375dbd6b);
	ENTRY(save, 0xfcbc7e14);
	ENTRY(find, 0xeee566b2);
	ENTRY(info, 0x61cd6fd6);
	ENTRY(create_profile, 0xcc176068);
	ENTRY(create_application, 0x4347a9de);
	ENTRY(set, 0x577dd202);
	ENTRY(get, 0x73bf8338);
	ENTRY(remove, 0x17093206);
#undef ENTRY
	initialized = api.initialize() == 0;
	return initialized;
}

static void profile_name(wchar_t *name)
{
	_snwprintf(name, 128, L"OpenCE temporary %08lx%08lx%08lx%08lx",
		receipt[0], receipt[1], receipt[2], receipt[3]);
}

enum operation
{
	apply,
	verify,
	restore,
	check_absent
};

/* a profile the player has edited or shared is no longer ours */
static int owned(const struct driver_application *app, const struct driver_profile *info,
	const struct driver_setting *setting)
{
	wchar_t name[128];

	profile_name(name);
	return !info->predefined && info->applications == 1 && info->settings == 1 &&
		!wcscmp(info->name, name) && !app->predefined && !_wcsicmp(app->name, APP_NAME) &&
		!app->title[0] && !app->launcher[0] && !app->folder[0] && !app->flags && !app->command[0] &&
		setting->id == THREAD_CONTROL && !setting->type && !setting->location &&
		!setting->predefined && setting->current[0] == THREAD_ON;
}

static int profile_operation(void *session, enum operation operation)
{
	struct driver_application app = { VERSION(app, 4) };
	struct driver_profile info = { VERSION(info, 1) };
	struct driver_setting setting = { VERSION(setting, 1) };
	void *profile = NULL;
	int result;

	result = api.find(session, APP_NAME, &profile, &app);
	if (result == APPLICATION_MISSING)
	{
		if (operation != apply)
			return operation == verify ? APPLICATION_MISSING : 0;
		if (BCryptGenRandom(NULL, (PUCHAR)receipt, sizeof(receipt), BCRYPT_USE_SYSTEM_PREFERRED_RNG))
			return -1;
		profile_name(info.name);
		result = api.create_profile(session, &info, &profile);
		if (result)
			return result;
		memset(&app, 0, sizeof(app));
		app.version = VERSION(app, 4);
		wcscpy(app.name, APP_NAME);
		result = api.create_application(session, profile, &app);
		if (result)
			return result;
		setting.id = THREAD_CONTROL;
		setting.current[0] = THREAD_ON;
		result = api.set(session, profile, &setting);
		if (result)
			return result;
		/* (write the recovery receipt before the only persistent change) */
		result = RegSetKeyValueW(HKEY_CURRENT_USER, OWNER_KEY, OWNER_VALUE, REG_BINARY,
			receipt, sizeof(receipt));
		if (result != ERROR_SUCCESS)
			return result;
		pending = 1;
		return api.save(session);
	}
	if (result)
		return result;
	if (operation == check_absent)
		return -1;
	result = api.get(session, profile, THREAD_CONTROL, &setting);
	if (result == SETTING_MISSING && operation == restore)
		return PROFILE_CHANGED;
	if (result)
		return result;
	if (operation == apply)
	{
		/* (a pre-existing driver profile always belongs to the player) */
		if (!setting.type && setting.current[0] == THREAD_ON)
			return 0;
		platform_log("NVIDIA threading: keeping the existing OpenCE.exe profile");
		return -1;
	}
	result = api.info(session, profile, &info);
	if (result)
		return result;
	if (!owned(&app, &info, &setting))
		return PROFILE_CHANGED;
	if (operation == verify)
		return 0;
	result = api.remove(session, profile);
	return result ? result : api.save(session);
}

static int run_operation(enum operation operation)
{
	void *session = NULL;
	int result = api.create_session(&session);

	if (!result)
	{
		result = api.load(session);
		if (!result)
			result = profile_operation(session, operation);
		api.destroy_session(session);
	}
	if (operation == restore && result == PROFILE_CHANGED)
	{
		/* A player edit ends ownership, even if the original value is
		selected again later. Forget the receipt and leave the profile. */
		platform_log("NVIDIA threading: keeping the edited profile");
		pending = 0;
		return 1;
	}
	if (result)
		platform_log("NVIDIA threading: profile operation %d failed (%d)", operation, result);
	return !result;
}

static int restore_profile(void)
{
	if (!pending)
		return 1;
	if (!initialized || !run_operation(restore))
		return 0;
	if (pending)
	{
		if (!run_operation(check_absent))
			return 0;
		platform_log("NVIDIA threading: temporary OpenCE profile removed");
		pending = 0;
	}
	if (RegDeleteKeyValueW(HKEY_CURRENT_USER, OWNER_KEY, OWNER_VALUE) != ERROR_SUCCESS)
		platform_log("NVIDIA threading: could not clear the profile receipt");
	return 1;
}

int win32_threading_finish(void)
{
	int restored = restore_profile();

	if (initialized)
		api.unload();
	initialized = 0;
	if (library)
		FreeLibrary(library);
	library = NULL;
	if (startup_lock)
	{
		ReleaseMutex(startup_lock);
		CloseHandle(startup_lock);
		startup_lock = NULL;
	}
	return restored;
}

static void finish_at_exit(void)
{
	if (startup_lock)
		win32_threading_finish();
}

static int game_executable(void)
{
	wchar_t path[1024], *name;
	DWORD length = GetModuleFileNameW(NULL, path, ARRAYSIZE(path));

	if (!length || length >= ARRAYSIZE(path))
		return 0;
	name = wcsrchr(path, L'\\');
	return name && !_wcsicmp(name + 1, APP_NAME);
}

int win32_threading_start(int request)
{
	HANDLE lock;
	DWORD wait, bytes = sizeof(receipt);
	LONG status;

	if (!game_executable())
		return !request;
	/* (even a default launch must not race another copy's temporary
	profile between its creation and the first GL context) */
	lock = CreateMutexW(NULL, FALSE, L"Local\\OpenCE.OpenGLStartup");
	if (!lock)
		return -1;
	wait = WaitForSingleObject(lock, 15000);
	if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED)
	{
		CloseHandle(lock);
		return -1;
	}
	startup_lock = lock;
	if (atexit(finish_at_exit))
		return 0;
	status = RegGetValueW(HKEY_CURRENT_USER, OWNER_KEY, OWNER_VALUE, RRF_RT_REG_BINARY,
		NULL, receipt, &bytes);
	if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND)
		return 0;
	if (status == ERROR_SUCCESS && bytes != sizeof(receipt))
		return 0;
	pending = status == ERROR_SUCCESS;
	if (!request && !pending)
		return 1;
	if (!load_driver() || !restore_profile())
		return 0;
	if (!request)
		return 1;
	if (GetModuleHandleW(L"nvoglv32.dll"))
		return 0;
	if (!run_operation(apply) || (pending && !run_operation(verify)))
	{
		restore_profile();
		return 0;
	}
	platform_log("NVIDIA threading: verified On before OpenGL initialisation (%s profile)",
		pending ? "temporary OpenCE" : "existing");
	return 1;
}
