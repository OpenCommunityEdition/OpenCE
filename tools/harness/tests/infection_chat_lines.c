#include "harness.h"

#include <stdio.h>
#include <wchar.h>

struct player_datum { wchar_t name[12]; };
static struct player_datum players[4];
static char sent[8][64];
static int sent_count;
#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
static struct player_datum *player_get(long index) { return &players[index]; }
static void network_chat_host_say(char const *text)
{
	if (sent_count < 8)
		strcpy(sent[sent_count], text);
	sent_count++;
}
#include "player_name_ascii.inc"
#include "infection_lines.inc"

static void name(long index, wchar_t const *text)
{
	memset(players[index].name, 0, sizeof(players[index].name));
	wcsncpy(players[index].name, text, 12);
}

/* a round's humans tick by tick: the ticks the last one is told on */
static int told_on(long const *humans, int ticks, long zombies, boolean several)
{
	boolean told = FALSE;
	int tick, at = -1, count = 0;

	for (tick = 0; tick < ticks; tick++)
	{
		if (infection_last_human_due(humans[tick], zombies, &several, &told))
		{
			at = tick;
			count++;
		}
	}
	return count == 1 ? at : (count ? -2 - count : -1);
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	if (!strcmp(case_name, "infected"))
	{
		name(1, L"Guven");
		infection_announce(1, "%s got infected");
		CHECK(sent_count == 1, "%d notices", sent_count);
		CHECK(!strcmp(sent[0], "Guven got infected"), "the notice: \"%s\"", sent[0]);
	}
	else if (!strcmp(case_name, "last-man"))
	{
		name(2, L"Cristina");
		infection_announce(2, "%s is the last man standing!");
		CHECK(!strcmp(sent[0], "Cristina is the last man standing!"), "the notice: \"%s\"", sent[0]);
	}
	else if (!strcmp(case_name, "full-name"))
	{
		/* twelve characters, no terminator in the player's name */
		name(0, L"ABCDEFGHIJKL");
		infection_announce(0, "%s got infected");
		CHECK(!strcmp(sent[0], "ABCDEFGHIJKL got infected"), "the notice: \"%s\"", sent[0]);
	}
	else if (!strcmp(case_name, "not-ascii"))
	{
		name(0, L"G\x00fcven\x0001");
		infection_announce(0, "%s got infected");
		CHECK(!strcmp(sent[0], "Guven? got infected"), "the notice: \"%s\"", sent[0]);
	}
	else if (!strcmp(case_name, "told-once"))
	{
		/* 4 humans, infected one by one down to the last, who survives a while */
		static long const humans[] = { 4, 4, 3, 2, 2, 1, 1, 1, 1 };
		int at = told_on(humans, NUMBEROF(humans), 3, FALSE);
		CHECK(at == 5, "the last human told on tick %d (5 expected; -1 never, below -2 more than once)", at);
	}
	else if (!strcmp(case_name, "two-players"))
	{
		/* a round of two: one zombie, one human from the start */
		static long const humans[] = { 1, 1, 1, 1 };
		int at = told_on(humans, NUMBEROF(humans), 1, FALSE);
		CHECK(at == -1, "a round that began with one human told its last one (tick %d)", at);
	}
	else if (!strcmp(case_name, "no-zombies"))
	{
		/* the zombies all left: the round's result, not a last human */
		static long const humans[] = { 3, 1, 1 };
		int at = told_on(humans, NUMBEROF(humans), 0, FALSE);
		CHECK(at == -1, "the last human told with no zombie (tick %d)", at);
	}
	else if (!strcmp(case_name, "turned-before-update"))
	{
		/* one zombie, two humans at the start (several_humans from the start);
		one human turned before the round's first update */
		static long const humans[] = { 1, 1, 1 };
		int at = told_on(humans, NUMBEROF(humans), 2, TRUE);
		CHECK(at == 0, "the last human told on tick %d (0 expected)", at);
	}
	else
		return 2;

	return 0;
}
