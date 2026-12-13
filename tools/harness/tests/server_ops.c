/*
SERVER_OPS.C (test)

The real OP list, codes and chat words of port/linux/game/server_commands.c:
which lines of ops.txt count, who is an OP, how a code is made and kept, and
what an OP's chat line asks of the server. test_server_ops.py takes the
constants and the structure (config.inc) and the code (under_test.inc).
*/

#include "harness.h"

#include <ctype.h>

/* (as the game's: either case the same) */
static int csstrcasecmp(char const *first, char const *second)
{
	while (*first && tolower((unsigned char)*first) == tolower((unsigned char)*second))
	{
		first++;
		second++;
	}
	return tolower((unsigned char)*first) - tolower((unsigned char)*second);
}

/* (a stand-in for SHA-256: the text it was given, as the digest's first
bytes, so that what is hashed can be read back from the hash) */
static char hashed[64];

static void p2p_sha256(const void *data, int size, unsigned char *digest)
{
	memset(digest, 0, 32);
	memcpy(digest, data, (size_t)(size < 32 ? size : 32));
	snprintf(hashed, sizeof(hashed), "%.*s", size, (char const *)data);
}

#include "config.inc"
#include "under_test.inc"

#define HASH "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

/* the bytes op_code_make draws, in turn */
static unsigned char const *draws;
static long drawn;

static unsigned char const *next_draw(void)
{
	return &draws[drawn++];
}

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";
	char line[512];
	struct server_op op;

	/* a line is a hash of its exact length, and a name if it has one */
	CASE("parse")
	{
		CHECK(op_parse_line(HASH "\tGuven", &op), "a whole line was refused");
		CHECK(!strcmp(op.code_hash, HASH) && !strcmp(op.name, "Guven"), "%s, %s", op.code_hash, op.name);
		CHECK(op_parse_line(HASH, &op), "a line with no name was refused");
		CHECK(!op.name[0], "a name from nowhere: %s", op.name);
		CHECK(op_parse_line(HASH "\tA very long name indeed", &op), "a long name was refused");
		CHECK(strlen(op.name) < sizeof(op.name), "the name overran");
		CHECK(!op_parse_line("", &op), "an empty line is an OP");
		CHECK(!op_parse_line("\tGuven", &op), "a name alone is an OP");
		CHECK(!op_parse_line("0123456789abcdef0123456789abcdef\tGuven", &op), "half a hash is an OP");
		CHECK(!op_parse_line(HASH "0\tGuven", &op), "a longer hash is an OP");
		CHECK(!op_parse_line(HASH " Guven", &op), "a line with no tab is an OP");
		CHECK(!op_parse_line("0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF", &op),
			"capitals are an OP's");
		CHECK(!op_parse_line("# " HASH, &op), "a comment is an OP");
		return 0;
	}
	/* an OP is found by a whole hash, and no hash is nobody's; by name in
	either case */
	CASE("find")
	{
		struct server_op ops[2];

		memset(ops, 0, sizeof(ops));
		snprintf(ops[0].code_hash, sizeof(ops[0].code_hash), "%s", HASH);
		snprintf(ops[0].name, sizeof(ops[0].name), "%s", "Guven");
		snprintf(ops[1].code_hash, sizeof(ops[1].code_hash), "%s",
			"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
		snprintf(ops[1].name, sizeof(ops[1].name), "%s", "Chester");
		CHECK(op_find(ops, 2, HASH) == 0, "the first not found");
		CHECK(op_find(ops, 2, "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff") == 1, "the last not found");
		CHECK(op_find(ops, 1, "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff") == NONE,
			"one past the list found");
		CHECK(op_find(ops, 2, "0123456789abcdef") == NONE, "the start of a hash found");
		CHECK(op_find(ops, 2, "") == NONE, "no hash is an OP's");
		CHECK(op_find(ops, 2, NULL) == NONE, "no hash is an OP's");
		CHECK(op_find_name(ops, 2, "guven") == 0, "a name in another case not found");
		CHECK(op_find_name(ops, 2, "Chester") == 1, "the last name not found");
		CHECK(op_find_name(ops, 2, "Gu") == NONE, "the start of a name found");
		CHECK(op_find_name(ops, 2, "") == NONE, "no name found");
		memset(ops, 0, sizeof(ops));
		CHECK(op_find(ops, 2, "") == NONE, "no hash matches an empty entry");
		CHECK(op_find_name(ops, 2, "") == NONE, "no name matches an empty entry");
		return 0;
	}
	/* a code: its length, of the letters only, each byte at or past the
	largest multiple of the letters' count drawn again */
	CASE("code-make")
	{
		static unsigned char const bytes[] = { 0, 30, 31, 247, 248, 255, 1, 2, 3, 4, 5, 6, 7 };
		long letters = (long)sizeof(OP_CODE_LETTERS) - 1;
		char code[OP_CODE_LENGTH + 1];
		long index;

		draws = bytes;
		drawn = 0;
		op_code_make(code, next_draw);
		CHECK((long)strlen(code) == OP_CODE_LENGTH, "%s", code);
		CHECK(drawn == OP_CODE_LENGTH + 2, "%ld bytes drawn: 248 and 255 not drawn again", drawn);
		CHECK(code[0] == OP_CODE_LETTERS[0] && code[1] == OP_CODE_LETTERS[30] && code[2] == OP_CODE_LETTERS[0],
			"%s", code);
		CHECK(code[3] == OP_CODE_LETTERS[247 % letters] && code[4] == OP_CODE_LETTERS[1], "%s", code);
		for (index = 0; code[index]; index++)
			CHECK(strchr(OP_CODE_LETTERS, code[index]) != NULL, "%c is no letter of a code", code[index]);
		CHECK(!strpbrk(OP_CODE_LETTERS, "il01oO"), "letters that look like others");
		return 0;
	}
	/* a code as said: hashed in lower case, spaces round it gone; a code of
	another length, or one with more after it, is no code */
	CASE("code-hash")
	{
		char hash[OP_CODE_HASH_SIZE];

		op_code_hash("abcdefghjk", hash);
		CHECK(!strcmp(hashed, "abcdefghjk") && strlen(hash) == OP_CODE_HASH_SIZE - 1, "'%s' '%s'", hashed, hash);
		CHECK(!strncmp(hash, "6162636465666768", 16), "%s", hash);
		hashed[0] = 0;
		op_code_hash("  ABCDEFGHJK  ", hash);
		CHECK(!strcmp(hashed, "abcdefghjk") && hash[0], "said with spaces and capitals: '%s'", hashed);
		op_code_hash("abcdefghj", hash);
		CHECK(!hash[0], "a short code hashed");
		op_code_hash("abcdefghjkm", hash);
		CHECK(!hash[0], "a long code hashed");
		op_code_hash("abcdefghjk more", hash);
		CHECK(!hash[0], "a code with more after it hashed");
		op_code_hash("", hash);
		CHECK(!hash[0], "no code hashed");
		return 0;
	}
	/* "!op", alone or with a code, in either case: the rest after it */
	CASE("login-line")
	{
		char const *code = NULL;

		CHECK(op_login_line("!op abcdefghjk", &code) && !strcmp(code, " abcdefghjk"), "'%s'", code ? code : "");
		CHECK(op_login_line("!OP abc", &code), "in capitals");
		CHECK(op_login_line("!op", &code) && !code[0], "alone");
		CHECK(!op_login_line("!ops", &code), "!ops");
		CHECK(!op_login_line("!opabc", &code), "!opabc");
		CHECK(!op_login_line(" !op abc", &code), "after a space");
		CHECK(!op_login_line("op abc", &code), "without !");
		CHECK(!op_login_line("", &code), "nothing");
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
			"!quit", "!endgame", "!set server.password x", "!op abcdefghjk",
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
