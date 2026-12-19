/*
MCC_DAMAGE_PLAYERS.C

An MCC map's "does not hurt players" damage flag (15): area damage leaves a
player's unit alone outside multiplayer. The predicate is mcc_damage.c's, and
the checks around it are area_of_effect_cause_damage_to_object's own.
*/

#include "harness.h"

enum { _object_type_biped = 0, _object_type_vehicle, _object_type_weapon };
enum { PLAYER_UNIT = 1, AI_UNIT, WEAPON, OWNER_UNIT };
enum { _game_team_player = 1, _game_team_covenant = 3 };

struct damage_definition { unsigned long flags; };
struct damage_effect_definition { struct damage_definition damage; };
struct damage_data { long owner_object_index; short owner_team_index; };
struct unit_datum { struct { long player_index; } unit; };
struct object_datum { struct { short owner_team_index; } object; };

#include "enums.inc"

static boolean mcc_map = TRUE, engine_running;
static struct unit_datum units[5];
static boolean mcc_cache_tags_loaded(void) { return mcc_map; }
static boolean game_engine_running(void) { return engine_running; }
static struct unit_datum *unit_try_and_get(long index)
{
	return index == PLAYER_UNIT || index == AI_UNIT || index == OWNER_UNIT ? &units[index] : NULL;
}
static boolean game_team_is_enemy(short a, short b) { return a != b; }

#include "under_test.inc"

/* the Cursed Halo kicks' flags: 0x4000 and 0x8000, not "does not hurt owner" */
#define KICK_FLAGS 0xC000u

static boolean damages(unsigned long flags, long object_index)
{
	struct damage_effect_definition definition = { { flags } };
	struct damage_effect_definition *damage_effect = &definition;
	struct damage_data data = { OWNER_UNIT, _game_team_player };
	struct damage_data *damage = &data;
	struct object_datum target = { { object_index == AI_UNIT ? _game_team_covenant : _game_team_player } };
	struct object_datum *object = &target;
	boolean can_damage = TRUE;

	area_checks(damage_effect, damage, object, object_index, &can_damage);
	return can_damage;
}

int main(int argc, char **argv)
{
	char const *case_name = argc == 2 ? argv[1] : "";

	units[PLAYER_UNIT].unit.player_index = 0;
	units[OWNER_UNIT].unit.player_index = 1;
	units[AI_UNIT].unit.player_index = NONE;

	CASE("kicker")
	{
		CHECK(!damages(KICK_FLAGS, OWNER_UNIT), "the kick hurt the player who kicked");
	}
	else CASE("other-player")
	{
		CHECK(!damages(KICK_FLAGS, PLAYER_UNIT), "the kick hurt another player");
	}
	else CASE("enemy")
	{
		CHECK(damages(KICK_FLAGS, AI_UNIT), "the kick spared an enemy without a player");
	}
	else CASE("object")
	{
		CHECK(damages(KICK_FLAGS, WEAPON), "the kick spared an object that is not a unit");
	}
	else CASE("multiplayer")
	{
		engine_running = TRUE;
		CHECK(damages(KICK_FLAGS, OWNER_UNIT), "the flag spared a player in a multiplayer game");
	}
	else CASE("other-map")
	{
		mcc_map = FALSE;
		CHECK(damages(KICK_FLAGS, OWNER_UNIT), "the flag spared a player on a map that is not MCC's");
	}
	else CASE("unflagged")
	{
		CHECK(damages(0x4000u, OWNER_UNIT), "bit 14 alone spared a player");
	}
	else CASE("owner")
	{
		CHECK(!damages(FLAG(0), OWNER_UNIT), "does not hurt owner stopped working");
		CHECK(damages(FLAG(0), PLAYER_UNIT), "does not hurt owner spared someone else");
	}
	else return 2;
	return 0;
}
