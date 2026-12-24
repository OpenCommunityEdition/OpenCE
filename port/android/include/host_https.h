/*
HOST_HTTPS.H

The Android guest and host share this declaration. The import stub jumps
straight to the host, so keep all eight arguments in registers. The two
calling conventions lay out further arguments differently on the stack.
*/

#ifndef HOST_HTTPS_H
#define HOST_HTTPS_H

/* one GET with optional request headers, returning the status, response
headers and up to body_capacity bytes, or zero on transport failure */
int host_https_get(const char *url, int *status, char *headers, int headers_size, char *body, int body_capacity,
	int *body_size, const char *request_headers);

#endif
