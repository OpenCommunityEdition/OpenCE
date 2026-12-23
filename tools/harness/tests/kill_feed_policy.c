#include "harness.h"
#include "enums.inc"

/* the host's say over the kill feed (network.kill_feed:
port/linux/game/network_host_policy.c): told to each client at its ready and
to all when it changes; the message a client takes, checked whole; a client
of a host that has said nothing goes by its own setting */
typedef unsigned short word;
typedef word message_header;
#define GET_MESSAGE_TYPE(message) (((message) >> 2) & 3)
enum { _distributed_to_clients_reliably };
struct distributed_message_header { message_header header; byte type; byte count; long game_time; };
struct distributed_riding_latched { real damage_speed, teleport_step, moved_alone, air_grip; word look_carry, cabin_grace; };

static short connection = _game_connection_local;
static boolean unreliable, setting = TRUE;
static word wire[6];
static int broadcasts, ready;

int config_boolean(char const *name) { return !strcmp(name, "network.kill_feed") && setting; }
char const *config_string(char const *name) { return "stock"; }
unsigned long config_changes(void) { return 1; }
static boolean network_coop_active(void) { return FALSE; }
static short game_connection(void) { return connection; }
static boolean game_in_progress(void) { return TRUE; }
static boolean main_menu_is_active(void) { return FALSE; }
static boolean network_connection_last_read_was_unreliable(void) { return unreliable; }
static short vehicle_riding_map(void) { return NONE; }
static void vehicle_riding_map_received(short map) {}
static void vehicle_riding_latched_get(struct distributed_riding_latched *out) { memset(out, 0, sizeof(*out)); }
static void vehicle_riding_latched_received(struct distributed_riding_latched const *in) {}
static void vehicle_riding_latched_forget(void) {}

static void distributed_send(void *data, byte type, int count, word size, int destination)
{
	struct distributed_message_header header = { 2 << 2, type, (byte)count, 0 };

	if (type != _distributed_message_kill_feed)
		return;
	CHECK(size == sizeof(wire), "a message of %d bytes", size);
	memcpy(wire, data, size);
	memcpy(wire, &header, sizeof(header));
	if (destination == _distributed_to_clients_reliably)
		broadcasts++;
}
static void distributed_send_to_machine_reliably(long machine_index, void *data, byte type, int count, word size)
{
	if (type == _distributed_message_kill_feed && machine_index == 7)
		ready++;
	distributed_send(data, type, count, size, NONE);
}

#include "under_test.inc"

static struct host_policy_word_message message_of(word value)
{
	struct host_policy_word_message message;

	memset(&message, 0, sizeof(message));
	message.header.header = 2 << 2;
	message.header.type = _distributed_message_kill_feed;
	message.header.count = 1;
	message.value = value;
	return message;
}

static void take(long machine_index, struct host_policy_word_message message, word size)
{
	network_host_policy_handle_message(machine_index, (word const *)&message, size);
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];

	CASE("offline")
	{
		/* a game of this machine alone: the player's own */
		setting = FALSE;
		CHECK(network_kill_feed_allowed(), "the host's setting read offline");
	}
	CASE("host")
	{
		connection = _game_connection_network_server;
		network_host_policy_reset();
		network_host_policy_update();
		network_host_policy_update();
		CHECK(network_kill_feed_allowed() && broadcasts == 1, "%d messages at first", broadcasts);
		setting = FALSE;
		network_host_policy_update();
		network_host_policy_update();
		CHECK(!network_kill_feed_allowed(), "the host's own players still have it");
		CHECK(broadcasts == 2, "%d messages after a change", broadcasts);
		network_host_policy_send(7);
		CHECK(ready == 1, "a client joining not told");
	}
	CASE("client")
	{
		connection = _game_connection_network_client;
		network_host_policy_reset();
		setting = FALSE;
		CHECK(network_kill_feed_allowed(), "no word from the host: the player's own setting");
		/* the host's own message, each way */
		connection = _game_connection_network_server;
		network_host_policy_send(7);
		connection = _game_connection_network_client;
		CHECK(network_host_policy_handles_message(wire, sizeof(wire)), "the message not known");
		network_host_policy_handle_message(NONE, wire, sizeof(wire));
		CHECK(!network_kill_feed_allowed(), "the host's off not taken");
		setting = TRUE;
		connection = _game_connection_network_server;
		network_host_policy_send(7);
		connection = _game_connection_network_client;
		network_host_policy_handle_message(NONE, wire, sizeof(wire));
		CHECK(network_kill_feed_allowed(), "the host's on not taken");
	}
	CASE("client-untrusted")
	{
		struct host_policy_word_message message = message_of(0);

		connection = _game_connection_network_client;
		network_host_policy_reset();
		take(3, message, sizeof(message));
		CHECK(network_kill_feed_allowed(), "taken from another machine");
		unreliable = TRUE;
		take(NONE, message, sizeof(message));
		unreliable = FALSE;
		CHECK(network_kill_feed_allowed(), "taken from an unreliable read");
		take(NONE, message, sizeof(message) - 2);
		CHECK(network_kill_feed_allowed(), "a short message taken");
		message.reserved = 1;
		take(NONE, message, sizeof(message));
		CHECK(network_kill_feed_allowed(), "reserved bytes set, and taken");
		message = message_of(0);
		take(NONE, message, sizeof(message));
		CHECK(!network_kill_feed_allowed(), "a good message refused");
		take(NONE, message_of(2), sizeof(message));
		CHECK(!network_kill_feed_allowed(), "a value past 1 taken");
	}
	CASE("next-session")
	{
		connection = _game_connection_network_client;
		take(NONE, message_of(0), sizeof(struct host_policy_word_message));
		CHECK(!network_kill_feed_allowed(), "a good message refused");
		network_host_policy_reset();
		CHECK(network_kill_feed_allowed(), "the last host's word kept");
	}

	return 0;
}
