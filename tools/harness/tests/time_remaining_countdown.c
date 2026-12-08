#include "harness.h"

#include <stdarg.h>
#include <wchar.h>

/* game_engine.c's countdown of a time limit's end
(game_engine_update_time_remaining): each local player's HUD messages get
20:00, 15:00, 10:00, each minute from 5:00 to 1:00 and :30, then a line a second from :05, from the game time this
machine has, as the player's setting says */

#define TICKS_PER_SECOND 30
#define NUMBEROF(array) ((long)(sizeof(array) / sizeof((array)[0])))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define PLAYERS 4
#define LINES 64

struct player_datum
{
	short local_player_index;
};
struct data_iterator
{
	long index;
};
struct game_variant_options
{
	short time_limit;
};
static struct
{
	long postgame_state;
} game_engine_globals;

static struct player_datum people[PLAYERS];
static int people_count;
static struct data_array *player_data;
static struct game_variant_options options;
static long now_ticks;
/* (display.time_remaining's default: on) */
static boolean infection, setting = TRUE, string_list_loaded = TRUE;
static long infection_ticks;

/* (each line printed: its local player, the game time and its text) */
static struct
{
	short local_player_index;
	long time;
	char text[64];
} lines[LINES];
static int line_count;

/* a wide formatter of what the code formats (%s, %d), the same on every
runtime: swprintf's %s is a narrow string on glibc and a wide one on MSVC */
static void usnprintf(wchar_t *buffer, long size, wchar_t const *format, ...)
{
	va_list arguments;
	long used = 0;

	va_start(arguments, format);
	for (; *format && used + 1 < size; format++)
	{
		if (format[0] == L'%' && format[1] == L's')
		{
			wchar_t const *text = va_arg(arguments, wchar_t const *);

			while (*text && used + 1 < size)
				buffer[used++] = *text++;
			format++;
		}
		else if (format[0] == L'%' && format[1] == L'd')
		{
			char digits[16];
			int index;

			snprintf(digits, sizeof(digits), "%ld", va_arg(arguments, long));
			for (index = 0; digits[index] && used + 1 < size; index++)
				buffer[used++] = digits[index];
			format++;
		}
		else
			buffer[used++] = *format;
	}
	buffer[used] = 0;
	va_end(arguments);
}

static boolean infection_enabled(void) { return infection; }
static long infection_remaining_ticks(void) { return infection_ticks; }
static struct game_variant_options *game_variant_options_get(void) { return &options; }
static long game_time_get(void) { return now_ticks; }
static int config_boolean(const char *name)
{
	CHECK(!strcmp(name, "display.time_remaining"), "%s read", name);
	return setting;
}
/* (its group, 'ustr', left out: a constant of four characters) */
#define tag_loaded(group, name) string_list_loaded_named(name)
static long string_list_loaded_named(const char *name)
{
	CHECK(!strcmp(name, "ui\\multiplayer_game_text"), "%s looked up", name);
	return string_list_loaded ? 7 : NONE;
}
static wchar_t *unicode_string_list_get_string(long tag_index, short string_index)
{
	CHECK(tag_index == 7 && string_index == 189, "string %d of %ld read", string_index, tag_index);
	return L" Remaining";
}
static void data_iterator_new(struct data_iterator *iterator, struct data_array *data)
{
	iterator->index = NONE;
}
static void *data_iterator_next(struct data_iterator *iterator)
{
	if (++iterator->index >= people_count)
		return NULL;
	return &people[iterator->index];
}
static void hud_print_message(short local_player_index, wchar_t const *message)
{
	int index;

	CHECK(local_player_index >= 0 && local_player_index < 4, "a line for local player %d", local_player_index);
	CHECK(line_count < LINES, "more than %d lines", LINES);
	lines[line_count].local_player_index = local_player_index;
	lines[line_count].time = now_ticks;
	for (index = 0; message[index] && index < 63; index++)
		lines[line_count].text[index] = (char)message[index];
	lines[line_count].text[index] = 0;
	line_count++;
}

#include "under_test.inc"

static void add(short local_player_index)
{
	people[people_count++].local_player_index = local_player_index;
}

/* the game's ticks from one time to another, a step at a time (a client
catching up runs several at once) */
static void play(long from, long to, long step)
{
	for (now_ticks = from; now_ticks <= to; now_ticks += step)
		game_engine_update_time_remaining();
}

/* the lines one local player got for a game that ends at end_ticks: one for
each of seconds (the seconds left, in order), at that many seconds left to
the tick, " :05 Remaining" or "5:00 Remaining" */
static void check_lines(short local_player_index, long end_ticks, long const *seconds, int count)
{
	int found = 0;
	int index;

	for (index = 0; index < line_count; index++)
	{
		char expected[64];
		long second;

		if (lines[index].local_player_index != local_player_index)
			continue;
		CHECK(found < count, "local player %d got a line past %d: \"%s\"", local_player_index, count,
			lines[index].text);
		second = seconds[found];
		if (second >= 60)
			snprintf(expected, sizeof(expected), "%ld:%02ld Remaining", second / 60, second % 60);
		else
			snprintf(expected, sizeof(expected), " :%02ld Remaining", second);
		CHECK(!strcmp(lines[index].text, expected), "line %d was \"%s\", not \"%s\"", found, lines[index].text, expected);
		CHECK(lines[index].time == end_ticks - second * TICKS_PER_SECOND,
			"\"%s\" at tick %ld, not with %ld seconds left (%ld)", lines[index].text, lines[index].time, second,
			end_ticks - second * TICKS_PER_SECOND);
		found++;
	}
	CHECK(found == count, "local player %d got %d lines, not %d", local_player_index, found, count);
}

/* the last five seconds, then the lines a game is long enough for */
static long const last_five[] = { 5, 4, 3, 2, 1 };
static long const from_thirty[] = { 30, 5, 4, 3, 2, 1 };
static long const from_five_minutes[] = { 300, 240, 180, 120, 60, 30, 5, 4, 3, 2, 1 };
static long const from_twenty_minutes[] = { 1200, 900, 600, 300, 240, 180, 120, 60, 30, 5, 4, 3, 2, 1 };

int main(int argc, char **argv)
{
	const char *case_name = argv[1];

	game_engine_globals.postgame_state = game_engine_mode_active;
	options.time_limit = 1;

	CASE("counts-down")
	{
		/* a one-minute game (its first second only noted: no 1:00): two
		players of this machine (split screen) and one of another, the
		countdown for each local one */
		add(0);
		add(NONE);
		add(1);
		play(0, 1800, 1);
		check_lines(0, 1800, from_thirty, 6);
		check_lines(1, 1800, from_thirty, 6);
		CHECK(line_count == 12, "%d lines", line_count);
	}
	CASE("setting-off")
	{
		/* the player's own setting off: no lines */
		setting = FALSE;
		add(0);
		play(0, 1800, 1);
		CHECK(line_count == 0, "%d lines with the setting off", line_count);
	}
	CASE("no-time-limit")
	{
		options.time_limit = 0;
		add(0);
		play(0, 3 * 1800, 1);
		CHECK(line_count == 0, "%d lines without a time limit", line_count);
	}
	CASE("longer-game")
	{
		/* a ten-minute game: each minute from 5:00 to 1:00, :30, then its
		last five seconds */
		options.time_limit = 10;
		add(0);
		play(0, 18000, 1);
		check_lines(0, 18000, from_five_minutes, 11);
	}
	CASE("long-game")
	{
		/* a thirty-minute game: 20:00, 15:00 and 10:00 too */
		options.time_limit = 30;
		add(0);
		play(0, 54000, 1);
		check_lines(0, 54000, from_twenty_minutes, 14);
	}
	CASE("client-steps")
	{
		/* a client running ticks three at a time: still each line once,
		though not always on its second's own tick */
		add(0);
		play(0, 1800, 3);
		CHECK(line_count == 6, "%d lines", line_count);
		CHECK(!strcmp(lines[0].text, " :30 Remaining") && !strcmp(lines[5].text, " :01 Remaining"),
			"\"%s\" to \"%s\"", lines[0].text, lines[5].text);
	}
	CASE("joined-late")
	{
		/* a player joining in progress with five seconds left: the first
		second seen only noted, then :04 down */
		add(0);
		play(1800 - 5 * 30, 1800, 1);
		check_lines(0, 1800, last_five + 1, 4);
	}
	CASE("game-over-early")
	{
		/* the score to win reached with three seconds left: no lines after */
		add(0);
		play(0, 1800 - 3 * 30, 1);
		CHECK(line_count == 4, "%d lines before the game ended", line_count);
		game_engine_globals.postgame_state = game_engine_mode_postgame_delay;
		play(1800 - 3 * 30 + 1, 1800, 1);
		CHECK(line_count == 4, "%d lines once the game was over", line_count);
	}
	CASE("next-game")
	{
		/* the next game's clock starting again: its own countdown, nothing
		when the time goes back */
		add(0);
		play(0, 1800, 1);
		line_count = 0;
		play(0, 1800, 1);
		check_lines(0, 1800, from_thirty, 6);
	}
	CASE("infection")
	{
		/* Infection's round counts its own time left (twenty seconds of it) */
		infection = TRUE;
		add(0);
		for (infection_ticks = 600; infection_ticks >= 0; infection_ticks--)
		{
			now_ticks = 600 - infection_ticks;
			game_engine_update_time_remaining();
		}
		check_lines(0, 600, last_five, 5);
	}
	CASE("no-strings")
	{
		/* without the text tag: the time alone */
		string_list_loaded = FALSE;
		add(0);
		play(1650, 1650 + 30, 1);
		CHECK(line_count == 1 && !strcmp(lines[0].text, " :04"), "\"%s\"", line_count ? lines[0].text : "");
	}

	return 0;
}
