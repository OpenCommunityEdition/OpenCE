/* A dead network co-op player watches their body, then a teammate: the
director's real choice of camera, the real dead camera's start and
coop_spectate.c's real functions, in a fake world of four players. */
#include "harness.h"
#include <float.h>
#include <wchar.h>

#include "constants.inc"
#define MAXIMUM_LOCAL_PLAYERS 4
#define MAXIMUM_NUMBER_OF_LOCAL_PLAYERS 4
#define MAXIMUM_GAMEPADS 4
#define NUMBEROF(a) (sizeof(a) / sizeof((a)[0]))
#define _pi 3.14159265f
#define DEGREES_TO_RADIANS(d) ((d) * _pi / 180.0f)
typedef struct { real yaw, pitch; } real_euler_angles2d;

/* players, by datum index; local player 0 is player 0 */
#define PLAYERS 4
struct player_datum
{
	long unit_index;
	long dead_unit_index;
	struct { short deaths; } statistics;
	struct { short controller_index; } network_player_data;
	wchar_t name[12];
	boolean exists;
};
static struct player_datum players[PLAYERS];
static void *player_data;
struct data_iterator { long datum_index; };
static void data_iterator_new(struct data_iterator *iterator, void *data) { iterator->datum_index = NONE; }
static struct player_datum *data_iterator_next(struct data_iterator *iterator)
{
	while (++iterator->datum_index < PLAYERS)
		if (players[iterator->datum_index].exists)
			return &players[iterator->datum_index];
	return NULL;
}
static struct player_datum *player_get(long index)
{
	CHECK(index >= 0 && index < PLAYERS && players[index].exists, "no player %ld", index);
	return &players[index];
}
static struct player_datum *player_try_and_get(long index)
{
	return index >= 0 && index < PLAYERS && players[index].exists ? &players[index] : NULL;
}
static long local_player_get_player_index(short local_player_index) { return local_player_index == 0 ? 0 : NONE; }
static boolean waiting_to_start;
static boolean players_coop_waiting_to_start(long player_index) { return waiting_to_start; }

/* objects: whether each exists */
#define OBJECTS 64
static boolean objects[OBJECTS];
static void *object_try_and_get(long index) { return index >= 0 && index < OBJECTS && objects[index] ? &objects[index] : NULL; }

static long now;
static long game_time_get(void) { return now; }

/* A, never pressed */
struct gamepad_state { byte buttons[32]; };
static struct gamepad_state gamepads[MAXIMUM_GAMEPADS];
#define FIRST_GAMEPAD_ANALOG_BUTTON 0
#define _gamepad_analog_button_a 0
static struct gamepad_state const *input_get_gamepad_state(short controller_index) { return &gamepads[controller_index]; }
static byte input_abstraction_port_accept(short controller_index) { return 0; }

/* the spectate line: whether it was drawn */
static int draws;
static void draw_bottom_text(wchar_t const *text) { draws++; }
static int usnprintf(wchar_t *text, int size, wchar_t const *format, ...) { text[0] = 0; return 0; }

/* the dead camera */
#include "dead_camera.inc"
struct observer_result { real_point3d position; };
static struct observer_result observer;
static struct observer_result const *observer_get_camera(short local_player_index) { return &observer; }
static real real_local_random_range(real lower, real upper) { return lower; }
static boolean engine_running;
static boolean game_engine_running(void) { return engine_running; }
#include "dead_camera_new.inc"

/* the director */
typedef void (*director_camera_update_proc)(void);
struct director { director_camera_update_proc camera_proc; long camera_data[16]; };
static struct director directors[MAXIMUM_LOCAL_PLAYERS];
static struct director *director_get(short local_player_index) { return &directors[local_player_index]; }
struct first_person_camera { int unused; };
static void first_person_camera_new(struct first_person_camera *camera) {}
static void first_person_camera_update(void) {}
static void dead_camera_update(void) {}
static void director_set_camera(short local_player_index, director_camera_update_proc proc, boolean interpolate)
{
	directors[local_player_index].camera_proc = proc;
}
/* (forced as the player comes back: the game's view, not the dead camera) */
static void director_choose_game_perspective(short local_player_index, boolean force)
{
	if (force)
		directors[local_player_index].camera_proc = first_person_camera_update;
}
static void director_rotate_cameras(short local_player_index, short const *modes, short count) {}
static boolean network_game_distributed_client(void) { return FALSE; }
static boolean scripted;
static boolean *director_camera_scripted = &scripted;
static short const director_game_camera_modes[3] = { 0, 1, 2 };
static boolean coop;
static boolean coop_spectating(void) { return coop; }
static int spectate_camera_calls;
static void coop_spectate_camera(struct dead_camera *camera) { spectate_camera_calls++; }

#include "coop_spectate.inc"
#include "director.inc"

static struct dead_camera *camera(void) { return (struct dead_camera *)directors[0].camera_data; }

/* one frame of local player 0's: the director's choice, then the HUD's line */
static void frame(void)
{
	draws = 0;
	spectate_camera_calls = 0;
	director_choose_camera_game(0, FALSE, FALSE);
	if (players[0].unit_index == NONE && coop)
		coop_spectate_draw(0);
}

/* a co-op game of `count` players, each alive in unit 10 + their index */
static void reset(int count)
{
	int index;

	memset(players, 0, sizeof(players));
	memset(objects, 0, sizeof(objects));
	memset(directors, 0, sizeof(directors));
	for (index = 0; index < count; index++)
	{
		players[index].exists = TRUE;
		players[index].unit_index = 10 + index;
		players[index].dead_unit_index = NONE;
		objects[10 + index] = TRUE;
	}
	coop = TRUE;
	engine_running = FALSE;
	waiting_to_start = FALSE;
	directors[0].camera_proc = first_person_camera_update;
}

/* the player's unit dies, its body left where it fell */
static void die(long player_index)
{
	players[player_index].dead_unit_index = players[player_index].unit_index;
	players[player_index].unit_index = NONE;
	players[player_index].statistics.deaths++;
}

/* from a death at `now`, the body for SPECTATE_BODY_TICKS, then teammate 1 */
static void body_then_teammate(long body)
{
	long died = now;

	for (; now < died + SPECTATE_BODY_TICKS; now++)
	{
		frame();
		CHECK(directors[0].camera_proc == dead_camera_update, "no dead camera at tick %ld", now - died);
		CHECK(camera()->unit_index == body, "watching %ld, not the body, at tick %ld", camera()->unit_index, now - died);
		CHECK(camera()->switch_timer == FLT_MAX, "the dead camera would go round the living itself");
		CHECK(!spectate_camera_calls && !draws, "spectating over the body at tick %ld", now - died);
		CHECK(!coop_spectate_nothing_to_watch(0), "the host's view in place of the body");
	}
	frame();
	CHECK(camera()->unit_index == players[1].unit_index, "watching %ld, not the teammate, after the body",
		camera()->unit_index);
	CHECK(spectate_camera_calls && draws == 1, "not spectating after the body");
}

int main(int argc, char **argv)
{
	char const *name = argc > 1 ? argv[1] : "";

	if (!strcmp(name, "timing"))
	{
		/* the host respawns the dead after RESPAWN_WAIT_TICKS, at its next
		safety test: the body stays on screen until then */
		CHECK(SPECTATE_BODY_TICKS > RESPAWN_WAIT_TICKS + RESPAWN_CHECK_TICKS,
			"the body for %d ticks, the respawn at up to %d", SPECTATE_BODY_TICKS, RESPAWN_WAIT_TICKS + RESPAWN_CHECK_TICKS);
		CHECK(SPECTATE_BODY_TICKS <= 5 * TICKS_PER_SECOND, "the body for over five seconds");
	}
	else if (!strcmp(name, "body"))
	{
		reset(2);
		now = 100;
		frame();
		CHECK(directors[0].camera_proc == first_person_camera_update, "a dead camera while alive");
		die(0);
		body_then_teammate(10);
		/* and from then on the teammate, as before */
		now += 10 * TICKS_PER_SECOND;
		frame();
		CHECK(camera()->unit_index == 11 && spectate_camera_calls, "the teammate lost");
	}
	else if (!strcmp(name, "next-death"))
	{
		reset(2);
		now = 100;
		die(0);
		body_then_teammate(10);
		/* back beside them (a client may keep the old body as its dead unit),
		alive for a while with nothing of this called, and dead again */
		players[0].unit_index = 12;
		objects[12] = TRUE;
		frame();
		CHECK(directors[0].camera_proc == first_person_camera_update, "the dead camera kept after the respawn");
		now += 30 * TICKS_PER_SECOND;
		die(0);
		body_then_teammate(12);
	}
	else if (!strcmp(name, "no-body"))
	{
		/* a unit deleted rather than killed leaves nothing to watch */
		reset(2);
		now = 100;
		die(0);
		objects[10] = FALSE;
		frame();
		CHECK(camera()->unit_index == 11 && spectate_camera_calls && draws == 1, "no body, yet not spectating");
		/* nor has a player still joining one */
		reset(2);
		players[0].unit_index = NONE;
		waiting_to_start = TRUE;
		frame();
		CHECK(camera()->unit_index == 11 && spectate_camera_calls && draws == 1, "joining, yet not spectating");
	}
	else if (!strcmp(name, "alone"))
	{
		/* the last one alive dies: the body, then the host's view */
		reset(2);
		now = 100;
		die(1);
		die(0);
		for (; now < 100 + SPECTATE_BODY_TICKS; now++)
		{
			frame();
			CHECK(camera()->unit_index == 10 && camera()->switch_timer == FLT_MAX, "the body lost");
			CHECK(!coop_spectate_nothing_to_watch(0), "the host's view in place of the body");
		}
		CHECK(coop_spectate_nothing_to_watch(0), "nothing to watch after the body, yet no host's view");
	}
	else if (!strcmp(name, "checkpoint") || !strcmp(name, "between-frames"))
	{
		struct player_datum saved;

		/* the host restores the same unit and keeps the clock moving */
		reset(2);
		saved = players[0];
		now = 1000;
		die(0);
		frame();
		now += SPECTATE_BODY_TICKS;
		frame();
		players[0] = saved;
		coop_spectate_reset();
		CHECK(coop_spectate_watched[0] == NONE, "still watching the old teammate");
		if (!strcmp(name, "checkpoint"))
			frame();
		die(0);
		body_then_teammate(10);
	}
	else if (!strcmp(name, "revert"))
	{
		/* the game's time moves back while dead */
		reset(2);
		now = 1000;
		die(0);
		frame();
		now = 500;
		body_then_teammate(10);
	}
	else if (!strcmp(name, "campaign"))
	{
		/* not network co-op: the stock dead camera, which goes round the
		living itself after singleplayer_switch_timer */
		reset(2);
		coop = FALSE;
		now = 100;
		die(0);
		frame();
		CHECK(camera()->unit_index == 10, "the campaign's dead camera not on the body");
		CHECK(camera()->switch_timer == dead_camera_constants.singleplayer_switch_timer,
			"the campaign's dead camera changed: switch timer %f", camera()->switch_timer);
	}
	else
	{
		CHECK(FALSE, "no case %s", name);
	}

	return 0;
}
