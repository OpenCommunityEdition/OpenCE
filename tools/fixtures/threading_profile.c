/* A private, in-memory driver database. No NVAPI session or registry writes. */
#include <assert.h>
#include <windows.h>

static int cleared, receipt_status, receipt_writes;
/* the receipt in the registry */
static unsigned char stored[64];
static DWORD stored_bytes;
#define RegDeleteKeyValueW(key, path, name) (cleared++, ERROR_SUCCESS)
#define RegSetKeyValueW(key, path, name, type, data, bytes) (receipt_writes++, \
	assert((bytes) <= sizeof(stored)), memcpy(stored, data, bytes), stored_bytes = (bytes), receipt_status)
#define RegGetValueW(key, path, name, flags, type, data, bytes) \
	(!stored_bytes ? ERROR_FILE_NOT_FOUND : *(bytes) < stored_bytes ? ERROR_MORE_DATA : \
		(memcpy(data, stored, stored_bytes), *(bytes) = stored_bytes, ERROR_SUCCESS))
#include "../../port/windows/src/win32_threading.c"

static struct driver_application application;
static struct driver_profile profile;
/* the settings by driver_requests' order; an id of 0: not in the profile */
static struct driver_setting values[2];
static int deleted, saved, read_status;
/* a setting this driver does not take, and one it saves as another value */
static DWORD refused_id, altered_id;

void platform_log(const char *format, ...) {}
static int open_session(void **session) { *session = &profile; return 0; }
static int success(void *session) { return 0; }
static int unload(void) { return 0; }
static int save(void *session)
{
	assert(pending);
	if (!deleted)
		assert(receipt_writes == 1 && receipt_status == ERROR_SUCCESS);
	saved++;
	if (!deleted && altered_id)
		values[altered_id == driver_requests[1].id].current[0] ^= 1;
	return 0;
}
static int create_profile(void *session, struct driver_profile *info, void **out)
{
	assert(deleted);
	deleted = 0;
	profile = *info;
	memset(values, 0, sizeof(values));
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
static int setting_index(DWORD id)
{
	assert(id == driver_requests[0].id || id == driver_requests[1].id);
	return id == driver_requests[1].id;
}
static int set(void *session, void *handle, struct driver_setting *setting)
{
	assert(handle == &profile);
	if (setting->id == refused_id)
		return -160;
	values[setting_index(setting->id)] = *setting;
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
	*out = values[setting_index(id)];
	return read_status ? read_status : out->id ? 0 : SETTING_MISSING;
}
static int delete_profile(void *session, void *handle)
{
	assert(handle == &profile);
	deleted++;
	return 0;
}

/* the game started again after an interrupted start: all it knows of the
profile is the receipt in the registry */
static void restart(DWORD bytes)
{
	stored_bytes = bytes;
	memset(&receipt, 0xff, sizeof(receipt));
	assert(receipt_read() == 1);
	pending = 1;
	unverified = cleared = deleted = saved = 0;
}

/* a new temporary profile with these requests, its start then interrupted */
static void interrupted(int requests)
{
	pending = receipt_writes = 0;
	deleted = 1;
	read_status = 0;
	wanted = requests;
	assert(run_operation(apply) && run_operation(verify));
	restart(stored_bytes);
}

static void original(void)
{
	memset(&application, 0, sizeof(application));
	memset(&profile, 0, sizeof(profile));
	memset(values, 0, sizeof(values));
	memset(&receipt, 0, sizeof(receipt));
	receipt.settings[0].id = driver_requests[0].id;
	receipt.settings[0].value = driver_requests[0].value;
	profile_name(profile.name);
	profile.applications = profile.settings = 1;
	wcscpy(application.name, APP_NAME);
	values[0].id = driver_requests[0].id;
	values[0].current[0] = driver_requests[0].value;
	wanted = DRIVER_THREADING;
	read_status = unverified = cleared = deleted = saved = 0;
	pending = 1;
}

static void keep_edit(void)
{
	assert(restore_profile());
	assert(!pending && cleared == 1 && !deleted && !saved);
	original();
}

/* the player's edit of an interrupted start's profile, which the next start
leaves as it is */
static void keep_interrupted(void)
{
	assert(restore_profile());
	assert(!pending && cleared == 1 && !deleted && !saved);
}

/* Interrupted starts with each choice of requests. */
static void interruptions(void)
{
	int requests, index;

	for (requests = 1; requests <= (DRIVER_THREADING | DRIVER_DXGI_PRESENT); requests++)
	{
		interrupted(requests);
		assert(restore_profile());
		assert(deleted == 1 && saved == 1 && !pending && cleared == 1);

		for (index = 0; index < 2; index++)
		{
			DWORD value;

			/* (each setting changed, or added as the game would have asked) */
			for (value = 0; value <= 2; value++)
			{
				interrupted(requests);
				if (values[index].id && values[index].current[0] == value)
					continue;
				if (!values[index].id)
					profile.settings++;
				values[index].id = driver_requests[index].id;
				values[index].current[0] = value;
				keep_interrupted();
			}
			/* (taken out) */
			interrupted(requests);
			if (values[index].id)
			{
				values[index].id = 0;
				profile.settings--;
				keep_interrupted();
			}
		}
	}
	/* One setting exchanged for the other: as many as were written. */
	interrupted(DRIVER_THREADING);
	values[1] = values[0];
	values[1].id = driver_requests[1].id;
	values[0].id = 0;
	keep_interrupted();

	/* An older version's receipt, the number alone: threading alone. */
	interrupted(DRIVER_THREADING);
	restart(sizeof(receipt.number));
	assert(restore_profile() && deleted == 1 && saved == 1 && cleared == 1);
	interrupted(DRIVER_THREADING | DRIVER_DXGI_PRESENT);
	restart(sizeof(receipt.number));
	keep_interrupted();
	interrupted(DRIVER_DXGI_PRESENT);
	restart(sizeof(receipt.number));
	keep_interrupted();

	/* A receipt of a size no version writes proves nothing. */
	stored_bytes = sizeof(receipt.number) + 4;
	assert(receipt_read() == -1);
	stored_bytes = sizeof(receipt) + 4;
	assert(receipt_read() == -1);
	stored_bytes = 0;
	assert(!receipt_read());
}

/* A driver that takes one request of two, or none. */
static void refusals(void)
{
	int index;

	for (index = 0; index < 2; index++)
	{
		int other = driver_requests[!index].request;

		pending = receipt_writes = cleared = deleted = saved = 0;
		deleted = 1;
		refused_id = driver_requests[index].id;
		wanted = DRIVER_THREADING | DRIVER_DXGI_PRESENT;
		assert(run_operation(apply) && run_operation(verify));
		assert(wanted == other && granted == other && profile.settings == 1);
		restart(stored_bytes);
		assert(restore_profile() && deleted == 1 && saved == 1 && cleared == 1);
		/* (nothing left to ask: nothing is written) */
		pending = receipt_writes = saved = 0;
		deleted = 1;
		wanted = driver_requests[index].request;
		assert(!run_operation(apply));
		assert(!pending && !receipt_writes && !saved);
	}
	refused_id = 0;
}

/* A profile the driver does not keep as written is taken out by the start
that made it; found by a later start, it may be the player's edit. */
static void alterations(void)
{
	pending = receipt_writes = cleared = saved = 0;
	deleted = 1;
	altered_id = driver_requests[1].id;
	wanted = DRIVER_THREADING | DRIVER_DXGI_PRESENT;
	assert(run_operation(apply) && !run_operation(verify));
	assert(restore_profile());
	assert(deleted == 1 && saved == 2 && !pending && cleared == 1);

	pending = receipt_writes = 0;
	deleted = 1;
	wanted = DRIVER_THREADING | DRIVER_DXGI_PRESENT;
	assert(run_operation(apply));
	restart(stored_bytes);
	keep_interrupted();

	/* (but not one with another name or application) */
	pending = receipt_writes = 0;
	deleted = 1;
	assert(run_operation(apply) && !run_operation(verify));
	profile.applications++;
	cleared = deleted = saved = 0;
	keep_interrupted();
	altered_id = 0;
}

/* The start's own cleanup fails with its read back, and win32_threading_finish tries again.
The player has had time to edit the profile by then, so only one that is
exactly the receipt's goes. */
static void retries(void)
{
	int edited, index;

	for (edited = 0; edited <= 2; edited++)
	{
		pending = receipt_writes = cleared = saved = 0;
		deleted = initialized = 1;
		wanted = DRIVER_THREADING;
		assert(run_operation(apply));
		read_status = -137;
		assert(!run_operation(verify) && !restore_profile());
		assert(pending && !cleared && !deleted);
		read_status = 0;
		if (edited == 1)
		{
			/* (the player's own present method, beside the game's threading) */
			profile.settings++;
			values[1].id = driver_requests[1].id;
			values[1].current[0] = 2;
		}
		else if (edited == 2)
			values[0].current[0] = 2;
		assert(win32_threading_finish());
		assert(deleted == !edited && saved == 1 + !edited && !pending && cleared == 1);
	}

	/* (as many failures as there are, the last attempt is as strict) */
	pending = receipt_writes = cleared = saved = 0;
	deleted = initialized = 1;
	assert(run_operation(apply));
	read_status = -137;
	assert(!run_operation(verify));
	for (index = 0; index < 3; index++)
		assert(!restore_profile() && pending);
	read_status = 0;
	values[0].current[0] = 0;
	assert(win32_threading_finish());
	assert(!deleted && !pending && cleared == 1);
	initialized = 1;
}

int main(void)
{
	api.unload = unload;
	api.create_session = open_session;
	api.destroy_session = api.load = success;
	api.save = save;
	api.find = find;
	api.create_profile = create_profile;
	api.create_application = add_application;
	api.set = set;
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

	/* Both requests go into one profile, are read back, and leave with it. */
	pending = 0;
	deleted = 1;
	receipt_writes = 0;
	wanted = DRIVER_THREADING | DRIVER_DXGI_PRESENT;
	assert(run_operation(apply) && run_operation(verify) && granted == wanted);
	assert(profile.settings == 2 && values[0].current[0] == 1 && values[1].id == 0x20d690f8 && values[1].current[0] == 1);
	assert(restore_profile());
	assert(deleted == 1 && saved == 2 && !pending && cleared == 1);
	/* ... and one alone holds nothing of the other. */
	original();
	pending = 0;
	deleted = 1;
	receipt_writes = 0;
	wanted = DRIVER_DXGI_PRESENT;
	assert(run_operation(apply) && run_operation(verify) && granted == wanted);
	assert(profile.settings == 1 && !values[0].id && values[1].id);
	assert(restore_profile() && deleted == 1);
	/* A profile that lacks a request it was to have does not verify. */
	original();
	wanted = DRIVER_THREADING | DRIVER_DXGI_PRESENT;
	assert(!run_operation(verify));
	original();

	/* A profile found before applying the request is never written: what it
	already has counts, the rest is the player's. */
	pending = 0;
	assert(run_operation(apply) && granted == DRIVER_THREADING);
	wanted = DRIVER_THREADING | DRIVER_DXGI_PRESENT;
	assert(run_operation(apply) && granted == DRIVER_THREADING);
	values[1].id = driver_requests[1].id;
	values[1].current[0] = 1;
	values[1].location = 1;
	assert(run_operation(apply) && granted == wanted);
	values[0].current[0] = 0;
	assert(run_operation(apply) && granted == DRIVER_DXGI_PRESENT);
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
	/* (the player's own present method beside the game's threading) */
	profile.settings++;
	values[1].id = driver_requests[1].id;
	values[1].current[0] = 2;
	keep_edit();
	/* (... or the very one the game would have asked for) */
	profile.settings++;
	values[1].id = driver_requests[1].id;
	values[1].current[0] = driver_requests[1].value;
	keep_edit();
	application.predefined = 1;
	keep_edit();
	application.title[0] = L'X';
	keep_edit();
	application.folder[0] = L'X';
	keep_edit();
	application.flags = 1;
	keep_edit();
	values[0].current[0] = 0;
	keep_edit();
	values[0].location = 1;
	keep_edit();
	values[0].predefined = 1;
	keep_edit();
	read_status = SETTING_MISSING;
	keep_edit();

	interruptions();
	refusals();
	alterations();
	retries();
	original();

	/* A driver error tells us nothing about ownership. Retry next time. */
	read_status = -137;
	assert(!restore_profile());
	assert(pending && !cleared && !deleted && !saved);
	return 0;
}
