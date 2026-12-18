/*
CHAT_HUD_MESSAGES.C

With the touch controls the text chat's lines share the top left with the
HUD's messages (the kill feed, a race's laps). network_chat.c's
chat_clear_of_hud_messages puts them under the messages drawn now.
*/

#include <stdio.h>
#include <string.h>

typedef unsigned char boolean;
enum { FALSE, TRUE, NONE = -1 };
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static int failed;
#define CHECK(condition, message) do { if (!(condition)) { printf("%s\n", message); failed = 1; } } while (0)

static short messages_bottom;
#define hud_messaging_port_bottom() messages_bottom

#include "config.inc"
#include "under_test.inc"

enum { EDGE = 95, LINE = 20 };

static void place(short bottom, boolean typing, short *edge, short *rows)
{
	messages_bottom = bottom;
	*edge = EDGE;
	*rows = CHAT_LINES_SHOWN_ANDROID;
	chat_clear_of_hud_messages(edge, rows, LINE, typing);
}

int main(int count, char **arguments)
{
	char const *name = count > 1 ? arguments[1] : "";
	short edge, rows;

	if (!strcmp(name, "no-messages"))
	{
		place(NONE, FALSE, &edge, &rows);
		CHECK(edge == EDGE && rows == CHAT_LINES_SHOWN_ANDROID, "moved with no message drawn");
		place(EDGE - 10, FALSE, &edge, &rows);
		CHECK(edge == EDGE && rows == CHAT_LINES_SHOWN_ANDROID, "moved by messages above its place");
	}
	else if (!strcmp(name, "under-them"))
	{
		place(EDGE + LINE, FALSE, &edge, &rows);
		CHECK(edge == EDGE + LINE, "not under the one message");
		CHECK(rows == CHAT_LINES_SHOWN_ANDROID - 1, "a row over the controls");
		place(EDGE + LINE + 1, FALSE, &edge, &rows);
		CHECK(edge == EDGE + LINE + 1 && rows == CHAT_LINES_SHOWN_ANDROID - 2, "a part of a row not counted");
	}
	else if (!strcmp(name, "never-none"))
	{
		place(EDGE + 4 * LINE, FALSE, &edge, &rows);
		CHECK(edge == EDGE + 4 * LINE && rows == CHAT_LINES_SHOWN_ANDROID_LEAST, "a full feed leaves the chat no row");
	}
	else if (!strcmp(name, "typing"))
	{
		place(EDGE + 2 * LINE, TRUE, &edge, &rows);
		CHECK(edge == EDGE + 2 * LINE && rows == CHAT_LINES_SHOWN_ANDROID, "rows lost while typing");
	}
	else
		return 3;
	return failed;
}
