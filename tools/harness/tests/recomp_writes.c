/*
RECOMP_WRITES.C

Force short writes and connection loss after part of a record.
*/

#include "recomp_events.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int limit;
static char received[4096];
static int used;

static int test_write(const char *bytes, int size)
{
	if (limit < 0)
		return -1;
	if (size > limit)
		size = limit;
	assert(used + size < (int)sizeof(received));
	memcpy(received + used, bytes, size);
	used += size;
	received[used] = 0;
	return size;
}

#define HALO_BUILD_NUMBER 67
#define HALO_BUILD_VERSION ""
#include "faults.inc"

int main(void)
{
	int i;
	char *line;

	assert(start_channel(NULL) == _recomp_off);
	assert(start_channel("") == _recomp_off);
#ifdef _WIN32
	assert(start_channel("\\\\.\\pipe\\RecompLauncher-test") == _recomp_active);
#else
	assert(start_channel("/tmp/local") == _recomp_active);
#endif
	recomp_events_send(1, 0);
	recomp_events_frame(0);
	assert(!used);
	limit = 7;
	recomp_events_frame(1);
	assert(used == 7);
	limit = -1;
	recomp_events_frame(2);
	assert(!channel.connected && channel.count == 1);
	used = 0;
	limit = 5;
	for (i = 0; i < 40; i++)
		recomp_events_frame(2002 + i);
	line = strchr(received, '\n');
	assert(line && strstr(received, "build-67"));
	assert(!strcmp(line + 1, "{\"t\":\"event\",\"name\":\"mission_01\",\"frame\":0}\n"));
	recomp_events_send(5, 900);
	recomp_events_frame(3000);
	assert(channel.sent == 5);
	recomp_events_send(5, 300);
	limit = -1;
	recomp_events_frame(3001);
	assert(channel.count == 2);
	used = 0;
	limit = 512;
	recomp_events_frame(5001);
	puts(received);
	for (i = 0; i < MAXIMUM_EVENTS + 1; i++)
		recomp_events_send(3, 0);
	assert(channel.state == _recomp_failed && !channel.count);
	recomp_events_stop();
	assert(!channel.state && !channel.session[0]);
	return 0;
}
