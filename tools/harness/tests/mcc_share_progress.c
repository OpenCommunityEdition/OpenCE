/*
MCC_SHARE_PROGRESS.C (test)

How far a joiner's MCC package download has got, as the host tells a
dedicated server's events (port/linux/game/mcc_share_session.c's
host_progress, and mcc_share.c's mcc_share_host_progress): the package's
bytes sent or already held, in file order, said when the first go and at
each tenth passed, compressed or not; the whole said once, on the joiner's
successful DONE, as "downloaded", and nothing on one given up.
test_mcc_share_progress.py takes the code (types.inc, under_test.inc).
*/

#include "harness.h"
#include <stdint.h>

struct mcc_share_stage;
struct mcc_share_direct_io;

#include "types.inc"

#define MACHINE 5
#define LEVEL "mcc_maps\\2906110850\\aerowalk"
#define SESSION 0x1234u
#define NOW 1000u
#define PIECE 500u
#define EVENTS 32

/* (only what the host's serving reads) */
struct mcc_share
{
	struct mcc_share_env env;
	struct mcc_share_host_transfer transfers[MCC_SHARE_HOST_TRANSFERS];
	int32_t budget;
	uint32_t manifest_at[MCC_SHARE_HOST_MACHINES];
	uint8_t manifest_seen[MCC_SHARE_HOST_MACHINES];
};

static struct
{
	int count;
	long machine[EVENTS];
	char level[EVENTS][MCC_SHARE_LEVEL_SIZE];
	uint64_t done[EVENTS], total[EVENTS];
	int finished;
	/* the dedicated server's events (mcc_share_host_progress) */
	char state[EVENTS][16];
	unsigned long event_done[EVENTS], event_total[EVENTS];
	int events;
} said;

static FILE *source;

static uint32_t env_now(void *user)
{
	return NOW;
}

static void env_host_progress(void *user, long machine, char const *level, uint64_t done, uint64_t total)
{
	CHECK(said.count < EVENTS, "too many said");
	said.machine[said.count] = machine;
	snprintf(said.level[said.count], MCC_SHARE_LEVEL_SIZE, "%s", level);
	said.done[said.count] = done;
	said.total[said.count] = total;
	said.count++;
}

static void env_host_finished(void *user, long machine)
{
	said.finished++;
}

static void server_event_map_share(long machine_index, char const *map, char const *state, unsigned long done,
	unsigned long total)
{
	CHECK(said.events < EVENTS, "too many events");
	snprintf(said.state[said.events], sizeof(said.state[0]), "%s", state);
	said.event_done[said.events] = done;
	said.event_total[said.events] = total;
	said.events++;
}

/* (the bytes themselves do not matter here: any that read) */
static FILE *fake_stream(void)
{
	rewind(source);
	return source;
}

/* (every response goes) */
static int host_reply(struct mcc_share *share, long machine, uint8_t op, enum mcc_share_result result,
	char const *level, uint32_t session, uint8_t file, uint8_t count, uint32_t offset, uint32_t length,
	char const *credit, void const *body, unsigned body_bytes)
{
	return 1;
}

#define host_serve_stream(share, transfer, index, offset) fake_stream()
#define share_compress_block(in, raw_len, out, out_cap) 0u
#define host_request_manifest(share, machine, request) ((void)0)
#define host_request_chunk(share, machine, request, compressed) ((void)0)
#define host_request_caps(share, machine, request) ((void)0)

#include "under_test.inc"

static struct mcc_share share;

/* a package offered to the joiner: its files' sizes and kinds */
static struct mcc_share_host_transfer *offered(int count, uint32_t const *sizes, uint8_t const *kinds)
{
	struct mcc_share_host_transfer *transfer = &share.transfers[0];
	int index;

	memset(&share, 0, sizeof(share));
	share.env.now = env_now;
	share.env.host_progress = env_host_progress;
	share.env.host_finished = env_host_finished;
	share.budget = 0x7FFFFFFF;
	transfer->used = 1;
	transfer->machine = MACHINE;
	transfer->session = SESSION;
	transfer->offer_complete = 1;
	transfer->heard_at = transfer->advanced_at = transfer->offered_at = NOW;
	transfer->serve_file = -1;
	transfer->peer_codecs = MCC_SHARE_CODEC_ZLIB;
	snprintf(transfer->level, sizeof(transfer->level), "%s", LEVEL);
	transfer->package.count = count;
	for (index = 0; index < count; index++)
	{
		transfer->files[index].size = sizes[index];
		transfer->files[index].kind = kinds[index];
	}
	return transfer;
}

/* a file's pieces asked for, as host_request_chunk queues them */
static void asked(struct mcc_share_host_transfer *transfer, int file, int compressed)
{
	uint32_t offset;

	for (offset = 0; offset < transfer->files[file].size; offset += PIECE)
	{
		CHECK(transfer->queued < (int)(sizeof(transfer->queue) / sizeof(transfer->queue[0])), "queue full");
		transfer->queue[transfer->queued].file = (uint8_t)file;
		transfer->queue[transfer->queued].compressed = (uint8_t)compressed;
		transfer->queue[transfer->queued].offset = offset;
		transfer->queue[transfer->queued].length = PIECE;
		transfer->queued++;
	}
	transfer->request_file = file + 1;
	transfer->request_offset = 0;
}

static void request(uint8_t op, uint8_t file, uint8_t flags)
{
	struct mcc_share_request message;

	memset(&message, 0, sizeof(message));
	message.op = op;
	message.file = file;
	message.flags = flags;
	message.session = SESSION;
	snprintf(message.level, sizeof(message.level), "%s", LEVEL);
	mcc_share_host_request(&share, MACHINE, &message, sizeof(message));
}

/* sent at the first piece, then at each tenth passed, never the whole */
static void check_tenths(void)
{
	static uint64_t const expected[] = { 500, 1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000 };
	int index;

	CHECK(said.count == (int)(sizeof(expected) / sizeof(expected[0])), "%d said, not 10", said.count);
	for (index = 0; index < said.count; index++)
	{
		CHECK(said.done[index] == expected[index], "said %d: %llu, not %llu", index,
			(unsigned long long)said.done[index], (unsigned long long)expected[index]);
		CHECK(said.total[index] == 10000, "said %d: of %llu", index, (unsigned long long)said.total[index]);
		CHECK(said.machine[index] == MACHINE && !strcmp(said.level[index], LEVEL), "said %d: whose", index);
	}
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	static uint32_t const sizes[] = { 1000, 3000, 6000 };
	static uint8_t const kinds[] = { MCC_SHARE_FILE_MAP, MCC_SHARE_FILE_BITMAPS, MCC_SHARE_FILE_SOUNDS };

	source = fopen(__FILE__, "rb");
	CHECK(source != NULL, "the test's own source would not open");
	CASE("tenths")
	{
		struct mcc_share_host_transfer *transfer = offered(3, sizes, kinds);

		asked(transfer, 0, 0);
		asked(transfer, 1, 0);
		asked(transfer, 2, 0);
		host_serve(&share, transfer);
		CHECK(!transfer->queued, "every piece sent");
		check_tenths();
		return 0;
	}
	CASE("compressed")
	{
		struct mcc_share_host_transfer *transfer = offered(3, sizes, kinds);

		asked(transfer, 0, 1);
		asked(transfer, 1, 1);
		asked(transfer, 2, 1);
		host_serve(&share, transfer);
		CHECK(!transfer->queued && !transfer->z_active, "every block sent");
		check_tenths();
		return 0;
	}
	CASE("held-resources")
	{
		struct mcc_share_host_transfer *transfer = offered(3, sizes, kinds);

		asked(transfer, 0, 0);
		host_serve(&share, transfer);
		CHECK(said.count == 2 && said.done[1] == 1000, "the map's pieces: %d said", said.count);
		request(MCC_SHARE_OP_HAVE, 1, 0);
		CHECK(said.count == 3 && said.done[2] == 4000, "bitmaps held: %d said", said.count);
		request(MCC_SHARE_OP_HAVE, 2, 0);
		CHECK(said.count == 3, "sounds held: the whole is not said before DONE (%d said)", said.count);
		return 0;
	}
	CASE("done")
	{
		struct mcc_share_host_transfer *transfer = offered(3, sizes, kinds);

		asked(transfer, 0, 0);
		asked(transfer, 1, 0);
		asked(transfer, 2, 0);
		host_serve(&share, transfer);
		said.count = 0;
		request(MCC_SHARE_OP_DONE, 0, 1);
		CHECK(said.finished == 1 && !share.transfers[0].used, "the joiner's DONE taken");
		CHECK(said.count == 1 && said.done[0] == 10000 && said.total[0] == 10000, "the whole said once: %d said",
			said.count);
		return 0;
	}
	CASE("given-up")
	{
		struct mcc_share_host_transfer *transfer = offered(3, sizes, kinds);

		asked(transfer, 0, 0);
		host_serve(&share, transfer);
		said.count = 0;
		request(MCC_SHARE_OP_DONE, 0, 0);
		CHECK(!share.transfers[0].used, "the joiner's DONE taken");
		CHECK(!said.count, "a download given up is not said as whole (%d said)", said.count);
		return 0;
	}
	CASE("events")
	{
		mcc_share_host_progress(NULL, MACHINE, LEVEL, 4000, 10000);
		mcc_share_host_progress(NULL, MACHINE, LEVEL, 10000, 10000);
		CHECK(said.events == 2, "%d events", said.events);
		CHECK(!strcmp(said.state[0], "downloading") && said.event_done[0] == 4000 && said.event_total[0] == 10000,
			"going on: %s %lu/%lu", said.state[0], said.event_done[0], said.event_total[0]);
		CHECK(!strcmp(said.state[1], "downloaded") && said.event_done[1] == 10000 && said.event_total[1] == 10000,
			"the whole: %s %lu/%lu", said.state[1], said.event_done[1], said.event_total[1]);
		return 0;
	}
	fprintf(stderr, "no case %s\n", case_name);
	return 2;
}
