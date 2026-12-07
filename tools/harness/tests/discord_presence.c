/*
DISCORD_PRESENCE.C (test)
*/

#include "harness.h"
#include "definitions.inc"

static struct
{
	struct p2p_discord_activity presence;
	int changed;
	int hosting, player_count, maximum_player_count;
	unsigned long nonce;
	char secret[P2P_DISCORD_SECRET_SIZE];
} discord;

typedef struct XNKID { unsigned char ab[8]; } XNKID;
typedef struct { unsigned char ab[16]; } XNKEY;
#define INT int
#define WSAAPI
static int p2p_lock;
#define pthread_mutex_lock(lock) ((void)(lock))
#define pthread_mutex_unlock(lock) ((void)(lock))
enum { _opcode_frame = 1 };
static int posix_process_id(void) { return 1234; }

/* discord.show_server */
static int show_server = 1;
static int config_boolean(char const *name)
{
	CHECK(!strcmp(name, "discord.show_server"), "an unexpected setting read");
	return show_server;
}

static char sent_activity[2048];
static void discord_send(int opcode, const char *json, int size)
{
	CHECK(opcode == _opcode_frame && size < (int)sizeof(sent_activity), "unexpected Discord frame");
	memcpy(sent_activity, json, size + 1);
}

static struct
{
	boolean updated;
	short phase;
	char phase_map[128];
	unsigned long phase_time;
} discord_presence_globals;

#include "under_test.inc"

static struct p2p_discord_activity activity_of(char const *details, char const *state, int count, int maximum)
{
	struct p2p_discord_activity activity;

	memset(&activity, 0, sizeof(activity));
	snprintf(activity.details, sizeof(activity.details), "%s", details);
	snprintf(activity.state, sizeof(activity.state), "%s", state);
	snprintf(activity.party, sizeof(activity.party), "0a1b2c3d4e5f");
	activity.player_count = count;
	activity.maximum_player_count = maximum;
	return activity;
}

static int json_is(struct p2p_discord_activity const *activity, char const *expected)
{
	char json[2048];
	int length = p2p_discord_activity_json(json, sizeof(json), 7, 1234, activity);

	if (length != (int)strlen(expected) || strcmp(json, expected))
	{
		fprintf(stderr, "got      %s\nexpected %s\n", json, expected);
		return 0;
	}
	return 1;
}

#define HEAD "{\"cmd\":\"SET_ACTIVITY\",\"nonce\":\"7\",\"args\":{\"pid\":1234,\"activity\":{"
#define ASSETS "\"assets\":{\"large_image\":\"logo\",\"large_text\":\"Halo: Combat Evolved\"},"
#define TAIL "\"instance\":false}}}"

int main(int argc, char **argv)
{
	const char *case_name = argc > 1 ? argv[1] : "";
	struct p2p_discord_activity activity;
	char text[16];

	CASE("menus")
	{
		activity = activity_of("In Menus", "", 0, 0);
		activity.timer_time = 1700000000ULL;
		CHECK(json_is(&activity, HEAD "\"details\":\"In Menus\",\"timestamps\":{\"start\":1700000000}," ASSETS TAIL),
			"the menus: a line and a timer, no party");
	}
	CASE("game")
	{
		activity = activity_of("Team Slayer on Blood Gulch", "Guven's Slayer", 14, 128);
		activity.timer_time = 1700001500ULL;
		activity.counting_down = TRUE;
		CHECK(json_is(&activity, HEAD "\"details\":\"Team Slayer on Blood Gulch\",\"state\":\"Guven's Slayer\","
			"\"timestamps\":{\"end\":1700001500}," ASSETS "\"party\":{\"id\":\"0a1b2c3d4e5f\",\"size\":[14,128]},"
			TAIL), "a game: its lines, a time limit's end and its players");
	}
	CASE("host")
	{
		activity = activity_of("Multiplayer - In Lobby", "Guven's Game", 1, 16);
		snprintf(activity.secret, sizeof(activity.secret), "ab\"cd");
		CHECK(json_is(&activity, HEAD "\"details\":\"Multiplayer - In Lobby\",\"state\":\"Guven's Game\"," ASSETS
			"\"party\":{\"id\":\"0a1b2c3d4e5f\",\"size\":[1,16]},\"secrets\":{\"join\":\"ab\\\"cd\"}," TAIL),
			"hosting: the invite's secret, escaped");
		activity.player_count = 0;
		CHECK(json_is(&activity, HEAD "\"details\":\"Multiplayer - In Lobby\",\"state\":\"Guven's Game\"," ASSETS
			TAIL), "no secret without a party");
	}
	CASE("escaped")
	{
		activity = activity_of("a \"quoted\\\" name\x01\x1f!", "", 3, 2);
		CHECK(json_is(&activity, HEAD "\"details\":\"a \\\"quoted\\\\\\\" name!\"," ASSETS TAIL),
			"quotes and backslashes escaped, control characters left out, more players than room: no party");
	}
	CASE("refused")
	{
		activity = activity_of("A", "\xC3\xA9", 0, 0);
		CHECK(json_is(&activity, HEAD ASSETS TAIL), "a line of 1 character (1 or 2 bytes) is left out");
		activity = activity_of("\x01\x02\x03Z", "\xC3\xA9\xC3\xA9", 0, 0);
		CHECK(json_is(&activity, HEAD "\"state\":\"\xC3\xA9\xC3\xA9\"," ASSETS TAIL),
			"control characters do not count; 2 characters of 4 bytes do");
	}
	CASE("fits")
	{
		/* (room for all of it: a fault writing past 40 is seen, not a crash) */
		char json[512];
		int index;

		memset(json, 'x', sizeof(json));
		activity = activity_of("Team Slayer on Blood Gulch", "Guven's Slayer", 14, 128);
		CHECK(!p2p_discord_activity_json(json, 40, 7, 1234, &activity), "too long: nothing to send");
		for (index = 40; index < (int)sizeof(json); index++)
			CHECK(json[index] == 'x', "nothing written past its size (%d)", index);
		CHECK(!p2p_discord_activity_json(json, 0, 7, 1234, &activity), "no room at all");
	}
	CASE("timer")
	{
		memset(&discord, 0, sizeof(discord));
		p2p_discord_set_presence("In Menus", "", 0, 0, 10, FALSE, 1000);
		CHECK(discord.changed && discord.presence.timer_time == 990, "started 10 seconds ago");
		discord.changed = 0;
		p2p_discord_set_presence("In Menus", "", 0, 0, 10, FALSE, 1000 + TIMER_SLACK_SECONDS);
		CHECK(!discord.changed && discord.presence.timer_time == 990, "a timer within the slack is not sent");
		p2p_discord_set_presence("In Menus", "", 0, 0, 10, FALSE, 1000 + TIMER_SLACK_SECONDS + 1);
		CHECK(discord.changed && discord.presence.timer_time == 994, "a timer moved further is");
		discord.changed = 0;
		p2p_discord_set_presence("In Menus", "", 0, 0, 120, TRUE, 1000);
		CHECK(discord.changed && discord.presence.timer_time == 1120 && discord.presence.counting_down,
			"counting down: its end");
		discord.changed = 0;
		p2p_discord_set_presence("In Menus", "", 0, 0, -1, TRUE, 1000);
		CHECK(discord.changed && !discord.presence.timer_time, "no timer");
		discord.changed = 0;
		p2p_discord_set_presence("In Menus", "", 0, 0, -1, TRUE, 5000);
		CHECK(!discord.changed, "still none");
		p2p_discord_set_presence("In Menus", "", 1, 16, -1, TRUE, 5000);
		CHECK(discord.changed, "the players changed");
		discord.changed = 0;
		p2p_discord_set_presence("In Lobby", "", 1, 16, -1, TRUE, 5000);
		CHECK(discord.changed && !strcmp(discord.presence.details, "In Lobby"), "a line changed");
	}
	CASE("session")
	{
		XNKID id = { { 0, 1, 2, 3, 4, 5, 6, 7 } };
		XNKEY key = { { 0 } };

		p2p_discord_set_presence("In Lobby", "Team Slayer", 2, 16, -1, FALSE, 1000);
		XNetRegisterKey(&id, &key);
		discord.hosting = 1;
		strcpy(discord.secret, "test-invite");
		send_activity();
		CHECK(strstr(sent_activity, "\"id\":\"0001020304050607\"") &&
			strstr(sent_activity, "\"join\":\"test-invite\""), "host advertises the session and invite");

		XNetUnregisterKey(&id);
		discord.hosting = 0;
		send_activity();
		CHECK(!strstr(sent_activity, "\"party\""), "no registered session, no party");

		XNetRegisterKey(&id, &key);
		send_activity();
		CHECK(strstr(sent_activity, "\"id\":\"0001020304050607\"") &&
			!strstr(sent_activity, "\"secrets\""), "guest shares the party ID only");
		id.ab[7]++;
		XNetRegisterKey(&id, &key);
		send_activity();
		CHECK(strstr(sent_activity, "\"id\":\"0001020304050608\""), "joining another party replaces its ID");
	}
	CASE("hidden")
	{
		XNKID id = { { 0, 1, 2, 3, 4, 5, 6, 7 } };
		XNKEY key = { { 0 } };

		/* (the game's presence shows no players with the server hidden) */
		p2p_discord_set_presence("Team Slayer on Blood Gulch", "Multiplayer", 0, 0, -1, FALSE, 1000);
		XNetRegisterKey(&id, &key);
		discord.hosting = 1;
		discord.player_count = 3;
		discord.maximum_player_count = 16;
		strcpy(discord.secret, "test-invite");
		send_activity();
		CHECK(strstr(sent_activity, "\"join\":\"test-invite\"") && strstr(sent_activity, "\"size\":[3,16]"),
			"shown: the host's invite, with the tunnel's players");
		show_server = 0;
		send_activity();
		CHECK(!strstr(sent_activity, "\"party\"") && !strstr(sent_activity, "\"secrets\"") &&
			!strstr(sent_activity, "test-invite") && strstr(sent_activity, "\"state\":\"Multiplayer\""),
			"hidden: no party and no invite, the lines kept");
		show_server = 1;
	}
	CASE("restart")
	{
		CHECK(presence_phase_seconds(2, "a30", 1000) == 0, "new level");
		discord_presence_globals.updated = TRUE;
		CHECK(presence_phase_seconds(2, "a30", 61000) == 60, "continuing the level");
		discord_presence_level_restarted();
		CHECK(presence_phase_seconds(2, "a30", 62000) == 0, "restarting the same level resets the timer");
		discord_presence_globals.updated = TRUE;
		CHECK(presence_phase_seconds(2, "a30", 67000) == 5, "time since restart");
	}
	CASE("utf8")
	{
		static const wchar_t wide[] = { 'A', 0xE9, 0x20AC, 0x01, 0xD800, 0x7F, 'z', 0 };

		text[0] = 0;
		text_add_wide(text, sizeof(text), wide, 16);
		CHECK(!strcmp(text, "A\xC3\xA9\xE2\x82\xAC" "z"), "UTF-8, control characters and surrogates left out");
		text[0] = 0;
		text_add_wide(text, sizeof(text), wide, 2);
		CHECK(!strcmp(text, "A\xC3\xA9"), "up to count characters");
		text[0] = 0;
		text_add_wide(text, 4, wide, 16);
		CHECK(!strcmp(text, "A\xC3\xA9"), "whole characters only, at the end of room");
		text[0] = 0;
		text_add(text, 3, "a\xC3\xA9");
		CHECK(!strcmp(text, "a"), "a character that does not fit is left out whole");
		text[0] = 0;
		text_add(text, sizeof(text), "b\xE2\x82");
		CHECK(!strcmp(text, "b"), "a character cut short is left out");
	}
	return 0;
}
