/*
KICK_VOTE_ACCIDENTS.C (test)

The scoreboard confirms one action at a time. A key or direction held
through a menu or a vote's first seconds must not count as a fresh press.
test_kick_vote_accidents.py takes the menu and input code from game_engine.c,
network_chat.c and network_votekick.c.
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
static int bans;
static int kicks;
static boolean muted;
static boolean host_muted;
static unsigned long held_keys, held_pad;
static boolean hidden;
static struct { boolean active; } chat_input;

enum { HALO_KEYBOARD_VOTE_YES, HALO_KEYBOARD_VOTE_NO, HALO_CHAT_PAD_LEFT, HALO_CHAT_PAD_RIGHT };
#define halo_keyboard_actions(port) held_keys
#define halo_chat_pad_buttons_for_port(port) held_pad
#define chat_network_game() TRUE
#define game_in_progress() TRUE
#define chat_view_hidden() hidden
#define console_is_active() FALSE
#define network_vote_pad_open() (world_voting && world_status.may_vote)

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

static boolean network_voice_machine_muted(long machine_index) { return muted; }
static void network_voice_mute_machine(long machine_index, boolean mute) { muted = mute; }
static boolean network_votekick_host(void) { return world_host; }
static long network_chat_host_mute_minutes(short player_index) { return host_muted ? 20 : 0; }
static void network_chat_host_mute(short player_index, boolean mute) { host_muted = mute; }
static boolean network_votekick_host_kick(short player_index, boolean ban)
{
	if (ban)
		bans++;
	else
		kicks++;
	return TRUE;
}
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

/* the last row that fits the menu below, and one row less, where the
menu opens above the first player and can extend past the title */
static int check_adjacent_click(
	boolean host,
	boolean below,
	boolean already_muted)
{
	wchar_t labels[NUMBER_OF_SCOREBOARD_ITEMS][48];
	boolean offered[NUMBER_OF_SCOREBOARD_ITEMS];
	short items[NUMBER_OF_SCOREBOARD_ITEMS];
	short count;
	long first_row;
	long name_row = 2;
	long last_row = name_row + (host ? 6 : 3) + (below ? 1 : 0);
	long click_row = below ? name_row + 1 : name_row - 1;

	world_host = host;
	muted = host_muted = already_muted;
	scoreboard_menu_open(5, name_row, 0);
	scoreboard_menu_items(labels, offered);
	count = scoreboard_menu_layout(offered, last_row, items, &first_row);
	CHECK(count == (host ? 6 : 3), "wrong menu size");
	CHECK(click_row == (below ? first_row : first_row + count - 1), "menu not next to the name");
	scoreboard_menu_pick(items[click_row - first_row]);
	CHECK(muted == already_muted && host_muted == already_muted, "a stray click changed a mute");
	CHECK(!requests && !kicks && !bans, "a stray click requested a vote, kick or ban");
	CHECK(scoreboard_menu.player_index == NONE, "a stray click did not cancel");
	return 0;
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	CASE("adjacent-click")
	{
		int host, below, initial;

		for (host = 0; host <= 1; host++)
		{
			for (below = 0; below <= 1; below++)
			{
				for (initial = 0; initial <= 1; initial++)
					CHECK(!check_adjacent_click(host, below, initial), "host %d, below %d, muted %d", host, below, initial);
			}
		}
		return 0;
	}
	/* one pick of the vote starts none, and says to pick again */
	CASE("vote-picked-twice")
	{
		wchar_t labels[NUMBER_OF_SCOREBOARD_ITEMS][48];
		boolean offered[NUMBER_OF_SCOREBOARD_ITEMS];

		scoreboard_menu_open(5, 4, 0);
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 0, "one pick started a vote");
		CHECK(scoreboard_menu.player_index != NONE, "one pick closed the menu");
		scoreboard_menu_items(labels, offered);
		CHECK(label_has(labels[_scoreboard_item_vote], L"pick again"), "the item does not say to pick it again");
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 1, "two picks started %d votes", requests);
		CHECK(scoreboard_menu.player_index == NONE, "the menu stayed open");
		/* (opened again: picked once again first) */
		scoreboard_menu_open(5, 4, 0);
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 1, "a reopened menu's one pick started a vote");
		return 0;
	}
	/* a vote running against the player: voted in with two picks too */
	CASE("running-vote-picked-twice")
	{
		scoreboard_menu_open(5, 4, 0);
		world_voting = TRUE;
		world_status.kind = _network_vote_kick;
		world_status.player_index = 5;
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 0, "one pick voted");
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(requests == 1, "two picks voted %d times", requests);
		return 0;
	}
	CASE("switch-confirmation")
	{
		wchar_t labels[NUMBER_OF_SCOREBOARD_ITEMS][48];
		boolean offered[NUMBER_OF_SCOREBOARD_ITEMS];

		world_host = TRUE;
		scoreboard_menu_open(5, 4, 0);
		scoreboard_menu_pick(_scoreboard_item_ban);
		scoreboard_menu_pick(_scoreboard_item_vote);
		scoreboard_menu_items(labels, offered);
		CHECK(!label_has(labels[_scoreboard_item_ban], L"pick again"), "Ban still pending");
		scoreboard_menu_pick(_scoreboard_item_ban);
		CHECK(!bans, "an intervening vote left Ban confirmed");
		scoreboard_menu_pick(_scoreboard_item_vote);
		CHECK(!requests, "an intervening Ban left the vote confirmed");
		scoreboard_menu_pick(_scoreboard_item_ban);
		scoreboard_menu_pick(_scoreboard_item_ban);
		CHECK(bans == 1 && scoreboard_menu.player_index == NONE, "two Ban picks did not ban");
		return 0;
	}
	CASE("keys-wait")
	{
		short seconds;

		world_voting = TRUE;
		world_status.kind = _network_vote_kick;
		world_status.may_vote = TRUE;
		for (seconds = VOTE_SECONDS; seconds > VOTE_SECONDS - 2; seconds--)
		{
			char const *refused;

			world_status.seconds_left = seconds;
			refused = network_vote_choose(TRUE);
			CHECK(refused && strstr(refused, "Try again") && !sent, "wrong refusal at %d", seconds);
			CHECK(network_vote_wait_seconds(seconds) == seconds - (VOTE_SECONDS - 2), "wrong countdown");
		}
		world_status.seconds_left = VOTE_SECONDS - 2;
		CHECK(!network_vote_choose(FALSE) && sent == 1 && sent_choice == _votekick_choice_no, "F2 did not vote");
		world_status.seconds_left = 3;
		CHECK(!network_vote_choose(TRUE) && sent == 2 && sent_choice == _votekick_choice_yes, "F1 did not vote");
		return 0;
	}
	CASE("held-input")
	{
		world_status.kind = _network_vote_end_game;
		world_status.may_vote = TRUE;
		held_pad = FLAG(HALO_CHAT_PAD_LEFT);
		chat_vote_input();
		world_voting = TRUE;
		world_status.seconds_left = VOTE_SECONDS - 2;
		chat_vote_input();
		CHECK(!sent, "a late first count took a held direction");
		hidden = TRUE;
		held_pad = FLAG(HALO_CHAT_PAD_RIGHT);
		chat_vote_input();
		CHECK(!sent, "a direction pressed in a menu voted");
		hidden = FALSE;
		chat_vote_input();
		CHECK(!sent, "closing a menu voted");
		held_pad = 0;
		chat_vote_input();
		held_pad = FLAG(HALO_CHAT_PAD_RIGHT);
		chat_vote_input();
		CHECK(sent == 1 && sent_choice == _votekick_choice_no, "fresh direction lost");
		world_status.seconds_left = VOTE_SECONDS;
		held_keys = FLAG(HALO_KEYBOARD_VOTE_YES);
		chat_vote_input();
		world_status.seconds_left = VOTE_SECONDS - 2;
		chat_vote_input();
		CHECK(sent == 1, "a held key voted as the delay ended");
		held_keys = 0;
		chat_vote_input();
		held_keys = FLAG(HALO_KEYBOARD_VOTE_YES);
		chat_vote_input();
		CHECK(sent == 2 && sent_choice == _votekick_choice_yes, "fresh key lost");
		return 0;
	}
	fprintf(stderr, "unknown case '%s'\n", case_name);
	return 2;
}
