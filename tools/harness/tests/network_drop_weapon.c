#include "harness.h"
#include "constants.inc"

/* a client's unit with a rifle in hand (its trigger held) and a pistol in its other slot, and the host's word that one
of them is out */
#define OBJECT(n) (0x10000L | (n))
#define UNIT OBJECT(1)
#define RIFLE OBJECT(2)
#define PISTOL OBJECT(3)
#define OBJECT_COUNT 4
struct trigger { short state, state_timer; };
struct weapon_datum
{
	long definition_index;
	struct
	{
		unsigned short control_flags;
		long overheated_effect_index;
		struct trigger triggers[1];
	} weapon;
};
struct weapon_definition { long unused; };
struct unit_datum
{
	struct
	{
		short current_weapon_index, desired_weapon_index;
		long weapon_object_indices[MAXIMUM_WEAPONS_PER_UNIT];
	} unit;
};
static struct unit_datum the_unit;
static struct weapon_datum weapons[OBJECT_COUNT];
static struct weapon_definition definition;
static long put_away_messages, drop_messages;
static boolean dropped[OBJECT_COUNT], dropped_with_trigger_down;

#define unit_get(index) (&the_unit)
#define weapon_get(index) (&weapons[(index) & 0xFFFF])
#define weapon_definition_get(index) (&definition)
#define weapon_busy(index) (weapon_get(index)->weapon.triggers[0].state != _trigger_idle)
#define weapon_set_state(index, state, immediate) (immediate)
#define effect_delete(index) ((void)0)
#define first_person_weapon_message_from_weapon(index, message) ((void)put_away_messages++)
#define first_person_weapon_message_from_unit(index, message) ((void)drop_messages++)
static void weapon_reset(long index)
{
	weapon_get(index)->weapon.triggers[0].state = _trigger_uninitialized;
	weapon_get(index)->weapon.triggers[0].state_timer = 0;
}
static void unit_drop_item(long unit_index, long index)
{
	dropped[index & 0xFFFF] = TRUE;
	dropped_with_trigger_down |= TEST_FLAG(weapon_get(index)->weapon.control_flags, _weapon_control_primary_trigger_bit);
}
static short unit_weapon_next_index(long unit_index, short current_index, short delta)
{
	short slot;

	for (slot = 0; slot < MAXIMUM_WEAPONS_PER_UNIT; slot++)
	{
		if (the_unit.unit.weapon_object_indices[slot] != NONE)
			return slot;
	}
	return NONE;
}

#include "under_test.inc"

static void drop(short slot)
{
	short index;

	for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
		the_unit.unit.weapon_object_indices[index] = NONE;
	the_unit.unit.weapon_object_indices[0] = RIFLE;
	the_unit.unit.weapon_object_indices[1] = PISTOL;
	the_unit.unit.current_weapon_index = 0;
	the_unit.unit.desired_weapon_index = 0;
	weapon_get(RIFLE)->weapon.overheated_effect_index = NONE;
	weapon_get(PISTOL)->weapon.overheated_effect_index = NONE;
	weapon_get(RIFLE)->weapon.control_flags = FLAG(_weapon_control_primary_trigger_bit);
	weapon_get(RIFLE)->weapon.triggers[0].state = _trigger_recovering;
	unit_network_drop_weapon(UNIT, slot);
}

int main(int argc, char **argv)
{
	char const *case_name = argc == 2 ? argv[1] : "";

	CASE("in_hand")
	{
		drop(0);
		CHECK(dropped[RIFLE & 0xFFFF] && the_unit.unit.weapon_object_indices[0] == NONE, "the rifle is not dropped");
		CHECK(!dropped_with_trigger_down, "the rifle fires on, on the ground");
		CHECK(weapon_get(RIFLE)->weapon.triggers[0].state == _trigger_uninitialized, "the rifle's trigger is not reset");
		CHECK(drop_messages == 1, "the first person weapon is not told");
		CHECK(the_unit.unit.current_weapon_index == NONE && the_unit.unit.desired_weapon_index == 1,
			"the pistol is not chosen");
	}
	else CASE("holstered")
	{
		/* the rifle in hand fires on, and the pistol makes no sound of being put away */
		drop(1);
		CHECK(dropped[PISTOL & 0xFFFF] && the_unit.unit.weapon_object_indices[1] == NONE, "the pistol is not dropped");
		CHECK(!put_away_messages && !drop_messages, "a holstered weapon is put away again");
		CHECK(the_unit.unit.current_weapon_index == 0 &&
			TEST_FLAG(weapon_get(RIFLE)->weapon.control_flags, _weapon_control_primary_trigger_bit) &&
			weapon_get(RIFLE)->weapon.triggers[0].state == _trigger_recovering, "the rifle in hand is let go of");
	}
	else return 2;
	return 0;
}
