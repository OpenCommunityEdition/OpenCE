/*
HOST_HTTPS.C

The master servers and Community Maps use the host's HTTPS client
(port/linux/src/posix_update.c). The guest has no TLS of its own.
*/

#include "host_https.h"
#include "../../linux/src/update.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int host_https_get(const char *url, int *status, char *headers, int headers_size, char *body, int body_capacity,
	int *body_size, const char *request_headers)
{
	struct update_response response;
	char error[256];

	*status = 0;
	*body_size = 0;
	if (!update_https_request("GET", url, request_headers, NULL, 0, (unsigned long)body_capacity,
		&response, error, sizeof(error)))
		return 0;
	*status = response.status;
	snprintf(headers, (size_t)headers_size, "%s", response.headers);
	if (response.body_size > (unsigned long)body_capacity)
		response.body_size = (unsigned long)body_capacity;
	memcpy(body, response.body, response.body_size);
	*body_size = (int)response.body_size;
	free(response.body);
	return 1;
}
