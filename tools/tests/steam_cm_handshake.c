/* The Steam connection's plaintext handshake (port/android/host/steam_cm.c), for tools/test_steam_client.py: a server
 * played over a socket pair. What such a server says before the channel is encrypted must never be read as a message of
 * the encrypted session, on that connection or on the next one. Nothing here reaches Steam. */
#include "../../port/android/host/steam_cm.c"
#include "../../port/linux/src/update.h"

#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>

void host_logf(int priority, const char *format, ...) { (void)priority; (void)format; }
void platform_log(const char *format, ...) { (void)format; }
int update_https_request(const char *method, const char *url, const char *headers, const void *body,
	unsigned long body_size, unsigned long maximum, struct update_response *response, char *error, int error_size)
{
	(void)method; (void)url; (void)headers; (void)body; (void)body_size; (void)maximum; (void)response;
	snprintf(error, (size_t)error_size, "offline");
	return 0;
}
int posix_socket(int family, int type, int protocol) { (void)family; (void)type; (void)protocol; return -1; }
int posix_socket_close(int s) { return close(s); }
int posix_socket_connect(int s, const void *address, int length) { (void)s; (void)address; (void)length; return -1; }
int posix_socket_send(int s, const void *buffer, int length, int flags)
{
	(void)flags;
	return (int)send(s, buffer, (size_t)length, MSG_NOSIGNAL);
}
int posix_socket_recv(int s, void *buffer, int length, int flags)
{
	(void)flags;
	return (int)recv(s, buffer, (size_t)length, 0);
}
int posix_socket_set_nonblocking(int s, int on) { (void)s; (void)on; return 0; }
int posix_socket_set_nodelay(int s) { (void)s; return 0; }
int posix_socket_getsockopt(int s, int level, int name, void *value, int *length)
{
	(void)s; (void)level; (void)name; (void)value; (void)length;
	return -1;
}
int posix_socket_last_error(void) { return 0; }
int posix_socket_select(int *read, int *read_count, int *write, int *write_count, int *error, int *error_count,
	posix_long seconds, posix_long microseconds, int infinite)
{
	struct pollfd entry = { write ? write[0] : read[0], (short)(write ? POLLOUT : POLLIN), 0 };

	(void)read_count; (void)write_count; (void)error; (void)error_count; (void)infinite;
	return poll(&entry, 1, (int)(seconds * 1000 + microseconds / 1000));
}
posix_ulong posix_resolve_ipv4(const char *host) { (void)host; return 0; }
void posix_random_bytes(void *buffer, posix_ulong size)
{
	if (getrandom(buffer, size, 0) != (ssize_t)size)
		abort();
}

static int failed;

static void check(int ok, char const *what)
{
	if (!ok)
	{
		fprintf(stderr, "FAILED: %s\n", what);
		failed = 1;
	}
}

static void packet(int s, unsigned char const *data, size_t size)
{
	unsigned char head[8] = { 0, 0, 0, 0, 'V', 'T', '0', '1' };

	write32(head, (uint32_t)size);
	if (send(s, head, sizeof(head), 0) != (ssize_t)sizeof(head) || send(s, data, size, 0) != (ssize_t)size)
		abort();
}

/* cm on a new connection whose server has already asked for the channel: the server's end */
static int connection(struct steam_cm *cm)
{
	int pair[2];
	unsigned char request[20 + 8 + 16];

	if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0)
		abort();
	cm->socket = pair[0];
	cm->connected = 1;
	cm->encrypted = 0;
	memset(request, 0, sizeof(request));
	write32(request, EMSG_CHANNEL_ENCRYPT_REQUEST);
	write32(request + 20, 1);
	write32(request + 24, 1);
	packet(pair[1], request, sizeof(request));
	return pair[1];
}

/* a Multi holding one logon answer */
static size_t forged_multi(unsigned char *out)
{
	/* (the inner message: EMsg with the protocol buffer bit, an empty header, eresult 5) */
	unsigned char inner[4 + 8 + 2];

	write32(inner, 10);
	write32(inner + 4, EMSG_CLIENT_LOGON_RESPONSE | PROTO_MASK);
	write32(inner + 8, 0);
	inner[12] = 0x08;
	inner[13] = 5;
	write32(out, EMSG_MULTI | PROTO_MASK);
	write32(out + 4, 0);
	out[8] = 0x12;
	out[9] = sizeof(inner);
	memcpy(out + 10, inner, sizeof(inner));
	return 10 + sizeof(inner);
}

static void result_packet(int s, uint32_t emsg, uint32_t result)
{
	unsigned char bytes[24];

	memset(bytes, 0, sizeof(bytes));
	write32(bytes, emsg);
	write32(bytes + 20, result);
	packet(s, bytes, sizeof(bytes));
}

int main(void)
{
	struct steam_cm *cm = calloc(1, sizeof(*cm));
	unsigned char multi[64], *copy;
	size_t size = forged_multi(multi);
	int server;

	cm->socket = -1;
	/* (the forged Multi is one the client would take, were it read as a message) */
	copy = malloc(size);
	memcpy(copy, multi, size);
	check(cm_parse(cm, copy, size, 0) == NULL && cm->queued && !cm->queued->next &&
		cm->queued->emsg == EMSG_CLIENT_LOGON_RESPONSE, "the forged Multi holds a logon answer");
	cm_drop_connection(cm);
	check(!cm->queued, "a dropped connection's messages are let go");

	server = connection(cm);
	packet(server, multi, size);
	check(!cm_handshake(cm) && !cm->encrypted, "a Multi in place of the channel's result is refused");
	check(!cm->queued, "a Multi before the channel is encrypted queues nothing");
	cm_drop_connection(cm);
	close(server);

	server = connection(cm);
	result_packet(server, EMSG_CHANNEL_ENCRYPT_RESULT | PROTO_MASK, STEAM_RESULT_OK);
	check(!cm_handshake(cm), "a result with the protocol buffer bit is refused");
	cm_drop_connection(cm);
	close(server);

	server = connection(cm);
	result_packet(server, EMSG_CHANNEL_ENCRYPT_RESULT, STEAM_RESULT_FAIL);
	check(!cm_handshake(cm), "a refused key is a failure");
	cm_drop_connection(cm);
	close(server);

	/* the next, good server: its session starts with nothing said before it, even were a message left waiting */
	server = connection(cm);
	copy = malloc(size);
	memcpy(copy, multi, size);
	check(cm_parse(cm, copy, size, 0) == NULL && cm->queued != NULL, "a message waits before the good server's channel");
	result_packet(server, EMSG_CHANNEL_ENCRYPT_RESULT, STEAM_RESULT_OK);
	check(cm_handshake(cm) && cm->encrypted, "a good server's channel is made");
	check(!cm->queued, "the encrypted session starts with no message waiting");
	steam_cm_close(cm);
	close(server);
	puts(failed ? "failed" : "handshake ok");
	return failed;
}
