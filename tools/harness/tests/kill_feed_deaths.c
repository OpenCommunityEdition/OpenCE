#include "harness.h"
#include "enums.inc"

/* how a client learns that an AI enemy killed a player
(port/linux/game/network_distributed.c): the host notes the killer, and sends
it with the killing blow and with the dead player's state; a client has it
from either */
#define MAXIMUM_TRACKED_PLAYERS 4
#define NO_PLAYER 0xFF
#define SET_FLAG(flags, bit, value) ((flags) = (byte)((value) ? (flags) | FLAG(bit) : (flags) & ~FLAG(bit)))
#define DATUM_INDEX_NEW(index, identifier) (index)

struct distributed_unit_state { byte flags; };
struct object_datum { struct { short type; } object; };
struct player_datum { short identifier; long unit_index; };
enum { _object_type_biped, _object_type_vehicle };

static short connection;
static struct object_datum objects[3] = { { { _object_type_biped } }, { { _object_type_vehicle } },
	{ { _object_type_biped } } };
static struct player_datum killer = { 0, 2 };
static boolean distributed_statistics_due;

static short game_connection(void) { return connection; }
static struct object_datum *object_try_and_get(long index) { return index >= 0 && index < 3 ? &objects[index] : NULL; }
static struct object_datum *object_get(long index) { return &objects[index]; }
static struct player_datum *distributed_player(short index) { return &killer; }
static void server_event_player_killed(long player, long object, long dead, boolean friendly) {}

#include "under_test.inc"

/* the host's death of player 1, then its state on a client's */
static struct distributed_death host_death(long player_index, long object_index)
{
	boolean friendly = FALSE;

	connection = _game_connection_network_server;
	network_distributed_player_killed(&player_index, &object_index, 1, &friendly);
	CHECK(distributed_statistics_due, "no statistics sent");
	CHECK(!network_distributed_player_killed_by_biped(1), "the host going by its word to clients");
	return distributed_deaths[1];
}
static void to_client(struct distributed_death death, boolean alive)
{
	struct distributed_unit_state state = { 0 };

	state_write(&state, &death);
	memset(distributed_deaths, 0, sizeof(distributed_deaths));
	connection = _game_connection_network_client;
	distributed_deaths[1].valid = !alive;
	distributed_deaths[1].killing_player_index = death.killing_player_index;
	state_read(&state, &distributed_deaths[1], alive);
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];
	long player_index = NONE, object_index = NONE;
	boolean friendly = FALSE;

	CASE("actor")
	{
		to_client(host_death(NONE, 0), FALSE);
		network_distributed_player_killed(&player_index, &object_index, 1, &friendly);
		CHECK(player_index == NONE && object_index == NONE, "a killer of the client's own");
		CHECK(network_distributed_player_killed_by_biped(1), "an actor's kill not told");
		CHECK(!network_distributed_player_killed_by_biped(2), "another player's death");
	}
	CASE("blow")
	{
		byte killing_player;
		boolean vehicle, biped;

		host_death(NONE, 0);
		CHECK(distributed_get_death(1, &killing_player, &friendly, &vehicle, &biped), "no death noted");
		CHECK(killing_player == NO_PLAYER && !vehicle && biped, "not an actor's");
		memset(distributed_deaths, 0, sizeof(distributed_deaths));
		connection = _game_connection_network_client;
		distributed_set_death(1, killing_player, friendly, vehicle, biped);
		CHECK(network_distributed_player_killed_by_biped(1), "the blow's word not taken");
	}
	CASE("blow-lost")
	{
		/* the fall that ends the wait for it names the dead's own unit */
		to_client(host_death(NONE, 0), FALSE);
		object_index = 2;
		network_distributed_player_killed(&player_index, &object_index, 1, &friendly);
		CHECK(network_distributed_player_killed_by_biped(1), "an actor's kill not told");
	}
	CASE("vehicle")
	{
		to_client(host_death(NONE, 1), FALSE);
		CHECK(!network_distributed_player_killed_by_biped(1), "a vehicle's kill an actor's");
		CHECK(distributed_deaths[1].killed_by_vehicle, "a vehicle's kill lost");
	}
	CASE("player")
	{
		host_death(2, 2);
		CHECK(!distributed_deaths[1].killed_by_biped, "a player's unit an actor");
	}
	CASE("alive")
	{
		struct distributed_unit_state state;

		connection = _game_connection_network_client;
		state.flags = FLAG(_distributed_unit_alive_bit) | FLAG(_distributed_unit_shield_depleted_bit);
		state_read(&state, &distributed_deaths[1], TRUE);
		CHECK(!distributed_deaths[1].killed_by_biped, "shields down taken for it");
	}
	CASE("next-life")
	{
		to_client(host_death(NONE, 0), FALSE);
		to_client(host_death(NONE, NONE), FALSE);
		CHECK(!network_distributed_player_killed_by_biped(1), "the last death's killer kept");
	}

	return 0;
}
