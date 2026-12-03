/*
SHA256.H

Streaming SHA-256 (FIPS 180-4) shared by internet play (p2p_crypto.c) and
MCC content identity and package sharing.
*/

#ifndef SHA256_H
#define SHA256_H

struct sha256
{
	unsigned int state[8];
	unsigned char block[64];
	unsigned long long length;
	int used;
};

void sha256_begin(struct sha256 *context);
void sha256_add(struct sha256 *context, const void *data, int size);
void sha256_end(struct sha256 *context, unsigned char digest[32]);

#endif
