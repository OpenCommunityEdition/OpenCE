/* Network co-op's count of the enemies killed, and the counts through a revert. */
#include "harness.h"
#include <string.h>

#define SHORT_MAX 32767
#define HALO_PORT_MAXIMUM_NETWORK_PLAYERS 4
#define csmemset memset
enum { _object_mask_biped = 1, _object_mask_vehicle = 2 };
enum { PLAYER_TEAM = 1, ENEMY_TEAM, MARINE_TEAM };

struct game_statistics { short kills[4]; short deaths, suicides; };
struct player_datum { long team_index, unit_index; boolean quit_out_of_game; struct game_statistics statistics; };
struct unit_datum
{
	struct { short owner_team_index; } object;
	struct { long actor_index, swarm_actor_index; } unit;
	int mask;
};

static struct player_datum players[4];
static boolean present[4] = { TRUE, TRUE, TRUE, FALSE };
static struct unit_datum target = { { ENEMY_TEAM }, { 5, NONE }, _object_mask_biped };
static boolean coop = TRUE, client = FALSE;

static boolean coop_host(void) { return coop && !client; }
static struct player_datum *player_get(long index) { return &players[index]; }
static struct player_datum *distributed_player(short slot) { return present[slot] ? &players[slot] : NULL; }
static void *object_try_and_get_and_verify_type(long index, int mask) { return index == 7 && (target.mask & mask) ? &target : NULL; }
static boolean game_team_is_enemy(short ours, short theirs) { return ours != theirs && theirs != MARINE_TEAM; }

#include "under_test.inc"

static short kill(void)
{
	network_coop_record_kill(7, 1);
	return players[1].statistics.kills[0];
}

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	short index;

	for (index = 0; index < 4; index++)
		players[index].team_index = PLAYER_TEAM;
	CASE("enemy")
	{
		CHECK(kill() == 1 && kill() == 2, "an enemy's death counts");
		CHECK(!players[0].statistics.kills[0], "for its killer only");
		target.unit.actor_index = NONE;
		target.unit.swarm_actor_index = 3;
		CHECK(kill() == 3, "an infection form's too");
		players[1].statistics.kills[0] = SHORT_MAX;
		CHECK(kill() == SHORT_MAX, "no wrap");
	}
	CASE("not-counted")
	{
		network_coop_record_kill(7, NONE);
		target.object.owner_team_index = MARINE_TEAM;
		CHECK(kill() == 0, "a marine");
		target.object.owner_team_index = ENEMY_TEAM;
		target.unit.actor_index = NONE;
		CHECK(kill() == 0, "a corpse");
		target.unit.actor_index = 5;
		target.mask = _object_mask_vehicle;
		CHECK(kill() == 0, "a vehicle");
	}
	CASE("elsewhere")
	{
		client = TRUE;
		CHECK(kill() == 0, "a client counts nothing");
		client = FALSE;
		coop = FALSE;
		CHECK(kill() == 0, "nor does another game");
	}
	CASE("revert")
	{
		for (index = 0; index < 4; index++)
		{
			players[index].statistics.kills[0] = (short)(10 + index);
			players[index].statistics.deaths = (short)(3 + index);
		}
		players[0].statistics.suicides = 2;
		network_coop_reverting();
		/* the checkpoint's: 0 plays, 1 lay dead, 2 has not spawned yet, 3 is new */
		memset(players, 0, sizeof(players));
		present[3] = TRUE;
		players[1].unit_index = players[2].unit_index = NONE;
		players[1].statistics.deaths = 1;
		players[0].statistics.suicides = 1;
		coop_restore_statistics();
		CHECK(players[0].statistics.suicides == 1, "unrelated statistics come from the checkpoint");
		CHECK(players[0].statistics.kills[0] == 10 && players[0].statistics.deaths == 3, "one playing");
		CHECK(players[1].statistics.kills[0] == 11 && players[1].statistics.deaths == 4, "one dead");
		CHECK(players[2].statistics.kills[0] == 12 && players[2].statistics.deaths == 0, "a first spawn stays one");
		CHECK(!players[3].statistics.kills[0] && !players[3].statistics.deaths, "nobody else's counts");
		players[0].statistics.kills[0] = 20;
		coop_restore_statistics();
		CHECK(players[0].statistics.kills[0] == 20, "used once");
	}
	return 0;
}
