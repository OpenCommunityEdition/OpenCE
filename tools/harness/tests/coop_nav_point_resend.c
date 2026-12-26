#include "harness.h"

#include "config.inc"
enum { OBJECTS = 100, SENT = 1024, MAXIMUM_TRACKED_PLAYERS = 10, NUMBER_OF_SOLO_CAMPAIGN_TEAMS = 2 };
struct player_datum { long unit_index, team_index; };
static struct player_datum players[MAXIMUM_TRACKED_PLAYERS];
static int player_count;
struct data_iterator { long datum_index; };
#define player_data NULL
#define player_get(index) (&players[index])
#define csmemmove memmove
#define csmemset memset
#define VALID_INDEX(i, n) ((unsigned long)(i) < (n))
static void data_iterator_new(struct data_iterator *it, void *data) { it->datum_index = NONE; }
static struct player_datum *data_iterator_next(struct data_iterator *it)
{
	return ++it->datum_index < player_count ? player_get(it->datum_index) : NULL;
}
static long player_index_from_unit_index(long unit)
{
	long i;
	for (i = 0; i < player_count; i++)
		if (players[i].unit_index == unit)
			return i;
	return NONE;
}
struct object_datum { struct { unsigned short damage_flags; } object; };
struct distributed_coop_event { long type, value; };
static struct { boolean joined, refresh; } host_resend;
#include "state.inc"
static struct object_datum objects[OBJECTS];
static boolean exists[OBJECTS];
static long sent_markers[SENT];
static long targets[SENT];
static short arrows[SENT], kinds[SENT];
static int sent_count;
static struct object_datum *object_try_and_get(long index)
{
	return index >= 0 && index < OBJECTS && exists[index] ? &objects[index] : NULL;
}
static boolean coop_host(void) { return TRUE; }
static struct distributed_coop_event *event_new(long type)
{
	static struct distributed_coop_event event;
	return &event;
}
static boolean queue_full;
static boolean send_nav_point(short kind, short nav_index, long target, long marker, real vertical_offset)
{
	if (queue_full)
		return FALSE;
	CHECK(sent_count < SENT, "too many sent");
	targets[sent_count] = target;
	arrows[sent_count] = nav_index;
	kinds[sent_count] = kind;
	sent_markers[sent_count++] = marker;
	return TRUE;
}
#include "under_test.inc"

static void add(short kind, long marker)
{
	network_coop_note_nav_point(kind, 1, 0, marker, 0.f);
}

static boolean sent(long marker)
{
	int index;

	for (index = 0; index < sent_count; index++)
		if (sent_markers[index] == marker)
			return TRUE;
	return FALSE;
}

/* the last arrow applied to a player's flag, as in hud_activate_nav_point */
static short arrow(long unit, long flag)
{
	int i;
	short result = NONE;

	for (i = 0; i < sent_count; i++)
		if (sent_markers[i] == flag && ((kinds[i] == _coop_nav_point_team_flag && targets[i] == 0) ||
			(kinds[i] == _coop_nav_point_unit_flag && targets[i] == unit)))
			result = arrows[i];
	return result;
}

static boolean kept(long marker)
{
	short index;

	for (index = 0; index < host_hud_state.teams[0].count; index++)
		if (host_hud_state.teams[0].points[index].marker == marker)
			return TRUE;
	return FALSE;
}

/* a resend: what the host sends again every OBJECT_REFRESH_TICKS, and in the
ticks after */
static void resend(void)
{
	int tick;

	sent_count = 0;
	host_resend.refresh = TRUE;
	host_send_hud_state();
	host_resend.refresh = FALSE;
	for (tick = 1; tick < 30; tick++)
		host_send_hud_state();
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];
	long index;

	host_hud_state.objective = NONE;
	memset(host_hud_state.players, NONE, sizeof(host_hud_state.players));
	player_count = 2;
	players[0].unit_index = 40;
	players[1].unit_index = 41;
	host_resend.refresh = TRUE;
	for (index = 0; index < OBJECTS; index++)
		exists[index] = TRUE;
	objects[2].object.damage_flags = FLAG(_object_dead_bit);
	exists[3] = FALSE;
	CASE("alive")
	{
		add(_coop_nav_point_team_object, 1);
		resend();
		CHECK(sent_count == 1 && sent(1), "a living object's nav point not resent");
		CHECK(kept(1), "a living object's nav point forgotten");
	}
	CASE("dead")
	{
		/* an enemy a script marked, killed since: not sent again */
		add(_coop_nav_point_team_object, 2);
		resend();
		CHECK(!sent_count, "a dead object's nav point resent");
	}
	CASE("gone")
	{
		network_coop_note_nav_point(_coop_nav_point_unit_object, 1, 40, 3, 0.f);
		resend();
		CHECK(!sent_count, "a deleted object's nav point resent");
	}
	CASE("flag")
	{
		/* a flag's marker is a cutscene flag's index, no object */
		add(_coop_nav_point_team_flag, 3);
		network_coop_note_nav_point(_coop_nav_point_unit_flag, 1, 40, 2, 0.f);
		resend();
		CHECK(arrow(40, 2) == 1 && arrow(41, 3) == 1, "a flag's nav point not resent");
	}
	CASE("mixed")
	{
		add(_coop_nav_point_team_object, 2);
		add(_coop_nav_point_team_object, 3);
		add(_coop_nav_point_team_object, 1);
		network_coop_note_nav_point(_coop_nav_point_unit_object, 1, 40, 2, 0.f);
		add(_coop_nav_point_team_flag, 5);
		resend();
		CHECK(sent_count == 4 && sent(1) && sent(5) && !sent(2) && !sent(3), "wrong markers (%d sent)", sent_count);
	}
	CASE("revert")
	{
		/* marked alive at a checkpoint, killed, then the checkpoint reverted
		(the list is outside it): the enemy is back, and so is its marker,
		for the clients there and one that joins after */
		objects[2].object.damage_flags = 0;
		add(_coop_nav_point_team_object, 2);
		resend();
		CHECK(sent(2), "the living enemy's nav point not resent");
		objects[2].object.damage_flags = FLAG(_object_dead_bit);
		resend();
		CHECK(!sent_count, "the dead enemy's nav point resent");
		objects[2].object.damage_flags = 0;
		resend();
		CHECK(sent(2), "the reverted enemy's nav point not resent");
		host_resend.joined = TRUE;
		resend();
		CHECK(sent(2), "a late joiner not sent the reverted enemy's nav point");
	}
	CASE("full")
	{
		/* a full list, one of them on a dead enemy: a new one takes that place */
		for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
			add(_coop_nav_point_team_object, 10 + index);
		objects[12].object.damage_flags = FLAG(_object_dead_bit);
		add(_coop_nav_point_team_object, 90);
		CHECK(host_hud_state.teams[0].count == MAXIMUM_NAV_POINTS, "%d nav points", host_hud_state.teams[0].count);
		CHECK(kept(90) && !kept(12), "the new nav point did not take the dead one's place");
		/* all living: one more is not kept */
		objects[12].object.damage_flags = 0;
		add(_coop_nav_point_team_object, 12);
		CHECK(!kept(12), "a nav point past the last replaced a living one");
	}
	CASE("spread")
	{
		/* a full list is resent whole, each once, a few a tick */
		int tick, before;

		for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
			add(_coop_nav_point_team_object, 10 + index);
		sent_count = 0;
		for (tick = 0; tick < 30; tick++)
		{
			host_resend.refresh = tick == 0;
			before = sent_count;
			host_send_hud_state();
			CHECK(sent_count - before <= NAV_POINT_RESENDS_PER_TICK, "%d resent in a tick", sent_count - before);
		}
		CHECK(sent_count == MAXIMUM_NAV_POINTS, "%d of %d resent", sent_count, MAXIMUM_NAV_POINTS);
		for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
			CHECK(sent(10 + index), "nav point %ld not resent", index);
	}
	CASE("taken-off")
	{
		/* some taken off while the list is resent: the rest are all sent, and
		none of those taken off */
		int tick;

		for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
			add(_coop_nav_point_team_object, 10 + index);
		sent_count = 0;
		host_send_hud_state();
		host_resend.refresh = FALSE;
		for (index = 0; index < 20; index++)
			network_coop_note_nav_point(_coop_nav_point_team_object, NONE, 0, 10 + index, 0.f);
		/* (their own notes, sent as they were taken off) */
		sent_count = 0;
		for (tick = 0; tick < 30; tick++)
			host_send_hud_state();
		for (index = 0; index < 20; index++)
			CHECK(!sent(10 + index), "a nav point taken off was resent");
		for (index = 20; index < MAXIMUM_NAV_POINTS; index++)
			CHECK(sent(10 + index), "nav point %ld not resent", index);
	}
	CASE("overrides")
	{
		network_coop_note_nav_point(_coop_nav_point_team_flag, 0, 0, 7, 0.f);
		network_coop_note_nav_point(_coop_nav_point_unit_flag, 1, 40, 7, 1.f);
		resend();
		CHECK(arrow(40, 7) == 1 && arrow(41, 7) == 0, "team marker replaced a player's arrow");
		network_coop_note_nav_point(_coop_nav_point_team_flag, 2, 0, 7, 2.f);
		resend();
		CHECK(arrow(40, 7) == 2 && arrow(41, 7) == 2, "old unit arrow won");
		network_coop_note_nav_point(_coop_nav_point_unit_flag, NONE, 40, 7, 0.f);
		resend();
		CHECK(arrow(40, 7) == NONE && arrow(41, 7) == 2, "removed unit arrow came back");
		players[0].unit_index = 42;
		host_resend.joined = TRUE;
		resend();
		CHECK(arrow(42, 7) == 2, "replacement unit inherited the removal");
	}
	CASE("separate")
	{
		for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
			network_coop_note_nav_point(_coop_nav_point_unit_flag, 1, 40, index, 0.f);
		network_coop_note_nav_point(_coop_nav_point_unit_flag, 2, 41, 0, 0.f);
		resend();
		CHECK(arrow(41, 0) == 2, "another player's full HUD lost this player's marker");
		for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
			CHECK(arrow(40, index) == 1, "unit lost marker %ld", index);
	}
	CASE("busy")
	{
		/* a second refresh comes before the first has drained */
		int tick, player, before;
		int ticks = MAXIMUM_TRACKED_PLAYERS * MAXIMUM_NAV_POINTS / NAV_POINT_RESENDS_PER_TICK;

		player_count = MAXIMUM_TRACKED_PLAYERS;
		for (player = 0; player < player_count; player++)
		{
			players[player].unit_index = 40 + player;
			for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
				network_coop_note_nav_point(_coop_nav_point_unit_flag, 1, 40 + player, index, 0.f);
		}
		sent_count = 0;
		/* one extra tick for the full queue */
		for (tick = 0; tick <= ticks; tick++)
		{
			queue_full = tick == 2;
			host_resend.refresh = tick == 0 || tick == 60;
			before = sent_count;
			host_send_hud_state();
			CHECK(sent_count - before <= NAV_POINT_RESENDS_PER_TICK, "too many sent");
		}
		CHECK(sent_count == MAXIMUM_TRACKED_PLAYERS * MAXIMUM_NAV_POINTS, "%d sent", sent_count);
		for (player = 0; player < player_count; player++)
			for (index = 0; index < MAXIMUM_NAV_POINTS; index++)
				CHECK(arrow(40 + player, index) == 1, "player %d lost marker %ld", player, index);
		sent_count = 0;
		host_send_hud_state();
		host_send_hud_state();
		CHECK(sent_count > 0, "the pending refresh was forgotten");
	}
	CASE("during")
	{
		/* a script singles out a unit halfway through a team resend */
		for (index = 0; index < 16; index++)
			add(_coop_nav_point_team_flag, index);
		sent_count = 0;
		host_send_hud_state();
		host_resend.refresh = FALSE;
		network_coop_note_nav_point(_coop_nav_point_unit_flag, 2, 40, 15, 1.f);
		for (index = 0; index < 8; index++)
			host_send_hud_state();
		CHECK(arrow(40, 15) == 2 && arrow(41, 15) == 1, "lost a marker during the team resend");
		network_coop_note_nav_point(_coop_nav_point_team_flag, NONE, 0, 15, 0.f);
		resend();
		CHECK(arrow(40, 15) == NONE && arrow(41, 15) == NONE, "team removal left the override");
	}
	CASE("no-refresh")
	{
		host_resend.refresh = FALSE;
		add(_coop_nav_point_team_object, 1);
		sent_count = 0;
		host_send_hud_state();
		CHECK(!sent_count, "resent outside a refresh");
	}
	return 0;
}
