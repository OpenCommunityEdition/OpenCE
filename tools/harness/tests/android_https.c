/*
ANDROID_HTTPS.C (test)

The guest fetch and host bridge with only the HTTPS connection replaced.
*/

#include "harness.h"
#include "guest_host.h"
#include "update.h"
#include <ctype.h>

#include "transport.inc"

static const char *case_name;
static const char url[] = "https://example.invalid/maps/test";
static const char bytes[] = { 'a', 0, 'b', 'c' };
static int requests;

int update_https_request(const char *method, const char *address, const char *headers, const void *body,
	unsigned long body_size, unsigned long maximum, struct update_response *response, char *error, int error_size)
{
	CHECK(!strcmp(method, "GET") && !strcmp(address, url) && !body && !body_size, "wrong request");
	CHECK(maximum == sizeof(bytes), "wrong capacity");
	CASE("get")
		CHECK(!headers, "unexpected request headers");
	else
		CHECK(headers && !strcmp(headers, "Range: bytes=8-11\r\n"), "missing or wrong request headers");
	requests++;
	CASE("interrupt")
	{
		CHECK(error && error_size > 0, "no error buffer");
		snprintf(error, error_size, "connection interrupted");
		return 0;
	}
	response->status = headers ? 206 : 200;
	strcpy(response->headers, !strcmp(case_name, "wrong-range") ?
		"Content-Range: bytes 4-7/16\n" : "Content-Range: bytes 8-11/16\n");
	response->body = malloc(sizeof(bytes));
	memcpy(response->body, bytes, sizeof(bytes));
	response->body_size = sizeof(bytes);
	return 1;
}

int main(int argc, char **argv)
{
	char *data;
	unsigned long size = 0;
	int status;

	CHECK(argc == 2, "case");
	case_name = argv[1];
	CASE("get")
	{
		CHECK(platform_https_get(url, sizeof(bytes), 1, &status, &data, &size), "whole response failed");
		CHECK(size == sizeof(bytes) && status == 200 && !data[size], "wrong response size or terminator");
	}
	else
	{
		int received = platform_https_range(url, 8, sizeof(bytes), &data, &size);

		if (strcmp(case_name, "range"))
		{
			CHECK(requests == 1 && !received && !data && !size, "accepted a failed or mismatched range");
			return 0;
		}
		CHECK(received && size == 16, "wrong total size");
	}
	CHECK(requests == 1 && !memcmp(bytes, data, sizeof(bytes)), "lost binary data");
	free(data);
	return 0;
}
