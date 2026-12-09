#include "harness.h"

#include <stdio.h>
#include <wchar.h>

struct player_datum { wchar_t name[12]; };
enum { _game_connection_local, _game_connection_network_client, _game_connection_network_server };
static struct player_datum players[2];
static short connection = _game_connection_network_server;
static char sent[8][64];
static int sent_count;
#define NONE (-1)
#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
static short game_connection(void) { return connection; }
static struct player_datum *player_get(long index) { return &players[index]; }
static void network_chat_host_say(char const *text)
{
	if (sent_count < 8)
		strcpy(sent[sent_count], text);
	sent_count++;
}
#include "player_name_ascii.inc"
#include "multi_kill_lines.inc"

static void name(long index, wchar_t const *text)
{
	memset(players[index].name, 0, sizeof(players[index].name));
	wcsncpy(players[index].name, text, 12);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	name(0, L"Guven");
	if (!strcmp(case_name, "run"))
	{
		/* a run of five kills: the announcer's names from the second on */
		short kills;

		for (kills = 1; kills <= 5; kills++)
			distributed_announce_multiple_kills(0, kills);
		CHECK(sent_count == 4, "%d lines for kills 1 to 5", sent_count);
		CHECK(!strcmp(sent[0], "Guven got a Double Kill!"), "two kills: \"%s\"", sent[0]);
		CHECK(!strcmp(sent[1], "Guven got a Triple Kill!"), "three kills: \"%s\"", sent[1]);
		CHECK(!strcmp(sent[2], "Guven got a Killtacular!"), "four kills: \"%s\"", sent[2]);
		CHECK(!strcmp(sent[3], "Guven got a Killtacular!"), "five kills: \"%s\"", sent[3]);
	}
	else if (!strcmp(case_name, "client"))
	{
		/* a client's own copy of the statistics tells no one */
		connection = _game_connection_network_client;
		distributed_announce_multiple_kills(0, 2);
		connection = _game_connection_local;
		distributed_announce_multiple_kills(0, 3);
		CHECK(sent_count == 0, "%d lines from a machine that is not the host", sent_count);
	}
	else if (!strcmp(case_name, "no-killer"))
	{
		distributed_announce_multiple_kills(NONE, 2);
		CHECK(sent_count == 0, "%d lines with no killer", sent_count);
	}
	else if (!strcmp(case_name, "full-name"))
	{
		name(1, L"ABCDEFGHIJKL");
		distributed_announce_multiple_kills(1, 2);
		CHECK(!strcmp(sent[0], "ABCDEFGHIJKL got a Double Kill!"), "the line: \"%s\"", sent[0]);
	}
	else if (!strcmp(case_name, "not-ascii"))
	{
		name(1, L"G\x00fcven\x0001");
		distributed_announce_multiple_kills(1, 3);
		CHECK(!strcmp(sent[0], "Guven? got a Triple Kill!"), "the line: \"%s\"", sent[0]);
	}
	else if (!strcmp(case_name, "spree"))
	{
		/* twenty kills in a row: a Killing Spree at five, Running Riot at
		ten, fifteen and twenty */
		short kills;

		for (kills = 1; kills <= 20; kills++)
			distributed_announce_kills_in_a_row(0, kills);
		CHECK(sent_count == 4, "%d lines for 20 kills in a row", sent_count);
		CHECK(!strcmp(sent[0], "Guven is on a Killing Spree!"), "five: \"%s\"", sent[0]);
		CHECK(!strcmp(sent[1], "Guven is Running Riot!"), "ten: \"%s\"", sent[1]);
		CHECK(!strcmp(sent[2], "Guven is Running Riot!"), "fifteen: \"%s\"", sent[2]);
		CHECK(!strcmp(sent[3], "Guven is Running Riot!"), "twenty: \"%s\"", sent[3]);
	}
	else if (!strcmp(case_name, "spree-client"))
	{
		/* a client's own copy of the statistics tells no one */
		connection = _game_connection_network_client;
		distributed_announce_kills_in_a_row(0, 5);
		distributed_announce_kills_in_a_row(0, 15);
		CHECK(sent_count == 0, "%d lines from a machine that is not the host", sent_count);
	}
	else
		return 2;

	return 0;
}
