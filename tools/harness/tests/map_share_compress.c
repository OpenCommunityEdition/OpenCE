/*
MAP_SHARE_COMPRESS.C (test)

CE P2P map-sharing piece compression and bounded decompression
(port/linux/game/map_share.c): round-trip compressed slices, incompressible
raw fallback, unnegotiated compressed-frame rejection, zip-bomb rejection,
and corrupt/truncated/trailing-byte rejection.
*/

#include "harness.h"
#include "zlib_prefixed.h"
#include "config.inc"
#include <stdint.h>

#define MAP_SHARE_PATH_SIZE 256
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define P2P_PLAYER_KEY_HASH_SIZE 16
#define LEVEL_NAME_BYTES 64
#define MAXIMUM_FILES 4
#define MAXIMUM_SOURCES 32
#define REQUESTS_PER_CONNECTION 8
#define SERVING_PER_CONNECTION 8
#define OUTPUT_BYTES 32
#define MAXIMUM_CONNECTIONS 24
#define MAP_SHARE_MACHINES 128

#define csmemset memset
#define csmemcpy memcpy
#define csmemcmp memcmp
#define csmemmove memmove

/* structs extracted from map_share.c use host_machine/download/connection */
struct host_machine {
	byte unused;
};

#include "structs.inc"

static int fake_compress_enabled = 1;
static unsigned long fake_now = 1000;
static int closed_count;
static char closed_reason[128];
static int piece_had_count;

static int config_boolean(char const *name)
{
	return !strcmp(name, "network.map_share_compress") ? fake_compress_enabled : 1;
}

static unsigned long system_milliseconds(void)
{
	return fake_now;
}

static void p2p_blake2b_256(void const *data, unsigned long size, byte out[MAP_SHARE_HASH_BYTES])
{
	byte const *p = (byte const *)data;
	unsigned long i;
	uint32_t s = 0x9e3779b1u;

	memset(out, 0, MAP_SHARE_HASH_BYTES);
	for (i = 0; i < size; i++)
	{
		s = s * 1664525u + (uint32_t)p[i] + 1013904223u;
		out[i % MAP_SHARE_HASH_BYTES] ^= (byte)(s >> 24);
	}
}

static void connection_close(struct connection *connection, char const *reason)
{
	closed_count++;
	snprintf(closed_reason, sizeof(closed_reason), "%s", reason ? reason : "");
	connection->used = FALSE;
}

static void download_piece_had(short file_index, long piece, byte const *data)
{
	(void)file_index;
	(void)piece;
	(void)data;
	piece_had_count++;
}

#include "under_test.inc"

static void reset_world(byte *raw_piece, unsigned long raw_bytes)
{
	struct download *download = &map_share_globals.download;
	struct connection *conn = &map_share_globals.connections[0];
	struct download_file *df = &download->files[0];
	static byte piece_hash[MAP_SHARE_HASH_BYTES];
	static byte output[OUTPUT_BYTES];

	if (conn->request_count > 0 && conn->requests[0].buffer)
		free(conn->requests[0].buffer);
	if (conn->request_count > 0 && conn->requests[0].compressed_buffer)
		free(conn->requests[0].compressed_buffer);
	memset(&map_share_globals, 0, sizeof(map_share_globals));

	fake_compress_enabled = 1;
	fake_now = 1000;
	closed_count = 0;
	closed_reason[0] = 0;
	piece_had_count = 0;

	p2p_blake2b_256(raw_piece, raw_bytes, piece_hash);
	df->size = raw_bytes;
	df->piece_count = 1;
	df->piece_hashes = piece_hash;

	conn->output = output;
	conn->used = TRUE;
	conn->hello_heard = TRUE;
	conn->source = 0;
	conn->file_count = 1;
	conn->download_file[0] = 0;
	conn->request_count = 1;
	conn->requests[0].file = 0;
	conn->requests[0].piece = 0;
	conn->requests[0].buffer = malloc(raw_bytes);
}

static void hear_caps(struct connection *conn, unsigned long codecs)
{
	byte body[4];
	put_long(body, codecs);
	frame_capabilities(conn, body, 4);
}

static void negotiate_zlib(struct connection *conn)
{
	send_capabilities(conn);
	hear_caps(conn, MAP_SHARE_CODEC_ZLIB);
}

static long make_compressed_frame(byte *frame, short file_idx, long piece, unsigned long total,
	unsigned long offset, byte const *slice, unsigned long slice_bytes)
{
	frame[0] = (byte)file_idx;
	put_long(frame + 1, (unsigned long)piece);
	put_long(frame + 5, total);
	put_long(frame + 9, offset);
	memcpy(frame + 13, slice, slice_bytes);
	return (long)(13 + slice_bytes);
}

int main(int argc, char **argv)
{
	char const *which;
	byte *raw;
	unsigned long i;

	if (argc < 2)
		return 2;
	which = argv[1];

	if (!strcmp(which, "round-trip-compressed"))
	{
		unsigned long piece_bytes = 131072UL;
		byte *comp = NULL;
		unsigned long comp_size = 0;
		byte *frame;
		struct connection *conn = &map_share_globals.connections[0];
		unsigned long off = 0;

		raw = malloc(piece_bytes);
		CHECK(raw != NULL, "alloc raw");
		for (i = 0; i < piece_bytes; i++)
			raw[i] = (byte)((i / 11u) ^ (i & 0x1fu));
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		CHECK(conn->caps_heard && (conn->agreed_codecs & MAP_SHARE_CODEC_ZLIB), "caps negotiated");
		fake_compress_enabled = 0;

		CHECK(serving_compress_piece(raw, piece_bytes, &comp, &comp_size), "compress piece");
		CHECK(comp != NULL && comp_size > 0 && comp_size < piece_bytes / 2, "shrunk > 2x");

		frame = malloc(13 + MAP_SHARE_BLOCK_BYTES);
		CHECK(frame != NULL, "alloc frame");
		while (off < comp_size)
		{
			unsigned long slice = comp_size - off;
			long fsize;
			if (slice > MAP_SHARE_BLOCK_BYTES)
				slice = MAP_SHARE_BLOCK_BYTES;
			fsize = make_compressed_frame(frame, 0, 0, comp_size, off, comp + off, slice);
			frame_block_compressed(conn, frame, fsize);
			off += slice;
		}
		CHECK(!closed_count && conn->used, "connection stays open");
		CHECK(piece_had_count == 1 && !conn->request_count, "piece accepted");
		CHECK(conn->bytes_in == comp_size, "wire byte count matches compressed size");
		free(frame);
		free(comp);
		free(raw);
		return 0;
	}

	if (!strcmp(which, "incompressible-fallback"))
	{
		unsigned long piece_bytes = 65536UL;
		byte *comp = NULL;
		unsigned long comp_size = 0;
		uint32_t x = 0x2468ace0u;

		raw = malloc(piece_bytes);
		CHECK(raw != NULL, "alloc raw");
		for (i = 0; i < piece_bytes; i++)
		{
			x = x * 1664525u + 1013904223u;
			raw[i] = (byte)(x >> 24);
		}
		CHECK(!serving_compress_piece(raw, piece_bytes, &comp, &comp_size), "random falls back raw");
		CHECK(comp == NULL, "no buffer retained on fallback");
		free(raw);
		return 0;
	}

	if (!strcmp(which, "unnegotiated-rejected"))
	{
		unsigned long piece_bytes = 65536UL;
		byte *comp = NULL;
		unsigned long comp_size = 0;
		byte *frame;
		struct connection *conn = &map_share_globals.connections[0];
		long fsize;

		raw = calloc(piece_bytes, 1);
		CHECK(raw != NULL, "alloc raw");
		CHECK(serving_compress_piece(raw, piece_bytes, &comp, &comp_size), "compress raw");
		frame = malloc(13 + comp_size);
		CHECK(frame != NULL, "alloc frame");
		fsize = make_compressed_frame(frame, 0, 0, comp_size, 0, comp, comp_size);

		/* Before capabilities exchanged */
		reset_world(raw, piece_bytes);
		frame_block_compressed(conn, frame, fsize);
		CHECK(closed_count == 1 && !conn->used, "rejected before capabilities");

		/* Enabling compression after our hello cannot change what we offered. */
		reset_world(raw, piece_bytes);
		fake_compress_enabled = 0;
		send_capabilities(conn);
		fake_compress_enabled = 1;
		hear_caps(conn, MAP_SHARE_CODEC_ZLIB);
		frame_block_compressed(conn, frame, fsize);
		CHECK(closed_count == 1 && !conn->used, "rejected when compression was never offered");

		free(frame);
		free(comp);
		free(raw);
		return 0;
	}

	if (!strcmp(which, "zip-bomb-rejected"))
	{
		unsigned long piece_bytes = 65536UL;
		byte *bomb_in = calloc(piece_bytes + 1UL, 1);
		byte *bomb_comp = NULL;
		unsigned long bomb_comp_size = 0;
		byte *frame;
		struct connection *conn = &map_share_globals.connections[0];
		long fsize;

		raw = calloc(piece_bytes, 1);
		CHECK(raw != NULL && bomb_in != NULL, "alloc bomb");
		CHECK(serving_compress_piece(bomb_in, piece_bytes + 1UL, &bomb_comp, &bomb_comp_size), "compress bomb");
		CHECK(bomb_comp_size < piece_bytes, "bomb smaller than piece");

		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		frame = malloc(13 + bomb_comp_size);
		CHECK(frame != NULL, "alloc frame");
		fsize = make_compressed_frame(frame, 0, 0, bomb_comp_size, 0, bomb_comp, bomb_comp_size);
		frame_block_compressed(conn, frame, fsize);
		CHECK(closed_count == 1 && !conn->used, "zip bomb closed connection");
		CHECK(map_share_globals.download.sources[0].banned, "zip bomb banned source");
		CHECK(!piece_had_count, "zip bomb did not write piece");

		free(frame);
		free(bomb_comp);
		free(bomb_in);
		free(raw);
		return 0;
	}

	if (!strcmp(which, "corrupt-and-trailing-rejected"))
	{
		unsigned long piece_bytes = 65536UL;
		byte *comp = NULL;
		unsigned long comp_size = 0;
		byte *frame;
		struct connection *conn = &map_share_globals.connections[0];
		long fsize;

		raw = calloc(piece_bytes, 1);
		CHECK(raw != NULL, "alloc raw");
		CHECK(serving_compress_piece(raw, piece_bytes, &comp, &comp_size), "compress raw");
		frame = malloc(13 + comp_size + 16);
		CHECK(frame != NULL, "alloc frame");

		/* 1. compressed_total >= piece_bytes must be rejected */
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		fsize = make_compressed_frame(frame, 0, 0, piece_bytes, 0, comp, comp_size);
		frame_block_compressed(conn, frame, fsize);
		CHECK(closed_count == 1 && !conn->used, "compressed_total >= piece_bytes rejected");

		/* 2. trailing byte after valid zlib stream */
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		memcpy(frame + 13, comp, comp_size);
		frame[13 + comp_size] = 0x55;
		frame[0] = 0;
		put_long(frame + 1, 0);
		put_long(frame + 5, comp_size + 1);
		put_long(frame + 9, 0);
		frame_block_compressed(conn, frame, (long)(13 + comp_size + 1));
		CHECK(closed_count == 1 && !conn->used && !piece_had_count, "trailing byte rejected");

		/* 3. truncated zlib stream claimed as full total */
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		fsize = make_compressed_frame(frame, 0, 0, comp_size - 2, 0, comp, comp_size - 2);
		frame_block_compressed(conn, frame, fsize);
		CHECK(closed_count == 1 && !conn->used && !piece_had_count, "truncated stream rejected");

		/* 4. mixing raw _frame_block after starting compressed piece */
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		fsize = make_compressed_frame(frame, 0, 0, comp_size, 0, comp, comp_size / 2);
		frame_block_compressed(conn, frame, fsize);
		CHECK(!closed_count, "first half accepted");
		{
			byte raw_frame[25];
			raw_frame[0] = 0;
			put_long(raw_frame + 1, 0);
			put_long(raw_frame + 5, comp_size / 2);
			memset(raw_frame + 9, 0, 16);
			frame_block(conn, raw_frame, sizeof(raw_frame));
			CHECK(closed_count == 1 && !conn->used, "mixed raw/compressed rejected");
		}

		free(frame);
		free(comp);
		free(raw);
		return 0;
	}

	if (!strcmp(which, "slot-reuse-after-compressed"))
	{
		unsigned long piece_bytes = 65536UL;
		byte *comp = NULL;
		unsigned long comp_size = 0;
		byte *frame;
		struct connection *conn = &map_share_globals.connections[0];
		long fsize;

		raw = calloc(piece_bytes, 1);
		CHECK(raw != NULL, "alloc raw");
		CHECK(serving_compress_piece(raw, piece_bytes, &comp, &comp_size), "compress raw");
		frame = malloc(13 + piece_bytes);
		CHECK(frame != NULL, "alloc frame");

		/* 1. Compressed piece completes -> raw _frame_block reusing slot 0 must succeed. */
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		fsize = make_compressed_frame(frame, 0, 0, comp_size, 0, comp, comp_size);
		frame_block_compressed(conn, frame, fsize);
		CHECK(piece_had_count == 1 && !conn->request_count, "compressed piece done");
		CHECK(!conn->requests[0].compressed && !conn->requests[0].compressed_buffer &&
			!conn->requests[0].compressed_size, "cleared request metadata on pop");
		conn->request_count = 1;
		memset(&conn->requests[0], 0, sizeof(conn->requests[0]));
		conn->requests[0].file = 0;
		conn->requests[0].piece = 0;
		conn->requests[0].buffer = malloc(piece_bytes);
		CHECK(conn->requests[0].buffer != NULL, "alloc raw request buffer");
		frame[0] = 0;
		put_long(frame + 1, 0);
		put_long(frame + 5, 0);
		memcpy(frame + 9, raw, piece_bytes);
		frame_block(conn, frame, (long)(9 + piece_bytes));
		CHECK(!closed_count && piece_had_count == 2 && !conn->request_count, "raw reuse after compressed ok");

		/* 2. Removing slot 0 must clear vacated tail slot so no duplicate compressed_buffer remains. */
		reset_world(raw, piece_bytes);
		conn->request_count = 2;
		conn->requests[1].file = 0;
		conn->requests[1].piece = 0;
		conn->requests[1].buffer = malloc(piece_bytes);
		conn->requests[1].compressed = TRUE;
		conn->requests[1].compressed_size = comp_size;
		conn->requests[1].compressed_buffer = malloc(comp_size);
		CHECK(conn->requests[1].buffer && conn->requests[1].compressed_buffer, "alloc slot 1");
		request_remove(conn, 0);
		CHECK(conn->request_count == 1 && conn->requests[0].compressed_buffer != NULL, "slot 1 shifted down");
		CHECK(!conn->requests[1].compressed && !conn->requests[1].compressed_buffer &&
			!conn->requests[1].compressed_size, "vacated tail slot zeroed");
		request_remove(conn, 0);

		/* 3. Empty 13-byte _frame_block_compressed (bytes == 0) closes connection instead of silent return. */
		reset_world(raw, piece_bytes);
		negotiate_zlib(conn);
		fsize = make_compressed_frame(frame, 0, 0, comp_size, 0, comp, 0);
		frame_block_compressed(conn, frame, fsize);
		CHECK(closed_count == 1 && !conn->used, "empty compressed block closed connection");

		free(frame);
		free(comp);
		free(raw);
		return 0;
	}

	return 2;
}
