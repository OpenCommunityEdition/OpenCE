/*
RECOMPLAUNCHER.C

Count attempts to start an update, register a link or use the machine's
invite handoff. No network, desktop or system files are needed.
*/

#include "harness.h"

#define HALO_BUILD_NUMBER 1
#define PATH_SEPARATOR "/"
#define P2P_SHA256_SIZE 32
#define DEFAULT_BROKERS "built-in"

static int managed, cleanups, threads, installs, registrations, secrets, local;
static const char *setting = "brokers.txt";
static char updater_executable[128], updater_directory[128];
static int updater_state, updater_install_state;
enum { _updater_checking, _updater_handled, _updater_available, _updater_install_running };
typedef void SDL_Thread;

#define SDL_GetAtomicInt(p) (*(p))
#define SDL_SetAtomicInt(p, v) (*(p) = (v))
#define SDL_CreateThread(proc, name, arg) (threads++, (void *)0)
#define SDL_DetachThread(thread) ((void)0)
#define updater_clean_up() (cleanups++)
#define updater_install(windowed, error, size) (++installs)
#define updater_install_failed(why) ((void)0)
#define platform_log(...) ((void)0)
#define pthread_mutex_lock(lock) ((void)0)
#define pthread_mutex_unlock(lock) ((void)0)
#define posix_register_url_scheme(scheme, text) (registrations++)
#define posix_user_secret(secret, size) (++secrets)
#define p2p_hmac_sha256(...) ((void)0)
#define recomplauncher_managed() managed
#define config_boolean(name) (!strcmp(name, "update.auto"))
#define config_real(name) 0.0
#define config_string(name) (!strcmp(name, "network.brokers_file") ? setting : "")
#define SDL_GetBasePath() "install/"

static int update_executable_path(char *path, size_t size)
{
	return snprintf(path, size, "install/opence") > 0;
}

static void config_folder(char *path, size_t size)
{
	snprintf(path, size, "data/");
}

static char *config_file_read(const char *path, size_t *size)
{
	const char *text = NULL;

	if (local && !strcmp(path, "data/brokers.txt"))
		text = "local";
	else if (!strcmp(path, "install/brokers.txt"))
		text = "bundled";
	else if (!strcmp(path, "data/explicit.txt") || !strcmp(path, "/absolute"))
		text = "custom";
	if (!text)
		return NULL;
	*size = strlen(text);
	return strdup(text);
}

#include "services.inc"

int main(int argc, char **argv)
{
	char list[128], error[128];
	unsigned char key[P2P_SHA256_SIZE];

	managed = !strcmp(argv[1], "managed");
	updater_start();
	CHECK(cleanups == !managed && threads == !managed, "game update");
	updater_directory[0] = 0;
	updater_state = _updater_handled;
	CHECK(updater_server_check() == !managed, "server check");
	CHECK(cleanups == 2 * !managed && threads == 2 * !managed, "server update");
	updater_state = _updater_available;
	updater_server_install(error, sizeof(error));
	CHECK(installs == !managed, "server install");
	updater_state = _updater_available;
	updater_server_install_start();
	CHECK(threads == 3 * !managed, "background install");

	p2p_register_url_scheme("halo", "Invite");
	handoff_key(key);
	CHECK(registrations == !managed && secrets == !managed, "invite handoff");
	brokers_list(list, sizeof(list));
	CHECK(!strcmp(list, managed ? "bundled" : DEFAULT_BROKERS), "default brokers");
	local = 1;
	brokers_list(list, sizeof(list));
	CHECK(!strcmp(list, "local"), "library brokers");
	setting = "explicit.txt";
	brokers_list(list, sizeof(list));
	CHECK(!strcmp(list, "custom"), "relative file");
	setting = "/absolute";
	brokers_list(list, sizeof(list));
	CHECK(!strcmp(list, "custom"), "absolute file");
	setting = "missing.txt";
	brokers_list(list, sizeof(list));
	CHECK(!strcmp(list, DEFAULT_BROKERS), "missing explicit file");
	return 0;
}
