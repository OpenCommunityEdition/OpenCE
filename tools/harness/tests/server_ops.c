/*
SERVER_OPS.C (test)

The real OP list and chat words of port/linux/game/server_commands.c:
which lines of ops.txt count, who is an OP, and what an OP's chat line asks
of the server. test_server_ops.py takes the constants and the structure
(config.inc) and the code (under_test.inc).
*/

#include "harness.h"

#include <ctype.h>

#include "config.inc"
#include "under_test.inc"

#define HARDWARE_ID "0123456789abcdef0123456789abcdef"

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	char line[512];
	struct server_op op;

	/* a line is an id of its exact length, and a name if it has one */
	CASE("parse")
	{
		CHECK(op_parse_line(HARDWARE_ID "\tGuven", &op), "a whole line was refused");
		CHECK(!strcmp(op.hardware_id, HARDWARE_ID) && !strcmp(op.name, "Guven"), "%s, %s", op.hardware_id, op.name);
		CHECK(op_parse_line(HARDWARE_ID, &op), "a line with no name was refused");
		CHECK(!op.name[0], "a name from nowhere: %s", op.name);
		CHECK(op_parse_line(HARDWARE_ID "\tA very long name indeed", &op), "a long name was refused");
		CHECK(strlen(op.name) < sizeof(op.name), "the name overran");
		CHECK(!op_parse_line("", &op), "an empty line is an OP");
		CHECK(!op_parse_line("\tGuven", &op), "a name alone is an OP");
		CHECK(!op_parse_line("0123456789abcdef\tGuven", &op), "half an id is an OP");
		CHECK(!op_parse_line(HARDWARE_ID "0\tGuven", &op), "a longer id is an OP");
		CHECK(!op_parse_line(HARDWARE_ID " Guven", &op), "a line with no tab is an OP");
		CHECK(!op_parse_line("0123456789ABCDEF0123456789ABCDEF", &op), "capitals are an OP's");
		CHECK(!op_parse_line("# 0123456789abcdef0123456789abcdef", &op), "a comment is an OP");
		return 0;
	}
	/* an OP is found by a whole id, and no id is nobody's */
	CASE("find")
	{
		struct server_op ops[2];

		memset(ops, 0, sizeof(ops));
		snprintf(ops[0].hardware_id, sizeof(ops[0].hardware_id), "%s", HARDWARE_ID);
		snprintf(ops[1].hardware_id, sizeof(ops[1].hardware_id), "%s", "ffffffffffffffffffffffffffffffff");
		CHECK(op_find(ops, 2, HARDWARE_ID) == 0, "the first not found");
		CHECK(op_find(ops, 2, "ffffffffffffffffffffffffffffffff") == 1, "the last not found");
		CHECK(op_find(ops, 1, "ffffffffffffffffffffffffffffffff") == NONE, "one past the list found");
		CHECK(op_find(ops, 2, "0123456789abcdef") == NONE, "the start of an id found");
		CHECK(op_find(ops, 2, "") == NONE, "no id is an OP's");
		CHECK(op_find(ops, 2, NULL) == NONE, "no id is an OP's");
		memset(ops, 0, sizeof(ops));
		CHECK(op_find(ops, 2, "") == NONE, "no id matches an empty entry");
		return 0;
	}
	/* the words, to the commands they ask for, the rest after them */
	CASE("chat-words")
	{
		static char const *const expected[][2] =
		{
			{ "!kick Bob", "kick Bob" },
			{ "!ban Bob 1d cheating", "ban Bob 1d cheating" },
			{ "!mute Bob 5", "mute Bob 5" },
			{ "!unmute Bob", "unmute Bob" },
			{ "!next", "sv_map_next" },
			{ "!map bloodgulch ctf", "sv_map bloodgulch ctf" },
			{ "!KICK Bob", "kick Bob" },
			{ "!Map c20:coop", "sv_map c20:coop" },
		};
		size_t index;

		for (index = 0; index < sizeof(expected) / sizeof(expected[0]); index++)
		{
			CHECK(op_chat_line(expected[index][0], line, sizeof(line)), "%s is no command", expected[index][0]);
			CHECK(!strcmp(line, expected[index][1]), "%s asked for %s", expected[index][0], line);
		}
		return 0;
	}
	/* what is not a word of its own is ordinary chat, and only the listed
	commands can be asked for */
	CASE("chat-not-words")
	{
		static char const *const others[] =
		{
			"", "hello", "!", "!kicks Bob", "!mapper", "!nextmap", "kick Bob", " !kick Bob", "sv_stop now", "!sv_stop now",
			"!quit", "!endgame", "!set server.password x",
		};
		size_t index;

		for (index = 0; index < sizeof(others) / sizeof(others[0]); index++)
			CHECK(!op_chat_line(others[index], line, sizeof(line)), "\"%s\" asked for %s", others[index], line);
		return 0;
	}
	/* a long line is cut, and stays the command it was */
	CASE("chat-long")
	{
		char small[8];

		CHECK(op_chat_line("!kick Bob the builder", small, sizeof(small)), "a long line is no command");
		CHECK(!strcmp(small, "kick Bo"), "%s", small);
		return 0;
	}
	fprintf(stderr, "unknown case: %s\n", case_name);
	return 2;
}
