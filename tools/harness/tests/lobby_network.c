/*
LOBBY_NETWORK.C (test)

Real network_lobby.c and network_map_vote.c against a fake host with two
connections. Only the first machine requested lobby status.
*/

#include "harness.h"
#include "../../../port/linux/include/halo_port_limits.h"

typedef unsigned short word, message_header;
#include "../../../port/linux/game/network_map_vote.h"
#define PIN(n, a, b) ((n) < (a) ? (a) : (n) > (b) ? (b) : (n))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define csmemset memset
#define csmemcpy memcpy
#define csmemcmp memcmp
#define game_in_progress() FALSE
#define game_time_get() 0
#define build_message_header(h, size, type, flags) (*(h) = (size))
#define network_game_client_get_local_machine_index() 0
#define network_game_server_supports(i, f) ((i) == 1 && (f) == HALO_PORT_JOIN_LOBBY)
#define network_game_client_lobby_status_enabled() enabled
#define global_network_game_server_get() host
#define config_string(k) "per_player"
#define config_integer(k) 25

static boolean host = TRUE, enabled = TRUE, connected = TRUE;
static unsigned long now = 100;
static unsigned long system_milliseconds(void) { return now; }
static word down[768], legacy[256], up[256], up_size, down_size, legacy_size;
static short sends, replies;
static boolean first_gone;

static short network_distributed_server_machines(long *machines, short capacity)
{
	if (first_gone)
	{
		machines[0] = 2;
		return 1;
	}
	machines[0] = 1;
	machines[1] = 2;
	return 2;
}

static boolean network_distributed_server_send_to_machine_reliably(long machine, void *data, word size)
{
	CHECK(size <= sizeof(down), "status too large");
	if (machine == 2)
	{
		CHECK(size <= sizeof(legacy), "extended status sent to an older client");
		legacy_size = size;
		memcpy(legacy, data, size);
	}
	sends++;
	if (machine == 1)
	{
		down_size = size;
		memcpy(down, data, size);
	}
	return TRUE;
}

static boolean network_distributed_client_send_reliably(void *data, word size)
{
	CHECK(size <= sizeof(up), "reply too large");
	replies++;
	up_size = size;
	memcpy(up, data, size);
	return connected;
}

#include "under_test.inc"

static char const *const maps[8] =
{
	"first", "second", "custom_maps\\first", "mcc_maps\\1234567890\\first",
	"mcc_maps\\1234567890\\a_long_scenario_name", "sixth"
};
static char const games[8][NETWORK_MAP_VOTE_GAMETYPE_SIZE] = { "slayer", "ctf" };

static void start(short count)
{
	host = TRUE;
	network_map_vote_begin(maps, games, count, 20);
	host = FALSE;
	network_map_vote_handle_message(NONE, down, down_size, TRUE);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	struct network_map_vote_status status;
	short count, percent, multiplier;

	CASE("choices")
	{
		for (count = 2; count <= 8; count++)
		{
			start(count);
			CHECK(network_map_vote_status_get(&status) && status.count == MIN(6, count), "count %d", count);
			CHECK(status.chosen == NONE && status.winner == NONE, "premature result");
			CHECK(!strcmp(status.map_names[0], "first") && !strcmp(status.gametypes[1], "ctf"), "wrong order");
			CHECK(!network_map_vote_choose(status.count), "voted outside the ballot");
		}
	}
	CASE("pictures")
	{
		start(6);
		CHECK(network_map_vote_status_get(&status) && status.has_level_names && !strcmp(status.map_names[2], maps[2]) &&
			!strcmp(status.map_names[3], maps[3]) && !strcmp(status.map_names[4], maps[4]), "lost the map catalogue");
		CHECK(legacy_size == sizeof(struct distributed_message_header) + 488, "legacy ballot size");
		network_map_vote_reset();
		network_map_vote_handle_message(NONE, down, down_size - 1, TRUE);
		CHECK(!network_map_vote_status_get(&status), "partial map paths");
		enabled = FALSE;
		network_map_vote_handle_message(NONE, down, down_size, TRUE);
		CHECK(!network_map_vote_status_get(&status), "unnegotiated map paths");
		network_map_vote_handle_message(NONE, legacy, legacy_size, TRUE);
		CHECK(network_map_vote_status_get(&status) && !status.has_level_names && !strcmp(status.map_names[2], "first") &&
			!strcmp(status.map_names[3], "first"), "legacy names changed or a stale catalogue survived");
	}
	CASE("revote")
	{
		start(6);
		connected = FALSE;
		CHECK(!network_map_vote_choose(5) && network_map_vote_status_get(&status) && status.chosen == NONE, "failed send");
		connected = TRUE;
		CHECK(network_map_vote_choose(5), "cannot choose sixth");
		network_map_vote_handle_message(1, up, up_size, TRUE);
		CHECK(network_map_vote_host_update() == NONE && network_map_vote_votes(5) == 1, "first vote");
		CHECK(network_map_vote_choose(1), "cannot change vote");
		network_map_vote_handle_message(1, up, up_size, TRUE);
		CHECK(network_map_vote_host_update() == NONE && network_map_vote_votes(5) == 1, "rate limit");
		now += 300;
		network_map_vote_handle_message(1, up, up_size, TRUE);
		network_map_vote_handle_message(2, up, up_size, FALSE);
		CHECK(network_map_vote_host_update() == NONE && network_map_vote_votes(5) == 0, "unreliable vote");
		network_map_vote_handle_message(2, up, up_size, TRUE);
		CHECK(network_map_vote_host_update() == 1 && network_map_vote_votes(1) == 2, "winner");
		network_map_vote_handle_message(NONE, down, down_size, TRUE);
		CHECK(network_map_vote_status_get(&status) && status.winner == 1 && !network_map_vote_choose(2), "closed");
	}
	CASE("replacement")
	{
		start(6);
		CHECK(network_map_vote_choose(5), "sixth choice");
		network_map_vote_handle_message(1, up, up_size, TRUE);
		CHECK(network_map_vote_host_update() == NONE && network_map_vote_votes(5) == 1, "original vote");
		network_map_vote_handle_message(NONE, down, down_size, TRUE);
		CHECK(network_map_vote_status_get(&status) && status.chosen == 5, "lost the sender's choice");
		enabled = FALSE;
		network_map_vote_handle_message(NONE, legacy, legacy_size, TRUE);
		CHECK(network_map_vote_status_get(&status) && status.chosen == NONE, "another client's choice");
		first_gone = TRUE;
		CHECK(network_map_vote_host_update() == NONE && !network_map_vote_votes(5), "departed vote");
		first_gone = FALSE;
		CHECK(network_map_vote_choose(0), "replacement's vote");
		network_map_vote_handle_message(1, up, up_size, TRUE);
		CHECK(network_map_vote_host_update() == NONE && network_map_vote_votes(0) == 1, "inherited rate limit");
	}
	CASE("deadline")
	{
		start(3);
		CHECK(network_map_vote_choose(1), "no vote");
		now += 20000;
		network_map_vote_handle_message(1, up, up_size, TRUE);
		CHECK(network_map_vote_host_update() != NONE && network_map_vote_votes(1) == 0, "counted late vote");
	}
	CASE("legacy")
	{
		unsigned long session;
		struct distributed_map_vote_status ballot;

		start(4);
		CHECK(network_map_vote_status_get(&status), "no vote");
		session = status.session;
		network_map_vote_reset();
		CHECK(!network_map_vote_status_get(&status), "stale vote");
		network_map_vote_handle_message(NONE, down, down_size, TRUE);
		CHECK(network_map_vote_status_get(&status) && session != status.session, "same round after rejoin");
		memcpy(&ballot, (byte *)down + sizeof(struct distributed_message_header), sizeof(ballot));
		ballot.count = 8;
		memcpy((byte *)down + sizeof(struct distributed_message_header), &ballot, sizeof(ballot));
		network_map_vote_handle_message(NONE, down, down_size, TRUE);
		CHECK(!network_map_vote_status_get(&status) && !network_map_vote_choose(1), "oversized extended ballot");
		enabled = FALSE;
		CHECK(!network_map_vote_status_get(&status), "oversized ballot survived leaving pregame");
		enabled = TRUE;
		ballot.count = 4;
		ballot.flags = FLAG(_map_vote_over_bit);
		ballot.winner = 4;
		memcpy((byte *)down + sizeof(struct distributed_message_header), &ballot, sizeof(ballot));
		network_map_vote_handle_message(NONE, down, down_size, TRUE);
		CHECK(!network_map_vote_status_get(&status) && !network_map_vote_choose(1), "reopened a closed ballot");
	}
	CASE("older-host")
	{
		struct distributed_map_vote_status ballot;
		struct distributed_map_vote_choice choice;
		byte *payload = (byte *)legacy + sizeof(struct distributed_message_header);

		start(6);
		memcpy(&ballot, payload, sizeof(ballot));
		for (count = 7; count <= 8; count++)
		{
			short last = count - 1;

			ballot.count = count;
			strcpy(ballot.choices[last].map_name, count == 7 ? "seventh" : "eighth");
			strcpy(ballot.choices[last].gametype, "ctf");
			ballot.choices[last].votes = 128;
			memcpy(payload, &ballot, sizeof(ballot));
			enabled = TRUE;
			network_map_vote_handle_message(NONE, legacy, legacy_size, TRUE);
			CHECK(!network_map_vote_status_get(&status), "oversized version 46 ballot");
			enabled = FALSE;
			network_map_vote_handle_message(NONE, legacy, legacy_size, TRUE);
			CHECK(network_map_vote_status_get(&status) && status.count == count, "missing older ballot");
			CHECK(!strcmp(status.map_names[last], ballot.choices[last].map_name) &&
				!strcmp(status.gametypes[last], "ctf") && status.votes[last] == 128, "missing final card");
			CHECK(network_map_vote_choose(last) && !network_map_vote_choose(count), "last choice");
			memcpy(&choice, (byte *)up + sizeof(struct distributed_message_header), sizeof(choice));
			CHECK(choice.choice == last && choice.round == ballot.round, "changed the host's choice index");
		}
		ballot.count = 9;
		memcpy(payload, &ballot, sizeof(ballot));
		network_map_vote_handle_message(NONE, legacy, legacy_size, TRUE);
		CHECK(!network_map_vote_status_get(&status), "more choices than packet slots");
	}
	CASE("latency")
	{
		struct distributed_lobby_reply_message reply = { 0 };

		network_lobby_host_update(FALSE);
		CHECK(sends == 1 && network_lobby_ping(0) == 0 && network_lobby_ping(1) == NONE, "legacy or unknown machine");
		CHECK(!lobby.status.percent && !lobby.status.multiplier, "sent co-op settings outside co-op");
		lobby_header(&reply.header, _distributed_message_lobby_reply, sizeof(reply));
		reply.sent_at = now;
		now += 38;
		network_lobby_handle_message(2, (word *)&reply, sizeof(reply));
		network_lobby_handle_message(1, (word *)&reply, sizeof(reply) - 1);
		CHECK(network_lobby_ping(1) == NONE && network_lobby_ping(2) == NONE, "unrequested or short reply");
		network_lobby_handle_message(1, (word *)&reply, sizeof(reply));
		now += 15;
		network_lobby_handle_message(1, (word *)&reply, sizeof(reply));
		CHECK(network_lobby_ping(1) == 38, "duplicate reply");
		network_lobby_host_update(FALSE);
		CHECK(sends == 1, "sent twice");
		now += 1000;
		network_lobby_host_update(FALSE);
		network_lobby_handle_message(1, (word *)&reply, sizeof(reply));
		CHECK(sends == 2 && network_lobby_ping(1) == 38, "old reply");
		now += 1000;
		network_lobby_host_update(FALSE);
		CHECK(network_lobby_ping(1) == NONE, "missed reply");
	}
	CASE("client")
	{
		struct distributed_lobby_status_message packet;

		network_lobby_host_update(TRUE);
		CHECK(down_size == sizeof(packet), "status size");
		memcpy(&packet, down, down_size);
		network_lobby_reset();
		host = FALSE;
		enabled = FALSE;
		network_lobby_handle_message(NONE, down, down_size);
		enabled = TRUE;
		network_lobby_handle_message(NONE, down, down_size - 1);
		packet.multiplier = 32;
		network_lobby_handle_message(NONE, (word *)&packet, sizeof(packet));
		CHECK(!replies && !network_lobby_enemies(&percent, &multiplier), "legacy, short or conflicting settings");
		network_lobby_handle_message(NONE, down, down_size);
		network_lobby_handle_message(NONE, down, down_size);
		CHECK(replies == 1 && network_lobby_enemies(&percent, &multiplier) && percent == 25 && !multiplier,
			"client setting or reply rate");
		packet.percent = 0;
		now += 1000;
		network_lobby_handle_message(NONE, (word *)&packet, sizeof(packet));
		CHECK(network_lobby_enemies(&percent, &multiplier) && !percent && multiplier == 32, "multiplier");
		now += 3001;
		CHECK(!network_lobby_enemies(&percent, &multiplier) && network_lobby_ping(0) == NONE, "stale status");
	}
	return 0;
}
