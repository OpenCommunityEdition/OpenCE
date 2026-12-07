/*
DISCORD_PRESENCE.C (test)
*/

#include "harness.h"
#include "definitions.inc"

static struct
{
	struct p2p_discord_activity presence;
	int changed;
} discord;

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
