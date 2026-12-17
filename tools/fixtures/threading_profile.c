/* A private, in-memory driver database. No NVAPI session or registry writes. */
#include <assert.h>
#include <windows.h>

static int cleared, receipt_status, receipt_writes;
#define RegDeleteKeyValueW(key, path, name) (cleared++, ERROR_SUCCESS)
#define RegSetKeyValueW(key, path, name, type, data, bytes) (receipt_writes++, receipt_status)
#include "../../port/windows/src/win32_threading.c"

static struct driver_application application;
static struct driver_profile profile;
static struct driver_setting value;
static int deleted, saved, read_status;

void platform_log(const char *format, ...) {}
static int open_session(void **session) { *session = &profile; return 0; }
static int success(void *session) { return 0; }
static int save(void *session)
{
	assert(pending);
	if (!deleted)
		assert(receipt_writes == 1 && receipt_status == ERROR_SUCCESS);
	saved++;
	return 0;
}
static int create_profile(void *session, struct driver_profile *info, void **out)
{
	assert(deleted);
	deleted = 0;
	profile = *info;
	*out = &profile;
	return 0;
}
static int add_application(void *session, void *handle, struct driver_application *app)
{
	assert(handle == &profile);
	application = *app;
	profile.applications++;
	return 0;
}
static int set_threading(void *session, void *handle, struct driver_setting *setting)
{
	assert(handle == &profile);
	value = *setting;
	profile.settings++;
	return 0;
}
static int find(void *session, const wchar_t *name, void **out, struct driver_application *app)
{
	assert(!_wcsicmp(name, L"opence.exe"));
	if (deleted)
		return APPLICATION_MISSING;
	*out = &profile;
	*app = application;
	return 0;
}
static int info(void *session, void *handle, struct driver_profile *out)
{
	*out = profile;
	return 0;
}
static int get(void *session, void *handle, DWORD id, struct driver_setting *out)
{
	assert(id == THREAD_CONTROL);
	*out = value;
	return read_status;
}
static int delete_profile(void *session, void *handle)
{
	assert(handle == &profile);
	deleted++;
	return 0;
}

static void original(void)
{
	memset(&application, 0, sizeof(application));
	memset(&profile, 0, sizeof(profile));
	memset(&value, 0, sizeof(value));
	profile_name(profile.name);
	profile.applications = profile.settings = 1;
	wcscpy(application.name, APP_NAME);
	value.id = THREAD_CONTROL;
	value.current[0] = THREAD_ON;
	read_status = cleared = deleted = saved = 0;
	pending = 1;
}

static void keep_edit(void)
{
	assert(restore_profile());
	assert(!pending && cleared == 1 && !deleted && !saved);
	original();
}

int main(void)
{
	api.create_session = open_session;
	api.destroy_session = api.load = success;
	api.save = save;
	api.find = find;
	api.create_profile = create_profile;
	api.create_application = add_application;
	api.set = set_threading;
	api.get = get;
	api.info = info;
	api.remove = delete_profile;
	initialized = 1;
	original();

	/* No change can reach the driver without a recovery receipt. */
	pending = 0;
	deleted = 1;
	receipt_status = ERROR_ACCESS_DENIED;
	assert(!run_operation(apply));
	assert(receipt_writes == 1 && !saved && !pending);
	deleted = 1;
	receipt_writes = 0;
	receipt_status = ERROR_SUCCESS;
	assert(run_operation(apply));
	assert(saved == 1 && pending && run_operation(verify));
	assert(restore_profile());
	assert(deleted == 1 && saved == 2 && !pending && cleared == 1);
	original();

	/* A profile found before applying the request is never written. */
	pending = 0;
	assert(run_operation(apply));
	value.current[0] = 0;
	assert(!run_operation(apply));
	assert(!saved && !deleted && !pending);

	/* Interrupted launch. Remove only an exact match for the receipt. */
	original();
	assert(run_operation(verify));
	assert(restore_profile());
	assert(deleted == 1 && saved == 1 && !pending && cleared == 1);
	original();
	profile.name[0] = L'X';
	keep_edit();
	profile.predefined = 1;
	keep_edit();
	profile.applications++;
	keep_edit();
	profile.settings++;
	keep_edit();
	application.predefined = 1;
	keep_edit();
	application.title[0] = L'X';
	keep_edit();
	application.folder[0] = L'X';
	keep_edit();
	application.flags = 1;
	keep_edit();
	value.current[0] = 0;
	keep_edit();
	value.location = 1;
	keep_edit();
	value.predefined = 1;
	keep_edit();
	read_status = SETTING_MISSING;
	keep_edit();

	/* A driver error tells us nothing about ownership. Retry next time. */
	read_status = -137;
	assert(!restore_profile());
	assert(pending && !cleared && !deleted && !saved);
	return 0;
}
