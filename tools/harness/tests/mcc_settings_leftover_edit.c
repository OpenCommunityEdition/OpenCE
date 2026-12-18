/*
MCC_SETTINGS_LEFTOVER_EDIT.C (test)

Settings in an MCC map's pause menu opens the player's profile for editing.
An earlier map's Settings closed by the pause button, or by the game's end,
leaves its editor open, which must not keep this one from opening.
test_mcc_settings_leftover_edit.py takes the code from mcc_ui.c.
*/

#include "harness.h"

typedef unsigned short word;

struct player_profile { long index; };
struct game_variant { long index; };

#define OWN_PROFILE 3
#define OTHER_PROFILE 7
#define GAMETYPE 100

/* the world the code sees: the saved game file being edited (from GAMETYPE a
gametype), and the profiles there are */
static long world_edited;
static long world_active;
static long world_last_used;
static long world_first;
static short world_local_players;
static long world_assigned;
static struct player_profile world_profile;
static struct game_variant world_variant;

static void mcc_ui_settings_profile_released(void);

static short local_player_count(void) { return world_local_players; }

static struct player_profile *player_ui_get_edit_player_profile(void)
{
	return world_edited != NONE && world_edited < GAMETYPE ? &world_profile : NULL;
}

static struct game_variant *player_ui_get_edit_playlist_profile(void)
{
	return world_edited >= GAMETYPE ? &world_variant : NULL;
}

static void player_ui_begin_editing_profile(long profile_index)
{
	mcc_ui_settings_profile_released();
	world_edited = profile_index;
}

static void player_ui_end_editing_profile(void)
{
	world_edited = NONE;
	mcc_ui_settings_profile_released();
}

static long player_ui_get_active_player_profile_index(short controller) { return world_active; }
static long player_ui_get_player1_last_used_profile_index(void) { return world_last_used; }

static void player_profiles_enumerate_available_to_local_player_index(
	short controller, word *count, long *index, boolean custom_only)
{
	*count = world_first != NONE;
	*index = world_first;
}

static void player_ui_set_active_player_profile(short controller, long index, struct player_profile *profile)
{
	world_assigned = index;
}

static short mcc_settings_controller = NONE;

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *case_name = argc > 1 ? argv[1] : "";

	world_edited = world_last_used = world_first = world_assigned = NONE;
	world_active = OWN_PROFILE;
	world_local_players = 1;

	CASE("nothing-edited")
	{
		CHECK(mcc_ui_settings_begin(0), "Settings did not open");
		CHECK(world_edited == OWN_PROFILE && mcc_settings_controller == 0, "the player's profile is not edited");
		mcc_ui_settings_close(0);
		CHECK(world_edited == NONE && mcc_settings_controller == NONE, "closing left the editor open");
		return 0;
	}
	/* the player's own profile, or another, left open */
	CASE("leftover-profile")
	{
		world_edited = OWN_PROFILE;
		CHECK(mcc_ui_settings_begin(0), "a leftover editor kept Settings from opening");
		CHECK(world_edited == OWN_PROFILE && mcc_settings_controller == 0, "the player's profile is not edited");
		mcc_ui_settings_close(0);
		world_edited = OTHER_PROFILE;
		CHECK(mcc_ui_settings_begin(0), "another profile's editor kept Settings from opening");
		CHECK(world_edited == OWN_PROFILE, "the leftover profile is edited, not the player's");
		/* (closed with the pause menu, so nothing is left for the next map) */
		mcc_ui_settings_close(NONE);
		CHECK(world_edited == NONE, "closing left the editor open");
		return 0;
	}
	CASE("leftover-gametype")
	{
		world_edited = GAMETYPE;
		CHECK(mcc_ui_settings_begin(0), "a gametype's editor kept Settings from opening");
		CHECK(world_edited == OWN_PROFILE && mcc_settings_controller == 0, "the player's profile is not edited");
		return 0;
	}
	/* no active profile: the leftover one is not taken for the player's, and
	without any profile nothing stays open */
	CASE("leftover-no-active")
	{
		world_active = NONE;
		world_last_used = OWN_PROFILE;
		world_edited = OTHER_PROFILE;
		CHECK(mcc_ui_settings_begin(0), "Settings did not open");
		CHECK(world_edited == OWN_PROFILE && world_assigned == OWN_PROFILE, "not the last used profile");
		mcc_ui_settings_close(0);
		world_last_used = NONE;
		world_edited = OTHER_PROFILE;
		CHECK(!mcc_ui_settings_begin(0), "Settings opened without a profile");
		CHECK(world_edited == NONE && mcc_settings_controller == NONE, "an editor stayed open");
		return 0;
	}
	/* split screen: refused as before, another player's editor kept */
	CASE("split-screen")
	{
		world_local_players = 2;
		world_edited = OTHER_PROFILE;
		CHECK(!mcc_ui_settings_begin(0), "Settings opened in split screen");
		CHECK(world_edited == OTHER_PROFILE, "another player's editor was closed");
		return 0;
	}
	return 2;
}
