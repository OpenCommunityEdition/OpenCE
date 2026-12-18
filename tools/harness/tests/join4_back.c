#include "harness.h"
#include "states.inc"

enum { MAXIMUM_LOCAL_PLAYERS = 4 };
static struct { byte state[MAXIMUM_LOCAL_PLAYERS]; } join4;
static boolean playing[MAXIMUM_LOCAL_PLAYERS];
static int resets, pads = 2;

static int halo_gamepad_count(void) { return pads; }

static boolean lobby_controller_playing(short controller) { return playing[controller]; }
static void lobby_join_reset(void) { resets++; }

#include "back.inc"

int main(void)
{
	playing[1] = TRUE;
	join4.state[0] = _join4_choosing;
	CHECK(!join4_back(0), "port 0 must be able to leave its spinner");
	join4.state[0] = _join4_selected;
	CHECK(!join4_back(0), "port 0 must be able to change its selection");
	join4.state[0] = _join4_away;
	CHECK(!join4_back(0) && resets == 0, "a spare pad cannot dismiss another player's screen");
	CHECK(join4_back(1) && resets == 1, "the playing controller can close the screen");
	playing[0] = TRUE;
	CHECK(!join4_back(1) && join4_back(0), "port 0 controls Back when already playing");
	playing[0] = playing[1] = FALSE;
	join4.state[0] = _join4_choosing;
	CHECK(!join4_back(0), "an empty lobby still allows backing out of the spinner");
	join4.state[0] = _join4_away;
	CHECK(join4_back(0), "an empty screen can be dismissed");
	pads = 1;
	CHECK(join4_back(1), "the only gamepad could not cancel an empty join screen");
	playing[0] = TRUE;
	join4.state[1] = _join4_selected;
	CHECK(!join4_back(1), "Back skipped changing the second profile");
	join4.state[1] = _join4_choosing;
	CHECK(!join4_back(1), "Back skipped leaving the spinner");
	join4.state[1] = _join4_away;
	CHECK(join4_back(1), "the shared gamepad could not return to the lobby");
	pads = 2;
	CHECK(!join4_back(1), "a separate second gamepad dismissed the screen");
	return 0;
}
