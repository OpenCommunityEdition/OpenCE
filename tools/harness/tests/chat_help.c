/*
CHAT_HELP.C (test)

The real "!help" of port/linux/game/network_chat.c: the chat's commands a
player is told of, by the host's settings, whether the game is a dedicated
server's, whether the player is one of its OPs and whether they are the
host's own. test_chat_help.py takes the constants (config.inc) and the code
(under_test.inc).
*/

#include "harness.h"

#include "config.inc"

static boolean dedicated;
static boolean vote_end_game;
static boolean votekick;
static boolean team_switch;

static boolean halo_server_mode(void) { return dedicated; }

static int config_boolean(char const *name)
{
	if (!strcmp(name, "network.vote_end_game"))
		return vote_end_game;
	if (!strcmp(name, "network.votekick"))
		return votekick;
	if (!strcmp(name, "server.team_switch"))
		return team_switch;
	fprintf(stderr, "no such setting in the test: %s\n", name);
	exit(2);
}

#include "under_test.inc"

static char const *lines[CHAT_HELP_LINES];
static short count;

/* the answer, for the game as the globals set it */
static void help(
	boolean op,
	boolean host_player)
{
	short index;

	count = chat_help_lines(lines, op, host_player);
	for (index = 0; index < count; index++)
		printf("  %s\n", lines[index]);
}

/* whether a line of the answer begins with the text */
static boolean told(
	char const *start)
{
	short index;

	for (index = 0; index < count; index++)
	{
		if (!strncmp(lines[index], start, strlen(start)))
			return TRUE;
	}
	return FALSE;
}

/* whether a line of the answer has the text anywhere */
static boolean mentioned(
	char const *text)
{
	short index;

	for (index = 0; index < count; index++)
	{
		if (strstr(lines[index], text))
			return TRUE;
	}
	return FALSE;
}

/* a dedicated server with the stock settings */
static void stock_server(
	void)
{
	dedicated = TRUE;
	vote_end_game = TRUE;
	votekick = TRUE;
	team_switch = TRUE;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	/* a dedicated server's player: the votes and !switch, none of an OP's
	commands, and no word of "!op" */
	CASE("player")
	{
		stock_server();
		help(FALSE, FALSE);
		CHECK(told("!endgame") && told("!yes or !no") && told("!switch"), "a player's commands are missing");
		CHECK(mentioned("team games except Infection"), "missing team switch limits");
		CHECK(!mentioned("OP:") && !mentioned("!kick") && !mentioned("!map"), "a player was told an OP's commands");
		CHECK(!mentioned("!op"), "a player was told of !op");
		CHECK(!told("/mute"), "a client was told of the host's /mute");
		return 0;
	}
	/* an OP: everything a player is told, and their own commands */
	CASE("op")
	{
		stock_server();
		help(TRUE, FALSE);
		CHECK(told("!endgame") && told("!yes or !no") && told("!switch"), "an OP lost a player's commands");
		CHECK(mentioned("!kick") && mentioned("!ban") && mentioned("!mute") && mentioned("!unmute") &&
			mentioned("!next") && mentioned("!map"), "an OP's commands are missing");
		CHECK(!mentioned("!op"), "an OP was told of !op");
		return 0;
	}
	/* a player-hosted game: no OPs and no !switch there, and the host's own
	player is told of /mute */
	CASE("player-hosted")
	{
		stock_server();
		dedicated = FALSE;
		help(TRUE, FALSE);
		CHECK(!mentioned("OP:") && !told("!switch"), "a dedicated server's commands in a player's game");
		CHECK(told("!endgame") && told("!yes or !no"), "the votes are missing");
		help(FALSE, TRUE);
		CHECK(told("/mute") && mentioned("/unmute"), "the host was not told of /mute");
		return 0;
	}
	/* what the host has turned off is not told of */
	CASE("settings-off")
	{
		stock_server();
		vote_end_game = FALSE;
		help(FALSE, FALSE);
		CHECK(!told("!endgame") && told("!yes or !no"), "with only the kick vote on");
		votekick = FALSE;
		team_switch = FALSE;
		help(FALSE, FALSE);
		CHECK(!told("!yes or !no") && !told("!switch"), "with the votes and !switch off");
		CHECK(count == 1 && told("There are no chat commands"), "an empty answer");
		vote_end_game = TRUE;
		help(FALSE, FALSE);
		CHECK(told("!endgame") && told("!yes or !no"), "with only the vote to end the game on");
		return 0;
	}
	/* every answer fits: its lines a notice each, CHAT_HELP_LINES at most */
	CASE("fits")
	{
		int combination;

		for (combination = 0; combination < 64; combination++)
		{
			short index;

			dedicated = (combination & 1) != 0;
			vote_end_game = (combination & 2) != 0;
			votekick = (combination & 4) != 0;
			team_switch = (combination & 8) != 0;
			count = chat_help_lines(lines, (combination & 16) != 0, (combination & 32) != 0);
			CHECK(count >= 1 && count <= CHAT_HELP_LINES, "%d lines for %d", count, combination);
			for (index = 0; index < count; index++)
			{
				CHECK(strlen(lines[index]) < CHAT_TEXT_SIZE, "too long for a notice: %s", lines[index]);
				CHECK(!strstr(lines[index], "!op"), "!op told of: %s", lines[index]);
			}
		}
		return 0;
	}
	fprintf(stderr, "no such case: %s\n", case_name);
	return 2;
}
