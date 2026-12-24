#include "harness.h"

#include <stdarg.h>
#include <wchar.h>

/* game_engine.c's kill feed (game_engine_kill_feed_show, and the end of
game_engine_player_killed, which announces a death): who gets which line of
the HUD's messages, as display.kill_feed says */

#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
#define PLAYERS 6
#define LINES 16

struct player_datum
{
	short local_player_index;
	boolean quit_out_of_game;
	char const *name;
	struct
	{
		short multiple_kills;
		short kills_in_a_row;
	} statistics;
};
struct data_iterator
{
	long datum_index;
	long index;
};
struct object_datum
{
	struct
	{
		short type;
	} object;
};
enum
{
	_object_type_biped,
	_object_type_vehicle,
	_object_type_projectile
};

/* (players 0 to 5; 0 to 3 on this machine only where a case says so) */
static struct player_datum people[PLAYERS] =
{
	{ NONE, FALSE, "Guven" }, { NONE, FALSE, "Chester" }, { NONE, FALSE, "Wombat" },
	{ NONE, FALSE, "xKodiak" }, { NONE, FALSE, "Sly2k" }, { NONE, FALSE, "Ashburn" }
};
static struct data_array *player_data;
static struct object_datum killing_object;
static boolean setting = TRUE, host_allows = TRUE, chat_shows_leave;

static struct
{
	short local_player_index;
	char text[64];
} lines[LINES];
static int line_count;

static struct player_datum *player_get(long player_index)
{
	CHECK(player_index >= 0 && player_index < PLAYERS, "player %ld read", player_index);
	return &people[player_index];
}
static void data_iterator_new(struct data_iterator *iterator, struct data_array *data) { iterator->index = NONE; }
static void *data_iterator_next(struct data_iterator *iterator)
{
	if (++iterator->index >= PLAYERS)
		return NULL;
	iterator->datum_index = iterator->index;
	return &people[iterator->index];
}
static int config_boolean(const char *name)
{
	CHECK(!strcmp(name, "display.kill_feed"), "%s read", name);
	return setting;
}
static boolean network_kill_feed_allowed(void) { return host_allows; }
static boolean told_by_host, killer_gone;
static struct object_datum *object_try_and_get(long object_index) { return killer_gone ? NULL : &killing_object; }
static struct object_datum *object_get(long object_index)
{
	CHECK(!killer_gone, "an object that is gone read");
	return &killing_object;
}
static boolean network_distributed_player_killed_by_biped(long dead_player_index) { return told_by_host; }
static void *unit_try_and_get(long object_index) { return NULL; }
static boolean network_chat_shows_player_leave(struct player_datum *player) { return chat_shows_leave; }
static void distributed_announce_multiple_kills(long player_index, short count) {}
static void distributed_announce_kills_in_a_row(long player_index, short count) {}
static void hud_print_message(short local_player_index, wchar_t const *message)
{
	int index;

	CHECK(local_player_index >= 0 && local_player_index < 4, "a line for local player %d", local_player_index);
	CHECK(line_count < LINES, "more than %d lines", LINES);
	lines[line_count].local_player_index = local_player_index;
	for (index = 0; message[index] && index < 63; index++)
		lines[line_count].text[index] = (char)message[index];
	lines[line_count++].text[index] = 0;
}

#include "messages.inc"

/* (the game's own formatter, internal_rasterize_score, in short: the
message's subject is the player it is asked for) */
static boolean multiplayer_message_internal(long player_index, long message, long message_data, wchar_t *buffer,
	long buffer_size)
{
	char text[64];
	char const *subject = player_get(player_index)->name;
	int index;

	switch (message)
	{
	case _game_engine_message_killed_by_unknown: snprintf(text, 64, "%s died", subject); break;
	case _game_engine_message_killed_by_biped: snprintf(text, 64, "%s was killed by the guardians", subject); break;
	case _game_engine_message_killed_by_vehicle: snprintf(text, 64, "%s was killed by a vehicle", subject); break;
	case _game_engine_message_killed_by_player:
		snprintf(text, 64, "%s was killed by %s", subject, player_get(message_data)->name); break;
	case _game_engine_message_killed_by_friendly_fire:
		snprintf(text, 64, "%s was betrayed by %s", subject, player_get(message_data)->name); break;
	case _game_engine_message_killed_by_self: snprintf(text, 64, "%s committed suicide", subject); break;
	case _game_engine_message_killed_friendly:
		snprintf(text, 64, "You betrayed %s", player_get(message_data)->name); break;
	case _game_engine_message_killed_enemy:
		snprintf(text, 64, "You killed %s", player_get(message_data)->name); break;
	case _game_engine_message_quit: snprintf(text, 64, "%s quit", player_get(message_data)->name); break;
	case _game_engine_message_double_kill: snprintf(text, 64, "Double Kill!"); break;
	case _game_engine_message_five_kills_in_row: snprintf(text, 64, "You are on a killing spree!"); break;
	default: return FALSE;
	}
	for (index = 0; text[index]; index++)
		buffer[index] = text[index];
	buffer[index] = 0;
	return TRUE;
}

/* The separate HUD test exercises a full message list. */
#define hud_print_kill_feed_message hud_print_message
#include "under_test.inc"

static void expect(int line, short local_player_index, char const *text)
{
	CHECK(line < line_count, "no line %d (\"%s\")", line, text);
	CHECK(lines[line].local_player_index == local_player_index && !strcmp(lines[line].text, text),
		"line %d: \"%s\" for %d, not \"%s\" for %d", line, lines[line].text, lines[line].local_player_index, text,
		local_player_index);
}

static void expect_count(int count)
{
	CHECK(line_count == count, "%d lines, not %d", line_count, count);
}

/* no feed, by the player's own setting or the host's */
static void off_as_the_xbox(boolean own_setting, boolean host)
{
	setting = own_setting;
	host_allows = host;
	/* as the Xbox game: the dead's and the killer's own alone, a
	multi-kill in place of whom it killed */
	people[0].local_player_index = 0;
	people[1].local_player_index = 1;
	people[2].local_player_index = 2;
	people[1].statistics.multiple_kills = 2;
	announce(1, 50, 0, FALSE);
	expect(0, 0, "Guven was killed by Chester");
	expect(1, 1, "Double Kill!");
	expect_count(2);

	/* a client without the actor still gets its original death line */
	told_by_host = TRUE;
	announce(NONE, NONE, 0, FALSE);
	expect(2, 0, "Guven died");
	expect_count(3);
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];

	CASE("bystander")
	{
		people[2].local_player_index = 0;
		announce(1, 50, 0, FALSE);
		expect(0, 0, "Guven was killed by Chester");
		expect_count(1);
	}
	CASE("own-death")
	{
		/* once, not the feed's again */
		people[0].local_player_index = 0;
		announce(1, 50, 0, FALSE);
		expect(0, 0, "Guven was killed by Chester");
		expect_count(1);
	}
	CASE("own-kill")
	{
		people[0].local_player_index = 0;
		people[0].statistics.kills_in_a_row = 1;
		announce(0, 50, 1, FALSE);
		expect(0, 0, "You killed Chester");
		expect_count(1);
	}
	CASE("own-double-kill")
	{
		people[0].local_player_index = 0;
		people[0].statistics.multiple_kills = 2;
		announce(0, 50, 1, FALSE);
		expect(0, 0, "You killed Chester");
		expect(1, 0, "Double Kill!");
		expect_count(2);
	}
	CASE("own-spree")
	{
		people[0].local_player_index = 0;
		people[0].statistics.kills_in_a_row = 5;
		announce(0, 50, 1, FALSE);
		expect(0, 0, "You killed Chester");
		expect(1, 0, "You are on a killing spree!");
		expect_count(2);
	}
	CASE("vehicle")
	{
		/* (a vehicle no one drives) */
		people[2].local_player_index = 0;
		killing_object.object.type = _object_type_vehicle;
		announce(NONE, 50, 0, FALSE);
		expect(0, 0, "Guven was killed by a vehicle");
		expect_count(1);
	}
	CASE("guardian")
	{
		/* the host's: the actor itself; everyone else's line, and the dead's */
		people[0].local_player_index = 0;
		people[2].local_player_index = 1;
		killing_object.object.type = _object_type_biped;
		announce(NONE, 50, 0, FALSE);
		expect(0, 0, "Guven was killed by the guardians");
		expect(1, 1, "Guven was killed by the guardians");
		expect_count(2);
	}
	CASE("guardian-client")
	{
		/* only the extra feed line uses the host's hint */
		people[0].local_player_index = 0;
		people[2].local_player_index = 1;
		told_by_host = TRUE;
		announce(NONE, NONE, 0, FALSE);
		expect(0, 0, "Guven died");
		expect(1, 1, "Guven was killed by the guardians");
		expect_count(2);
	}
	CASE("killer-gone")
	{
		people[2].local_player_index = 0;
		killer_gone = TRUE;
		announce(NONE, 50, 0, FALSE);
		expect(0, 0, "Guven died");
		expect_count(1);
	}
	CASE("fall")
	{
		people[2].local_player_index = 0;
		announce(NONE, NONE, 0, FALSE);
		expect(0, 0, "Guven died");
		expect_count(1);
	}
	CASE("suicide")
	{
		people[0].local_player_index = 0;
		people[2].local_player_index = 1;
		announce(0, 50, 0, FALSE);
		expect(0, 0, "Guven committed suicide");
		expect(1, 1, "Guven committed suicide");
		expect_count(2);
	}
	CASE("betrayal")
	{
		people[1].local_player_index = 0;
		people[2].local_player_index = 1;
		announce(1, 50, 0, TRUE);
		expect(0, 1, "Guven was betrayed by Chester");
		expect(1, 0, "You betrayed Guven");
		expect_count(2);
	}
	CASE("split-screen")
	{
		/* the dead, the killer and two others on one machine */
		people[0].local_player_index = 0;
		people[1].local_player_index = 1;
		people[2].local_player_index = 2;
		people[3].local_player_index = 3;
		people[1].statistics.kills_in_a_row = 1;
		announce(1, 50, 0, FALSE);
		expect(0, 0, "Guven was killed by Chester");
		expect(1, 2, "Guven was killed by Chester");
		expect(2, 3, "Guven was killed by Chester");
		expect(3, 1, "You killed Guven");
		expect_count(4);
	}
	CASE("quit")
	{
		people[2].local_player_index = 0;
		people[0].quit_out_of_game = TRUE;
		announce(0, NONE, 0, FALSE);
		expect(0, 0, "Guven quit");
		expect_count(1);
	}
	CASE("setting-off")
		off_as_the_xbox(FALSE, TRUE);
	CASE("host-off")
		off_as_the_xbox(TRUE, FALSE);
	CASE("no-local-players")
	{
		/* a dedicated server's */
		announce(1, 50, 0, FALSE);
		expect_count(0);
	}

	return 0;
}
