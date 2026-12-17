/*
KICK_VOTE_ACCIDENTS.C (test)

The real scoreboard menu of source/game/game_engine.c and the real
network_vote_choose of port/linux/game/network_votekick.c, which keep a
vote to kick from being started or voted by accident: the menu's vote item
is not the one under the player's name and is picked twice, and F1 and F2
do not vote in a vote's first seconds. test_kick_vote_accidents.py takes the
menu's enum and structure, the constants (config.inc) and the code
(under_test.inc).
*/

#include "harness.h"

#include <stdarg.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))

enum
{
	_network_vote_none,
	_network_vote_kick,
	_network_vote_end_game,
};

enum
{
	_votekick_choice_none,
	_votekick_choice_yes,
	_votekick_choice_no,
};

struct network_votekick_status
{
	short kind;
	short player_index;
	short votes;
	short no_votes;
	short needed;
	short seconds_left;
	boolean voted;
	boolean voted_no;
	boolean may_vote;
};

struct player_datum
{
	struct
	{
		long machine_index;
	} network_player_data;
};

/* the world the code sees */
static struct network_votekick_status world_status;
static boolean world_voting;
static boolean world_host;
static struct player_datum world_player;
static int requests;
static int sent;
static byte sent_choice;

static boolean network_votekick_get_status(
	struct network_votekick_status *status)
{
	*status = world_status;
	return world_voting;
}

static struct player_datum *player_try_and_get(
	long player_index)
{
	return player_index == NONE ? NULL : &world_player;
}

static boolean network_voice_machine_muted(long machine_index) { return FALSE; }
static void network_voice_mute_machine(long machine_index, boolean mute) { }
static boolean network_votekick_host(void) { return world_host; }
static long network_chat_host_mute_minutes(short player_index) { return 0; }
static void network_chat_host_mute(short player_index, boolean mute) { }
static boolean network_votekick_host_kick(short player_index, boolean ban) { return TRUE; }
static boolean network_votekick_request(short player_index) { requests++; return TRUE; }

static boolean votekick_send_request(
	short kind,
	short player_index,
	byte choice)
{
	sent++;
	sent_choice = choice;
	return TRUE;
}

/* a label: its format only */
static void usprintf(
	wchar_t *buffer,
	wchar_t const *format,
	...)
{
	int index = 0;

	while (format[index] && index < 47)
	{
		buffer[index] = format[index];
		index++;
	}
	buffer[index] = 0;
}

#include "config.inc"
#include "under_test.inc"

static boolean label_has(
	wchar_t const *label,
	wchar_t const *text)
{
	int start;

	for (start = 0; label[start]; start++)
	{
		int index = 0;

		while (text[index] && label[start + index] == text[index])
			index++;
		if (!text[index])
			return TRUE;
	}
	return FALSE;
}

/* the menu opened on a player, as a click on their name opens it */
static void open_menu(void)
{
	scoreboard_menu.player_index = 5;
	scoreboard_menu.row_index = 4;
	scoreboard_menu.ban_picked = FALSE;
	scoreboard_menu.vote_picked = FALSE;
}

/* the first item offered: the one drawn under the name */
static short first_item(void)
{
	wchar_t labels[NUMBER_OF_SCOREBOARD_ITEMS][48];
	boolean offered[NUMBER_OF_SCOREBOARD_ITEMS];
	short item;

	scoreboard_menu_items(labels, offered);
	for (item = 0; item < NUMBER_OF_SCOREBOARD_ITEMS; item++)
	{
		if (offered[item])
			return item;
	}
	return NONE;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	/* a click under the name mutes, as a host or not: it is not the vote */
	CASE("vote-not-under-name")
	{
		open_menu();
		CHECK(first_item() != _scoreboard_item_vote, "the vote is the item under the name");
		world_host = TRUE;
		CHECK(first_item() != _scoreboard_item_vote, "the vote is the item under the host's name");
		return 0;
	}
	/* one pick of the vote starts none, and says to pick again */
	CASE("vote-picked-twice")
	{
		wchar_t labels[NUMBER_OF_SCOREBOARD_ITEMS][48];
		boolean offered[NUMBER_OF_SCOREBOARD_ITEMS];

		open_menu();
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 0, "one pick started a vote");
		CHECK(scoreboard_menu.player_index != NONE, "one pick closed the menu");
		scoreboard_menu_items(labels, offered);
		CHECK(label_has(labels[_scoreboard_item_vote], L"pick again"), "the item does not say to pick it again");
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 1, "two picks started %d votes", requests);
		CHECK(scoreboard_menu.player_index == NONE, "the menu stayed open");
		/* (opened again: picked once again first) */
		open_menu();
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 1, "a reopened menu's one pick started a vote");
		return 0;
	}
	/* a vote running against the player: voted in with two picks too */
	CASE("running-vote-picked-twice")
	{
		open_menu();
		world_voting = TRUE;
		world_status.kind = _network_vote_kick;
		world_status.player_index = 5;
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 0, "one pick voted");
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 1, "two picks voted %d times", requests);
		return 0;
	}
	/* F1 in a vote's first seconds does nothing; after them it votes */
	CASE("keys-wait")
	{
		short seconds;

		world_voting = TRUE;
		world_status.kind = _network_vote_kick;
		world_status.may_vote = TRUE;
		for (seconds = VOTE_SECONDS; seconds > VOTE_SECONDS - VOTE_CHOOSE_DELAY_SECONDS; seconds--)
		{
			world_status.seconds_left = seconds;
			CHECK(!network_vote_choose(TRUE) && sent == 0, "F1 voted with %d of %d seconds left", seconds,
				VOTE_SECONDS);
		}
		CHECK(VOTE_CHOOSE_DELAY_SECONDS >= 2, "the keys wait %d seconds", VOTE_CHOOSE_DELAY_SECONDS);
		world_status.seconds_left = VOTE_SECONDS - VOTE_CHOOSE_DELAY_SECONDS;
		CHECK(network_vote_choose(FALSE) && sent == 1 && sent_choice == _votekick_choice_no, "F2 did not vote");
		world_status.seconds_left = 3;
		CHECK(network_vote_choose(TRUE) && sent == 2 && sent_choice == _votekick_choice_yes, "F1 did not vote");
		return 0;
	}
	fprintf(stderr, "unknown case '%s'\n", case_name);
	return 2;
}
