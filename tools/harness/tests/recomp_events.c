/*
RECOMP_EVENTS.C

A local peer for the game's actual pipe and socket code.
*/

#include "platform.inc"
#define HALO_BUILD_VERSION "1.2.3a"
#define HALO_BUILD_NUMBER 123
#include "service.inc"
#ifndef _WIN32
#include <poll.h>
#endif
#include <assert.h>

static char session[256];

#ifdef _WIN32
static HANDLE peer;

static void listen_here(void)
{
	snprintf(session, sizeof(session), "\\\\.\\pipe\\RecompLauncher-test-%lu", GetCurrentProcessId());
	peer = CreateNamedPipeA(session, PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_NOWAIT, 1, 8192, 8192, 0, NULL);
	assert(peer != INVALID_HANDLE_VALUE);
	assert(!_putenv_s("RL_SESSION", session));
}

static void receive_lines(const char *reply, int lines)
{
	char bytes[8192];
	DWORD count;

	assert(ReadFile(peer, bytes, sizeof(bytes), &count, NULL));
	fwrite(bytes, 1, count, stdout);
	assert(WriteFile(peer, reply, (DWORD)strlen(reply), &count, NULL));
}

static void disconnect(void)
{
	assert(DisconnectNamedPipe(peer));
	CloseHandle(peer);
}
#else
static int listener, peer;

#ifdef __ANDROID__
int host_recomp_session(char *name, int size)
{
	snprintf(name, size, "%s", session);
	session[0] = 0;
	return name[0] != 0;
}
#endif

static void listen_here(void)
{
#ifdef __ANDROID__
	struct sockaddr_in address = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	socklen_t length = sizeof(address);

	listener = socket(AF_INET, SOCK_STREAM, 0);
	assert(!bind(listener, (struct sockaddr *)&address, sizeof(address)));
	assert(!getsockname(listener, (struct sockaddr *)&address, &length));
	snprintf(session, sizeof(session), "tcp:%d:test-key", ntohs(address.sin_port));
#else
	struct sockaddr_un address = { .sun_family = AF_UNIX };

	snprintf(session, sizeof(session), "/tmp/RecompLauncher-test-%d", getpid());
	strcpy(address.sun_path, session);
	listener = socket(AF_UNIX, SOCK_STREAM, 0);
	assert(!bind(listener, (struct sockaddr *)&address, sizeof(address)));
	assert(!setenv("RL_SESSION", session, 1));
#endif
	assert(!listen(listener, 1));
	peer = -1;
}

static void receive_lines(const char *reply, int lines)
{
	char bytes[8192];
	int count, i;

	if (peer < 0)
		peer = accept(listener, NULL, NULL);
	assert(peer >= 0);
	while (lines > 0)
	{
		struct pollfd ready = { peer, POLLIN, 0 };

		assert(poll(&ready, 1, 2000) == 1);
		count = recv(peer, bytes, sizeof(bytes), MSG_DONTWAIT);
		assert(count > 0);
		for (i = 0; i < count; i++)
			lines -= bytes[i] == '\n';
		fwrite(bytes, 1, count, stdout);
	}
	assert(send(peer, reply, strlen(reply), MSG_NOSIGNAL) == (int)strlen(reply));
}

static void disconnect(void)
{
	close(peer);
	close(listener);
#ifndef __ANDROID__
	assert(!unlink(session));
#endif
}
#endif

int main(void)
{
#ifdef _WIN32
	_putenv_s("RL_SESSION", "\\\\remote\\pipe\\RecompLauncher-test");
#elif defined(__ANDROID__)
	strcpy(session, "tcp:65536:not-a-port");
#else
	setenv("RL_SESSION", "relative", 1);
#endif
	assert(recomp_events_start() == _recomp_failed);
	listen_here();
	assert(recomp_events_start() == _recomp_active);
	assert(recomp_events_frame(0) == _recomp_active);
#ifdef __ANDROID__
	receive_lines("{\"t\":\"qui", 2);
#else
	receive_lines("{\"t\":\"qui", 1);
#endif
	recomp_events_send(_recomp_save_loaded, 0);
	recomp_events_frame(10);
	receive_lines("et\",\"more\":true}\nnot json\n{\"t\":\"peek\"}\n", 1);
	recomp_events_send(1, 0);
	recomp_events_send(1, 80000);
	recomp_events_send(1, 60033);
	recomp_events_send(1, 61000);
	recomp_events_frame(20);
	receive_lines(" ", 2);
#ifndef __ANDROID__
	disconnect();
	listen_here();
#endif
	recomp_events_send(_recomp_casual, 0);
	recomp_events_send(10, 0);
	recomp_events_frame(30);
#ifndef __ANDROID__
	assert(!channel.connected);
	recomp_events_frame(2029);
	assert(!channel.connected);
	recomp_events_frame(2030);
#endif
#ifdef __ANDROID__
	receive_lines("", 2);
#else
	receive_lines("", 3);
#endif
	disconnect();
#ifdef __ANDROID__
	{
		struct pollfd closed = { channel.socket, POLLIN, 0 };

		assert(poll(&closed, 1, 2000) == 1);
		assert(recomp_events_frame(2100) == _recomp_off);
	}
#else
	while (channel.state == _recomp_active)
		recomp_events_send(_recomp_save_loaded, 0);
	assert(!channel.count && channel.state == _recomp_failed);
#endif
	recomp_events_stop();
	return 0;
}
