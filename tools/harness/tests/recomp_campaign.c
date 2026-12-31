/*
RECOMP_CAMPAIGN.C

Drive the campaign observer with the game's local player, tick and load
notifications. The fake launcher records award numbers and board times.
*/

#include "harness.h"
#include "cheats.h"
#include "recomp_events.h"
#include "recomp_achievements.h"
#include "sha256.h"

#define NUMBEROF(a) (sizeof(a)/sizeof((a)[0]))
#define VALID_INDEX(i, max) ((i) >= 0 && (unsigned)(i) < (max))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define TICKS_PER_SECOND 30

enum { _game_difficulty_level_easy, _game_difficulty_level_normal, _game_difficulty_level_hard,
	_game_difficulty_level_impossible, NUMBER_OF_GAME_DIFFICULTY_LEVELS };
enum { _game_connection_local, _scenario_type_solo = 0 };
static struct { int type; } scenario, *global_scenario = &scenario;
static int level, difficulty, count, player_spawn_count, profile[2] = { 11, 12 }, player[4] = { NONE, 20, NONE, 21 };
static int connection, mcc, ce, engine, clock_tick, mods, script, read_failed;
static int enabled = 1, managed = 1, session = 1, server, frames, diagnostics, starts, unlock;
static real speed = 1;
struct cheat_globals cheat;
boolean rider_ejection = TRUE, player_autoaim_flag = TRUE, player_magnetism_flag = TRUE;
static int riding;
static boolean vehicle_riding_enabled(void) { return riding; }
static const char *diagnostic = "";
static unsigned char cache[1024];
static int awards[32], messages, time_ms, board;

static unsigned long changes;
#define config_changes() changes
#define config_boolean(key) (!strcmp(key, "game.recomp_achievements") ? enabled : \
	!strcmp(key, "game.unlock_all_levels") ? unlock : !strcmp(key, diagnostic))
#define config_real(key) 0
#define config_integer(key) 0
#define halo_advanced_decal_debug_mode() (!strcmp(diagnostic, "debug.advanced_decals"))
#define config_string(key) (!strcmp(key, diagnostic) ? "test" : "")
#define halo_server_mode() server
#define recomplauncher_managed() managed
#define system_milliseconds() 0
#define error(...) diagnostics++
#define game_connection() connection
#define game_engine_running() engine
static short main_get_current_solo_level(void) { return level; }
#define mcc_cache_tags_loaded() mcc
#define custom_edition_cache_tags_loaded() ce
#define game_time_get() clock_tick
#define game_in_progress() TRUE
#define game_time_get_speed() speed
#define game_difficulty_level_get() difficulty
#define port_mods_played() mods
#define hs_runtime_port_executing_script_type() script
static short local_player_get_next(short after)
{
	if (after == NONE && player_spawn_count >= 1)
		return 1;
	return after == 1 && player_spawn_count == 2 ? 3 : NONE;
}
#define local_player_count() count
#define local_player_get_player_index(i) player[i]
#define player_ui_get_active_player_profile_index(i) profile[i]
#define SwitchToThread() ((void)0)

static void cache_file_read(long tag, long offset, long size, void *data, boolean *done, boolean blocking)
{
	CHECK(offset == 0 && size == 512, "unexpected cache read");
	memcpy(data, cache, size);
	*done = read_failed ? 2 : TRUE;
}

int recomp_events_start(void) { starts++; return session; }
int recomp_events_frame(unsigned int ms) { frames++; return session; }
void recomp_events_stop(void) {}
void recomp_events_send(int id, int value)
{
	if (value)
	{
		CHECK(!time_ms, "duplicate time");
		time_ms = value;
		board = id;
	}
	else
	{
		CHECK(messages < 32, "too many messages");
		awards[messages++] = id;
	}
}

#include "observer.inc"

static void begin(int players, int tier)
{
	recomp_map_unloaded();
	campaign.identified = campaign.verified = TRUE;
	campaign.level = level;
	count = 0;
	player_spawn_count = players;
	difficulty = tier;
	clock_tick = 0;
	messages = board = time_ms = 0;
	recomp_begin();
	count = players;
}

static void win(void)
{
	recomp_game_won();
	recomp_tick();
	recomp_tick();
	recomp_finish(level);
	recomp_finish(level);
}

static void release(long who, int slot)
{
	recomp_in_hand(who, 404, slot);
	recomp_grenade(who, 404);
}

#define EXPECT(...) do { int want[] = {__VA_ARGS__}; \
	CHECK(messages == (int)NUMBEROF(want) && !memcmp(awards, want, sizeof(want)), \
	"expected " #__VA_ARGS__ ", got %d messages", messages); } while (0)

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	int i;

	CASE("gates")
	{
		for (i = 0; i < 8; i++)
		{
			enabled = i & 1;
			managed = i & 2;
			session = (i & 4) != 0;
			frames = starts = 0;
			recomp_start();
			recomp_frame();
			CHECK(frames == (i == 7) && starts == ((i & 3) == 3), "off starts a channel");
			recomp_stop();
		}
		server = 1;
		recomp_start();
		server = 0;
		{
			static const char *modes[] =
			{
				"debug.test_input", "debug.null_renderer", "debug.gpu_skip_vertex_shaders",
				"debug.gpu_debug_expression", "debug.gpu_debug_texture0", "debug.gpu_debug_flat",
				"debug.advanced_decals"
			};

			for (i = 0; i < (int)NUMBEROF(modes); i++)
			{
				diagnostic = modes[i];
				recomp_start();
				CHECK(!reporting && starts == 1, "%s opened a session", diagnostic);
			}
		}
		diagnostic = "";
		recomp_start();
		begin(1, 3);
		enabled = 0;
		changes++;
		recomp_frame();
		win();
		CHECK(!reporting && !messages && !board, "disabled while playing");
		return 0;
	}

	recomp_start();
	CASE("story")
	{
		for (level = 0; level < 10; level++)
		{
			begin(1, 0);
			win();
			EXPECT(1 + level);
			CHECK(!time_ms, "Easy board");
			begin(1, 3);
			win();
			EXPECT(1 + level, 11, 21 + level, 53, 54);
			CHECK(time_ms == 33 && board == level + 1, "wrong board");
		}
	}
	CASE("difficulty")
	{
		begin(1, 1);
		win();
		EXPECT(1);
		begin(1, 2);
		win();
		EXPECT(1, 11, 53);
		begin(1, 3);
		difficulty = 0;
		recomp_tick();
		difficulty = 3;
		win();
		EXPECT(-2, 1);
		CHECK(!board, "changed difficulty");
	}
	CASE("pair")
	{
		begin(2, 2);
		release(20, 0);
		release(21, 1);
		win();
		EXPECT(1, 41, 42, 43);
		CHECK(!board, "pair board");
		begin(2, 1);
		release(20, 0);
		release(20, 1);
		win();
		EXPECT(1, 41);
		begin(2, 3);
		release(21, 0);
		release(20, 0);
		win();
		EXPECT(1, 41, 42);
		begin(2, 3);
		release(20, 1);
		release(21, 0);
		recomp_loaded(FALSE);
		win();
		EXPECT(-1, 1, 41, 42);
		begin(2, 0);
		win();
		EXPECT(1, 41);
		begin(2, 2);
		profile[1]++;
		win();
		CHECK(!messages, "second profile changed");
	}
	CASE("throws")
	{
		begin(1, 1);
		release(20, 1);
		release(20, 0);
		win();
		EXPECT(1, 52);
		begin(1, 3);
		release(44, 0);
		recomp_in_hand(20, 404, 1);
		win();
		EXPECT(1, 11, 21, 53, 54);
		begin(1, 3);
		release(20, 1);
		win();
		EXPECT(1, 11, 21, 54);
		begin(1, 3);
		recomp_in_hand(20, 404, 0);
		recomp_grenade(20, 405);
		win();
		EXPECT(-2, 1);
	}
	CASE("restore")
	{
		begin(1, 1);
		recomp_tick();
		recomp_loaded(FALSE);
		win();
		EXPECT(-1, 1, 51);
		begin(1, 3);
		recomp_loaded(TRUE);
		recomp_loaded(FALSE);
		win();
		EXPECT(-1, -1, 1, 11, 21);
		CHECK(!time_ms, "resumed time");
		begin(1, 3);
		recomp_abandon();
		recomp_loaded(FALSE);
		win();
		CHECK(!messages, "save and quit");
		begin(1, 3);
		recomp_loaded(FALSE);
		win();
		EXPECT(-1, 1, 11, 21, 51);
	}
	CASE("skip")
	{
		begin(1, 3);
		for (i = 0; i < 29; i++)
			recomp_tick();
		recomp_skip(TRUE);
		recomp_loaded(FALSE);
		recomp_skip(FALSE);
		win();
		EXPECT(1, 11, 21, 53, 54);
		CHECK(time_ms == 1000, "skip reset the clock");
		begin(1, 1);
		release(20, 0);
		recomp_skip(TRUE);
		recomp_loaded(FALSE);
		recomp_skip(FALSE);
		release(20, 1);
		win();
		EXPECT(1, 52);
	}
	CASE("death")
	{
		begin(1, 3);
		recomp_player_died(20);
		win();
		EXPECT(1, 11, 21, 53);
		CHECK(!board, "death counted as clean");
		begin(1, 3);
		recomp_player_died(20);
		recomp_loaded(FALSE);
		win();
		EXPECT(-1, 1, 11, 21, 51);
		begin(1, 3);
		recomp_player_died(41);
		win();
		CHECK(board, "unrelated death");
	}
	CASE("timing")
	{
		int cadence;

		for (cadence = 1; cadence <= 8; cadence *= 2)
		{
			begin(1, 3);
			for (i = 0; i < 1800; i++)
			{
				if (!(i % cadence))
					recomp_frame();
				recomp_tick();
			}
			for (i = 0; i < 80; i++)
				recomp_frame();
			win();
			CHECK(time_ms == 60033, "frame cadence or pause changed time");
		}
		begin(1, 3);
		attempt.ticks = ~0ULL;
		win();
		CHECK(!board, "time overflow");
		begin(1, 3);
		recomp_game_won();
		recomp_finish(level);
		CHECK(!messages && !board, "no winning tick");
	}
	CASE("identity")
	{
		struct campaign_map map = {1024, "5f70bf18a086007016e948b04aed3b82103a36bea41755b6cddfaf10ace3c6ef", NULL};

		CHECK(verified_map(&map, cache + 512, 512, 500, 1024), "valid sectors");
		cache[1]++;
		CHECK(!verified_map(&map, cache + 512, 512, 500, 1024), "changed resource");
		cache[1]--;
		read_failed = 1;
		CHECK(!verified_map(&map, cache + 512, 512, 500, 1024), "read failed");
		recomp_map_loaded(cache + 512, 512, 500, 1024);
		CHECK(!campaign.identified, "name alone");
		begin(1, 3);
		recomp_map_modified();
		recomp_begin();
		win();
		EXPECT(-2, 1);
		begin(1, 3);
		win();
		EXPECT(1);
		CHECK(!board, "Casual did not survive a map change");
	}
	CASE("ineligible")
	{
		for (i = 0; i < 10; i++)
		{
			begin(1, 3);
			switch (i)
			{
			case 0: mcc = 1; break;
			case 1: ce = 1; break;
			case 2: engine = 1; break;
			case 3: connection = 1; break;
			case 4: connection = 2; break;
			case 5: script = NONE; break;
			case 6: recomp_map_unloaded(); break;
			case 7: player[1]++; break;
			case 8: count = 2; break;
			case 9: scenario.type = 1; break;
			}
			win();
			CHECK(!messages && !board, "case %d received credit", i);
			mcc = ce = engine = connection = script = scenario.type = 0;
		}
		begin(1, 3);
		win();
		CHECK(board, "return to campaign");
		begin(1, 3);
		speed = 2;
		win();
		EXPECT(-2, 1);
	}
	CASE("riding")
	{
		riding = 1;
		begin(1, 3);
		riding = 0;
		win();
		EXPECT(-2, 1);
		CHECK(!board, "vehicle riding at the start");
		recomp_stop();
		recomp_start();
		begin(1, 3);
		recomp_loaded(TRUE);
		riding = 1;
		win();
		EXPECT(-1, -2, 1);
	}
	CASE("cheats")
	{
		recomp_intervention();
		cheat.deathless_player = TRUE;
		session = _recomp_new_session;
		recomp_frame();
		begin(1, 3);
		win();
		EXPECT(-2, 1);
		CHECK(!board, "cheat carried over to a new session");
		cheat.deathless_player = FALSE;
		cheat.controller_enabled = TRUE;
		recomp_stop();
		recomp_start();
		begin(1, 3);
		win();
		CHECK(board, "merely binding a button");
		begin(1, 3);
		cheat.deathless_player = TRUE;
		recomp_tick();
		cheat.deathless_player = FALSE;
		win();
		CHECK(board, "temporary invulnerability from a campaign script");
		rider_ejection = FALSE;
		begin(1, 3);
		win();
		EXPECT(-2, 1);
	}
	CASE("session")
	{
		begin(1, 3);
		recomp_intervention();
		recomp_intervention();
		win();
		EXPECT(-2, 1);
		begin(1, 3);
		recomp_tick();
		recomp_player_died(20);
		session = _recomp_new_session;
		recomp_frame();
		win();
		CHECK(!messages && !board && !casual, "attempt leaked to another account");
		/* (Restart Mission rebuilds the players without reading the map again) */
		session = _recomp_active;
		recomp_abandon();
		recomp_begin();
		win();
		EXPECT(1, 11, 21, 53, 54);
		CHECK(time_ms == 33 && board == 1, "new account's first complete attempt");
		begin(1, 3);
		session = _recomp_failed;
		recomp_frame();
		recomp_frame();
		win();
		CHECK(!messages && !board && diagnostics == 1, "failed session");
	}
	return 0;
}
