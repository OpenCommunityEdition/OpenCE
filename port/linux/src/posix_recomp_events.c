/*
POSIX_RECOMP_EVENTS.C

OpenCE's event channel to RecompLauncher (Recomp Achievements, SPEC.md
version 1). Only the game thread uses it, between simulation updates.
*/

#ifndef HALO_WEB

#include "recomp_events.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <netinet/in.h>
#include <poll.h>

int host_recomp_session(char *session, int size);
#else
#include <sys/un.h>
#endif
#endif

enum { MAXIMUM_EVENTS = 64 };

struct recomp_event
{
	int award;
	int milliseconds;
	unsigned long long frame;
};

static struct
{
	int state;
	char session[256];
#ifdef _WIN32
	HANDLE pipe;
#else
	int socket;
#endif
#ifdef __ANDROID__
	unsigned short port;
	int connecting;
#endif
	int connected;
	unsigned int last_try;
	int tried;
	unsigned long long frame;
	struct recomp_event events[MAXIMUM_EVENTS];
	int count;
	char line[512];
	int sent, length;
	int hello;
} channel;

/* ---------- local connections */

static int valid_session(void)
{
	const char *name = channel.session;

#ifdef _WIN32
	static const char prefix[] = "\\\\.\\pipe\\RecompLauncher-";

	if (strncmp(name, prefix, sizeof(prefix) - 1))
		return 0;
	name += sizeof(prefix) - 1;
	return *name && !name[strspn(name, "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-")];
#elif defined(__ANDROID__)
	unsigned int port = 0;

	if (strncmp(name, "tcp:", 4))
		return 0;
	name += 4;
	while (*name >= '0' && *name <= '9')
	{
		port = port * 10 + (*name++ - '0');
		if (port > 65535)
			return 0;
	}
	if (!port || *name++ != ':' || !*name)
		return 0;
	channel.port = port;
	for (; *name; name++)
		if (*name <= ' ' || *name > '~' || *name == ':')
			return 0;
	return 1;
#else
	return name[0] == '/' && name[1] && strlen(name) < sizeof(((struct sockaddr_un *)0)->sun_path) &&
		!strstr(name, "/../") && !strpbrk(name, "\r\n");
#endif
}

static int open_channel(void)
{
#ifdef _WIN32
	DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
	HANDLE pipe = CreateFileA(channel.session, GENERIC_READ | GENERIC_WRITE, 0, NULL,
		OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, NULL);

	if (pipe == INVALID_HANDLE_VALUE)
		return 0;
	if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL))
	{
		CloseHandle(pipe);
		return 0;
	}
	channel.pipe = pipe;
#else
	int descriptor;
#ifdef __ANDROID__
	struct sockaddr_in address;

	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	address.sin_port = htons(channel.port);
	descriptor = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
#else
	struct sockaddr_un address;

	memset(&address, 0, sizeof(address));
	address.sun_family = AF_UNIX;
	strcpy(address.sun_path, channel.session);
	descriptor = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
#endif
	if (descriptor < 0)
		return 0;
	if (connect(descriptor, (struct sockaddr *)&address, sizeof(address)) < 0)
	{
#ifdef __ANDROID__
		if (errno == EINPROGRESS)
			channel.connecting = 1;
		else
#endif
		{
			close(descriptor);
			return 0;
		}
	}
	channel.socket = descriptor;
#endif
	channel.connected = 1;
	return 1;
}

static void close_channel(void)
{
	if (!channel.connected)
		return;
#ifdef _WIN32
	CloseHandle(channel.pipe);
#else
	close(channel.socket);
#endif
	channel.connected = 0;
	/* (a partial line stays at the front of the queue, sent whole after hello) */
	channel.sent = channel.length = 0;
}

/* The launcher always draws the toasts. There are no incoming commands
for an events game with no memory reader, even in developer mode. Drain
a bounded number of bytes a frame regardless of framing or content. */
static int drain_channel(void)
{
	char bytes[4096];
#ifdef _WIN32
	DWORD count;

	if (ReadFile(channel.pipe, bytes, sizeof(bytes), &count, NULL))
		return 1;
	return GetLastError() == ERROR_NO_DATA;
#else
	int count = recv(channel.socket, bytes, sizeof(bytes), 0);

	return count > 0 || (count < 0 && (errno == EAGAIN || errno == EINTR));
#endif
}

static int write_channel(const char *bytes, int size)
{
#ifdef _WIN32
	DWORD count;

	return WriteFile(channel.pipe, bytes, size, &count, NULL) ? (int)count : -1;
#else
	int count = send(channel.socket, bytes, size, MSG_NOSIGNAL);

	return count < 0 && (errno == EAGAIN || errno == EINTR) ? 0 : count;
#endif
}

/* ---------- messages */

static int hello(void)
{
	char build[32];
	const char *version = HALO_BUILD_VERSION;
#ifdef __ANDROID__
	const char *key = strrchr(channel.session, ':') + 1;
#else
	const char *key = "";
#endif

	if (!version[0])
	{
		snprintf(build, sizeof(build), "build-%d", HALO_BUILD_NUMBER);
		version = build;
	}
	channel.hello = 1;
	return snprintf(channel.line, sizeof(channel.line),
		"%s%s{\"t\":\"hello\",\"sdk\":\"opence\",\"console\":\"xbox\","
		"\"memory\":false,\"game\":\"opence\",\"version\":\"%s\"}\n",
		key, key[0] ? "\n" : "", version);
}

static int event_line(const struct recomp_event *event)
{
	int award = event->award;
	char mission[24];
	const char *name;

	if (event->milliseconds > 0 && award >= 1 && award <= 10)
		return snprintf(channel.line, sizeof(channel.line),
			"{\"t\":\"lboard\",\"id\":%d,\"value\":%d,\"frame\":%llu}\n",
			award, event->milliseconds, event->frame);
	if (event->milliseconds)
		return -1;
	switch (award)
	{
	case _recomp_save_loaded:
		return snprintf(channel.line, sizeof(channel.line),
			"{\"t\":\"save_loaded\",\"frame\":%llu}\n", event->frame);
	case _recomp_casual:
		return snprintf(channel.line, sizeof(channel.line),
			"{\"t\":\"casual\",\"reason\":\"modified\"}\n");
	case _recomp_solo_heroic: name = "solo_heroic_plus"; break;
	case _recomp_pair_finish: name = "pair_finish"; break;
	case _recomp_pair_heroic: name = "pair_heroic_plus"; break;
	case _recomp_pair_mix: name = "pair_mix"; break;
	case _recomp_solo_recover: name = "solo_recover"; break;
	case _recomp_solo_both: name = "solo_both"; break;
	case _recomp_solo_hold: name = "solo_hold"; break;
	case _recomp_solo_clean: name = "solo_clean"; break;
	default:
		if (award >= _recomp_first_mission && award < _recomp_first_mission + 10)
			snprintf(mission, sizeof(mission), "mission_%02d", award);
		else if (award >= _recomp_first_legendary && award < _recomp_first_legendary + 10)
			snprintf(mission, sizeof(mission), "legendary_%02d", award - _recomp_first_legendary + 1);
		else
			return -1;
		name = mission;
	}
	return snprintf(channel.line, sizeof(channel.line),
		"{\"t\":\"event\",\"name\":\"%s\",\"frame\":%llu}\n", name, event->frame);
}

void recomp_events_stop(void)
{
	close_channel();
	memset(&channel, 0, sizeof(channel));
}

static int disable_channel(void)
{
	recomp_events_stop();
	channel.state = _recomp_failed;
	return channel.state;
}

static int start_channel(const char *name)
{
	recomp_events_stop();
	if (!name || !*name)
		return _recomp_off;
	if (strlen(name) >= sizeof(channel.session))
		return disable_channel();
	strcpy(channel.session, name);
	if (!valid_session())
		return disable_channel();
	channel.state = _recomp_active;
	return channel.state;
}

int recomp_events_start(void)
{
#ifdef __ANDROID__
	char session[sizeof(channel.session)];

	return start_channel(host_recomp_session(session, sizeof(session)) ? session : NULL);
#else
	return start_channel(getenv("RL_SESSION"));
#endif
}

void recomp_events_send(int award, int milliseconds)
{
	struct recomp_event *event;

	if (channel.state != _recomp_active)
		return;
	if (milliseconds && channel.count && (channel.count > 1 || !channel.length || channel.hello))
	{
		event = &channel.events[channel.count - 1];
		if (event->award == award && event->milliseconds)
		{
			if (milliseconds < event->milliseconds)
			{
				event->milliseconds = milliseconds;
				event->frame = channel.frame;
			}
			return;
		}
	}
	if (channel.count == MAXIMUM_EVENTS)
	{
		disable_channel();
		return;
	}
	event = &channel.events[channel.count++];
	event->award = award;
	event->milliseconds = milliseconds;
	event->frame = channel.frame;
}

int recomp_events_frame(unsigned int milliseconds)
{
	int lines;
#ifdef __ANDROID__
	char session[sizeof(channel.session)];
#endif

	if (channel.state != _recomp_active)
		return channel.state;
#ifdef __ANDROID__
	if (host_recomp_session(session, sizeof(session)))
		return start_channel(session) == _recomp_active ? _recomp_new_session : channel.state;
#endif
	channel.frame++;
	if (!channel.connected)
	{
		if (channel.tried && milliseconds - channel.last_try < 2000)
			return channel.state;
		channel.tried = 1;
		channel.last_try = milliseconds;
		if (!open_channel())
			return channel.state;
		channel.length = hello();
	}
#ifdef __ANDROID__
	if (channel.connecting)
	{
		struct pollfd ready = { channel.socket, POLLOUT, 0 };
		int result = poll(&ready, 1, 0);

		if (!result)
			return channel.state;
		if (result < 0 || ready.revents != POLLOUT)
			return disable_channel();
		channel.connecting = 0;
	}
#endif
	if (!drain_channel())
		goto disconnected;
	for (lines = 0; lines < 12 && (channel.length || channel.count); lines++)
	{
		int written;

		if (!channel.length)
			channel.length = event_line(&channel.events[0]);
		if (channel.length <= 0 || channel.length >= (int)sizeof(channel.line))
			return disable_channel();
		written = write_channel(channel.line + channel.sent, channel.length - channel.sent);
		if (written < 0)
			goto disconnected;
		channel.sent += written;
		if (channel.sent < channel.length)
			break;
		if (!channel.hello)
		{
			channel.count--;
			memmove(channel.events, channel.events + 1, channel.count * sizeof(channel.events[0]));
		}
		channel.hello = channel.sent = channel.length = 0;
	}
	return channel.state;

disconnected:
#ifdef __ANDROID__
	recomp_events_stop();
	return _recomp_off;
#else
	close_channel();
	channel.last_try = milliseconds;
	return channel.state;
#endif
}

#endif
