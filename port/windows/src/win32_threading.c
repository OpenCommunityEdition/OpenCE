/*
WIN32_THREADING.C

The NVIDIA OpenGL driver reads the application profile at initialisation:
its threads (display.nvidia_threading), and whether it presents frames
through DXGI (display.nvidia_present), as HDR on a fullscreen window needs.
Create a temporary profile only for an unclaimed OpenCE.exe. Read it back
in a new session, then remove it after the first context. A per-user
receipt, which names the profile and each setting written to it, allows the
next start to recover an interrupted initialisation.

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
#define APPLICATION_MISSING (-166)
#define SETTING_MISSING (-160)
#define PROFILE_CHANGED 1
#define VERSION(object, version) ((DWORD)sizeof(object) | ((version) << 16))

/* the settings the game may ask for (driver_threading.h), each with its
value: OGL_THREAD_CONTROL's on, OGL_CPL_PREFER_DXPRESENT's enabled */
static const struct
{
	int request;
	DWORD id, value;
	const char *name;
} driver_requests[] =
{
	{ DRIVER_THREADING, 0x20c1221e, 1, "Threaded optimisation" },
	{ DRIVER_DXGI_PRESENT, 0x20d690f8, 1, "Vulkan/OpenGL present method" },
};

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
/* what the temporary profile was made as: its name's number, and the settings
written to it (an id of 0: none). Older versions of the game, which asked for
threading alone, kept only the number. */
static struct
{
	DWORD number[4];
	struct
	{
		DWORD id, value;
	} settings[ARRAYSIZE(driver_requests)];
} receipt;
static int pending;
/* the profile is this start's, not read back yet, nor its removal tried */
static int unverified;
/* the requests to make, and those the profile found has */
static int wanted, granted;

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
		receipt.number[0], receipt.number[1], receipt.number[2], receipt.number[3]);
}

/* the receipt an interrupted start left: 1, 0 without one, or -1 */
static int receipt_read(void)
{
	DWORD bytes = sizeof(receipt);
	LONG status = RegGetValueW(HKEY_CURRENT_USER, OWNER_KEY, OWNER_VALUE, RRF_RT_REG_BINARY,
		NULL, &receipt, &bytes);

	if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND)
		return 0;
	if (status != ERROR_SUCCESS)
		return -1;
	if (bytes == sizeof(receipt.number))
	{
		memset(receipt.settings, 0, sizeof(receipt.settings));
		receipt.settings[0].id = driver_requests[0].id;
		receipt.settings[0].value = driver_requests[0].value;
	}
	else if (bytes != sizeof(receipt))
		return -1;
	return 1;
}

/* whether the game wrote this setting, with this value */
static int receipt_has(DWORD id, DWORD value)
{
	int index;

	for (index = 0; index < ARRAYSIZE(receipt.settings); index++)
	{
		if (receipt.settings[index].id == id)
			return receipt.settings[index].value == value;
	}
	return 0;
}

enum operation
{
	apply,
	verify,
	restore,
	check_absent
};

/* a profile the player has edited or shared is no longer ours: it holds the
settings of the receipt (held: how many it has as they were written), and
nothing else. any_settings: only its name and application need be ours. */
static int owned(const struct driver_application *app, const struct driver_profile *info, DWORD held,
	int any_settings)
{
	wchar_t name[128];
	DWORD written = 0;
	int index;

	for (index = 0; index < ARRAYSIZE(receipt.settings); index++)
		written += receipt.settings[index].id != 0;
	profile_name(name);
	return !info->predefined && info->applications == 1 &&
		(any_settings || (held && held == written && info->settings == written)) &&
		!wcscmp(info->name, name) && !app->predefined && !_wcsicmp(app->name, APP_NAME) &&
		!app->title[0] && !app->launcher[0] && !app->folder[0] && !app->flags && !app->command[0];
}

static int profile_operation(void *session, enum operation operation)
{
	struct driver_application app = { VERSION(app, 4) };
	struct driver_profile info = { VERSION(info, 1) };
	struct driver_setting setting;
	void *profile = NULL;
	DWORD held = 0;
	int result, refused = 0, index;

	result = api.find(session, APP_NAME, &profile, &app);
	if (result == APPLICATION_MISSING)
	{
		if (operation != apply)
			return operation == verify ? APPLICATION_MISSING : 0;
		memset(&receipt, 0, sizeof(receipt));
		if (BCryptGenRandom(NULL, (PUCHAR)receipt.number, sizeof(receipt.number), BCRYPT_USE_SYSTEM_PREFERRED_RNG))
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
		for (index = 0; index < ARRAYSIZE(driver_requests); index++)
		{
			if (!(wanted & driver_requests[index].request))
				continue;
			memset(&setting, 0, sizeof(setting));
			setting.version = VERSION(setting, 1);
			setting.id = driver_requests[index].id;
			setting.current[0] = driver_requests[index].value;
			result = api.set(session, profile, &setting);
			if (result)
			{
				/* (a driver without one setting still takes the others) */
				platform_log("NVIDIA profile: the driver refused the %s (%d)", driver_requests[index].name, result);
				refused = result;
				wanted &= ~driver_requests[index].request;
				continue;
			}
			receipt.settings[index].id = driver_requests[index].id;
			receipt.settings[index].value = driver_requests[index].value;
		}
		if (!wanted)
			return refused;
		/* (write the recovery receipt before the only persistent change) */
		result = RegSetKeyValueW(HKEY_CURRENT_USER, OWNER_KEY, OWNER_VALUE, REG_BINARY,
			&receipt, sizeof(receipt));
		if (result != ERROR_SUCCESS)
			return result;
		pending = unverified = 1;
		return api.save(session);
	}
	if (result)
		return result;
	if (operation == check_absent)
		return -1;
	granted = 0;
	for (index = 0; index < ARRAYSIZE(driver_requests); index++)
	{
		memset(&setting, 0, sizeof(setting));
		setting.version = VERSION(setting, 1);
		result = api.get(session, profile, driver_requests[index].id, &setting);
		if (result && result != SETTING_MISSING)
			return result;
		/* (set in this profile, not in the global one it inherits) */
		if (!result && !setting.type && !setting.location && !setting.predefined &&
			receipt_has(driver_requests[index].id, setting.current[0]))
			held++;
		if (!result && !setting.type && setting.current[0] == driver_requests[index].value)
			granted |= driver_requests[index].request;
		else if (operation == apply && (wanted & driver_requests[index].request))
		{
			/* (a pre-existing driver profile always belongs to the player) */
			platform_log("NVIDIA profile: keeping the existing OpenCE.exe profile and its %s",
				driver_requests[index].name);
		}
	}
	if (operation == apply)
		return 0;
	result = api.info(session, profile, &info);
	if (result)
		return result;
	/* (one the driver did not keep as written moments ago is still ours to
	remove, by its random name: the player has had no chance to edit it) */
	if (!owned(&app, &info, held, operation == restore && unverified) || (operation == verify && (granted & wanted) != wanted))
		return PROFILE_CHANGED;
	if (operation == verify)
	{
		unverified = 0;
		return 0;
	}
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
		platform_log("NVIDIA profile: keeping the edited profile");
		pending = 0;
		return 1;
	}
	if (result)
		platform_log("NVIDIA profile: operation %d failed (%d)", operation, result);
	return !result;
}

static int restore_profile(void)
{
	int restored;

	if (!pending)
		return 1;
	restored = initialized && run_operation(restore);
	/* (by its name alone only at once: before a later attempt the player can
	have edited it, so that one needs the receipt's settings exactly) */
	unverified = 0;
	if (!restored)
		return 0;
	if (pending)
	{
		if (!run_operation(check_absent))
			return 0;
		platform_log("NVIDIA profile: temporary OpenCE profile removed");
		pending = 0;
	}
	if (RegDeleteKeyValueW(HKEY_CURRENT_USER, OWNER_KEY, OWNER_VALUE) != ERROR_SUCCESS)
		platform_log("NVIDIA profile: could not clear the profile receipt");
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

int win32_threading_start(int requests)
{
	HANDLE lock;
	DWORD wait;
	int left;

	wanted = requests;
	if (!game_executable())
		return 0;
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
	left = receipt_read();
	if (left < 0)
	{
		platform_log("NVIDIA profile: cannot read an earlier start's receipt; leaving the driver's settings as they are");
		return 0;
	}
	pending = left;
	if (!requests && !pending)
		return 0;
	if (!load_driver() || !restore_profile() || !requests)
		return 0;
	if (GetModuleHandleW(L"nvoglv32.dll"))
		return 0;
	if (!run_operation(apply) || (pending && !run_operation(verify)))
	{
		restore_profile();
		return 0;
	}
	if (granted & requests)
	{
		platform_log("NVIDIA profile: read back before OpenGL initialisation (%s profile)",
			pending ? "temporary OpenCE" : "existing");
	}
	return granted & requests;
}
