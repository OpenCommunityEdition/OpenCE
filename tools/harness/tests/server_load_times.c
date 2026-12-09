#include "harness.h"

#include <stdarg.h>
#include <stdio.h>

enum { _server_log_info, _server_log_warning };
static struct
{
	long long loading_started;
	real loading_slowest;
	long loading_slowest_machine;
	boolean loading_slowest_server;
} server;
static long long now = 1000000;
static char logged[8][160];
static int logged_count;

static long long posix_server_unix_milliseconds(void) { return now; }
static void server_log(int level, char const *topic, char const *format, ...)
{
	va_list arguments;

	(void)level;
	(void)topic;
	va_start(arguments, format);
	if (logged_count < 8)
		vsnprintf(logged[logged_count], sizeof(logged[0]), format, arguments);
	va_end(arguments);
	logged_count++;
}
static void server_machine_player_names(long machine_index, char *text, long size)
{
	snprintf(text, (size_t)size, machine_index == 1 ? "Guven" : "Cristina");
}
#include "load_times.inc"

/* a machine loaded the map this many seconds after the start was sent */
static void loaded(long machine_index, boolean local, long still_loading, long long milliseconds)
{
	now = 1000000 + milliseconds;
	server_director_machine_loaded(machine_index, local, still_loading);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	char const *summary;

	server_director_loading_started();
	if (!strcmp(case_name, "server-slowest"))
	{
		/* a player in 1.0 s, the server in 5.0 s */
		loaded(1, FALSE, 1, 1000);
		loaded(0, TRUE, 0, 5000);
		server_director_machines_loaded();
		summary = logged[2];
		CHECK(logged_count == 3, "%d lines", logged_count);
		CHECK(!strcmp(summary, "the machines' loading took 5.0 s (the slowest: the server)"), "\"%s\"", summary);
	}
	else if (!strcmp(case_name, "player-slowest"))
	{
		/* the server in 2.0 s, then two players, the last in 7.5 s */
		loaded(0, TRUE, 2, 2000);
		loaded(1, FALSE, 1, 3000);
		loaded(2, FALSE, 0, 7500);
		server_director_machines_loaded();
		summary = logged[3];
		CHECK(!strcmp(summary, "the machines' loading took 7.5 s (the slowest: Cristina)"), "\"%s\"", summary);
	}
	else if (!strcmp(case_name, "next-game"))
	{
		/* the server was the slowest of the last game; this one's summary
		comes before any machine is heard of (none named) */
		loaded(0, TRUE, 0, 9000);
		server_director_machines_loaded();
		now = 1000000;
		server_director_loading_started();
		now = 1000000 + 3000;
		server_director_machines_loaded();
		summary = logged[2];
		CHECK(!strcmp(summary, "the machines' loading took 3.0 s"), "\"%s\"", summary);
	}
	else
		return 2;

	return 0;
}
