#include "harness.h"

typedef unsigned short word;
#define TICKS_PER_SECOND 30
#define MAXIMUM_LOCAL_PLAYERS 4
#define _real_epsilon 0.0001f
#include "config.inc"
enum { _object_dead_bit, _damage_no_statistics_bit = 3, _object_being_damaged_body_depleted_bit = 0,
	_object_being_damaged_killed_instantly_bit };
enum { _game_connection_local, _game_connection_network_server, _game_connection_network_client };
enum { MAXIMUM_HIT_REPORTS_PER_TICK = 4, NO_PLAYER = 255 };
enum { _damage_event_player_effect, _damage_event_aftermath, _damage_event_kill, _damage_event_static };
enum { _unit_impervious_bit = 1, _object_being_damaged_body_destroyed_bit = 3 };
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define REPORT_IMPACT_TOLERANCE 1.0f
#define DAMAGE_EFFECT_DEFINITION_TAG 1
#define OBJECT_DEFINITION_TAG 2
#define LIGHT_DEFINITION_TAG 3
#define _damage_area_of_effect_bit 7
#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&((type *)(block)->address)[index])
#define csmemset memset

struct unit_datum
{
	long definition_index;
	struct { long owner_player_index; short type; unsigned long damage_flags; } object;
	struct { long player_index, driver_object_index; unsigned long flags; } unit;
};
#define object_datum unit_datum
struct player_datum { short telefrag_timeout; boolean quit_out_of_game; long unit_index; };
struct distributed_hit_report
{
	long object_index, host_time; struct damage_data damage;
	real_point3d target_position; short node_index, region_index, material_index;
	real_vector3d object_normal; boolean has_normal;
};
struct distributed_damage_event
{
	byte kind, player_index; unsigned long kill_flags; long object_index, killer_score; struct damage_data damage;
	unsigned long being_damaged_flags; real shield_damage, body_damage, body_damage_multiplier, total_damage;
	short body_part, node_index, region_index, material_index;
};
struct damage_effect_definition { real cutoff_radius; struct { real instantaneous_acceleration; } damage; };
struct object_definition { struct { real acceleration_scale; struct { long index; } physics; } object; };
static struct object_definition vehicle_definition = { { 1.0f, { 1 } } };
static struct damage_effect_definition boost = { 1.0f, { 1.0f } };
static struct object_definition *object_definition_get(long index) { return &vehicle_definition; }

/* the vehicles 2 and 3 (their drivers 0, this machine's, and 1, another's) and the crate 4 */
static struct unit_datum objects[5];
/* (not static: the code under test only sets some of them) */
int connection, damage_report_count, damage_replayed_events, pushes[5], replayed_harm;
static long now;
boolean damage_dealing_report, damage_replaying_kill;
long damage_replaying_killer, damage_replaying_killer_score;
static struct distributed_hit_report damage_reports[MAXIMUM_HIT_REPORTS_PER_TICK];

static long game_time_get(void) { return now; }
static int game_connection(void) { return connection; }
static struct unit_datum *unit_get(long index) { return &objects[index]; }
static struct unit_datum *object_get(long index) { return &objects[index]; }
static void *object_try_and_get_and_verify_type(long index, unsigned long mask)
{
	return index >= 0 && index < 5 && TEST_FLAG(mask, objects[index].object.type) ? &objects[index] : NULL;
}
static boolean distributed_player_is_local(long index) { return index == 0; }
static struct player_datum *player_try_and_get(long index) { return NULL; }
static short distributed_player_machine(short index) { return NONE; }
static long distributed_living_unit(struct player_datum *player) { return NONE; }
static boolean distributed_damage_is_recoil(struct damage_data const *damage, long index) { return FALSE; }
static void damage_replay_player_effect(long index, struct damage_data *damage, real amount) { }
static void damage_replay_aftermath(long index, struct damage_data *damage, unsigned long flags, real shield, real body,
	real multiplier, short part)
{
	pushes[index]++;
	if (shield || body)
		replayed_harm++;
}
static void damage_replay_kill(long index, struct damage_data *damage, short node, short region, short material) { }
static void damage_replay_static(long index, struct damage_data *damage, short node, short region, short material) { }
static boolean network_objects_client_has(long index) { return TRUE; }
static boolean static_target(long index) { return FALSE; }
static int noted;
static void network_objects_note_own_push(long index) { noted += index == 2; }
static long static_target_near(real_point3d const *point, real reach) { return NONE; }
static boolean static_target_damage(struct damage_data const *damage) { return FALSE; }
static boolean tag_index_is_group(long index, long tag) { return FALSE; }
static struct damage_effect_definition *damage_effect_definition_get(long index) { return &boost; }
static void distributed_damage_from_data(struct damage_data const *damage, struct damage_data *result) { *result = *damage; }
static boolean distributed_damage_to_data(struct damage_data const *damage, struct damage_data *result)
{
	*result = *damage;
	return TRUE;
}
static boolean distributed_damage_numbers_valid(struct damage_data const *damage) { return TRUE; }
static boolean distributed_real_valid(real value) { return TRUE; }
static boolean distributed_object_index_valid(long index) { return TRUE; }
static boolean distributed_damage_indices_valid(long index, short node, short region, short material) { return TRUE; }
static long distributed_player_from_byte(byte index) { return index == NO_PLAYER ? NONE : index; }
static void distributed_set_death(short dead, byte killer, boolean friendly, boolean vehicle, boolean biped) { }
static void players_show_telefragged(long index) { }
static void object_get_origin(long index, real_point3d *point) { memset(point, 0, sizeof(*point)); }
static long distributed_latest_host_time(void) { return 10; }
static void distributed_damage_material(struct damage_data *damage, long index, short material) { }

/* the effects: their pool and their tags' parts */
struct tag_block { long count; void *address; };
struct effect_part_definition { struct { long index; } reference; long runtime_base_class_tag; };
struct effect_event_definition { struct tag_block parts; };
struct effect_definition { struct tag_block events; };
struct effect_datum { struct { short identifier; word flags; } header; long definition_index, object_index, owner_object_index; };
struct effect_pool { boolean valid; } effect_pool = { TRUE }, *effect_data = &effect_pool;
static struct effect_datum effects[5];
static struct effect_definition definitions[5];
static long data_next_index(struct effect_pool *data, long index)
{
	while (++index < 5)
	{
		if (effects[index].header.identifier)
			return index;
	}
	return NONE;
}
static struct effect_datum *effect_get(long index) { return &effects[index]; }
static struct effect_definition *effect_definition_get(long index) { return &definitions[index]; }
static void effect_delete(long index) { effects[index].header.identifier = 0; }

static void area_of_effect_cause_damage(struct damage_data *damage, long unused);
static struct distributed_damage_event sent;
static struct distributed_damage_event *damage_event_new(byte kind, long index, struct damage_data const *damage,
	short node, short region, short material, boolean kill)
{
	memset(&sent, 0, sizeof(sent));
	sent.kind = kind;
	sent.object_index = index;
	sent.damage = *damage;
	return &sent;
}
static boolean distributed_get_death(short index, byte *killer, boolean *friendly, boolean *vehicle, boolean *biped)
{
	return FALSE;
}
static struct player_datum *player_get(long index) { return NULL; }
static long game_engine_network_player_score(long index) { return 0; }

#include "under_test.inc"

static struct damage_data own_push(long vehicle_index, long definition_index)
{
	struct damage_data damage;

	memset(&damage, 0, sizeof(damage));
	damage.definition_index = definition_index;
	damage.owner_player_index = NONE;
	damage.owner_object_index = vehicle_index;
	return damage;
}

static long target_index;
static boolean dealt, nested, rejected;
static void area_of_effect_cause_damage(struct damage_data *damage, long unused)
{
	if (nested)
	{
		struct damage_data other = *damage;

		nested = FALSE;
		network_damage_from_effect(&other, NONE);
	}
	dealt = network_damage_deals(damage, target_index, NONE, NONE, NONE, NULL, FALSE);
	if (dealt && !rejected)
		network_damage_aftermath(target_index, damage, 0, 0, 0, 1, NONE, NONE, NONE, NONE, NONE);
}

static boolean deal(struct damage_data damage, long object_index, boolean looping)
{
	target_index = object_index;
	network_damage_from_effect(&damage, looping ? damage.owner_object_index : NONE);
	return dealt;
}

static void receive(struct damage_data damage, long object_index, boolean marked)
{
	struct distributed_damage_event event;

	memset(&event, 0, sizeof(event));
	event.kind = _damage_event_aftermath;
	event.object_index = object_index;
	event.damage = damage;
	event.body_damage = 1.0f;
	SET_FLAG(event.kill_flags, _damage_event_vehicle_push_bit, marked);
	network_damage_handle_events(&event, 1);
}

static void hear(struct damage_data damage, long object_index)
{
	receive(damage, object_index, TRUE);
}

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	int index;

	for (index = 0; index < 5; index++)
	{
		objects[index].object.type = index < 2 ? _object_type_biped : index < 4 ? _object_type_vehicle : _object_type_weapon;
		objects[index].object.owner_player_index = NONE;
		objects[index].unit.player_index = index < 2 ? index : NONE;
		objects[index].unit.driver_object_index = index == 2 ? 0 : index == 3 ? 1 : NONE;
	}
	for (index = 0; index < MAXIMUM_PREDICTED_PUSHES; index++)
	{
		damage_predicted_pushes[index].vehicle_index = NONE;
		damage_predicted_pushes[index].time = NONE;
	}
	connection = _game_connection_network_client;
	now = 1000;
	host_marks_vehicle_pushes = TRUE;

	CASE("legacy")
	{
		host_marks_vehicle_pushes = FALSE;
		deal(own_push(2, 50), 2, TRUE);
		receive(own_push(2, 50), 2, FALSE);
		CHECK(pushes[2] == 1 && !host_marks_vehicle_pushes, "older host's push was doubled");
		hear(own_push(2, 50), 2);
		CHECK(pushes[2] == 2 && host_marks_vehicle_pushes, "first marked push was lost");
	}
	CASE("separate")
	{
		deal(own_push(2, 50), 2, TRUE);
		now++;
		receive(own_push(2, 50), 2, FALSE);
		CHECK(pushes[2] == 2 && replayed_harm == 1, "distinct impulse with the same tag was lost");
		hear(own_push(2, 50), 2);
		CHECK(pushes[2] == 2, "echo replayed");
		now++;
		deal(own_push(2, 50), 2, FALSE);
		receive(own_push(2, 50), 2, FALSE);
		CHECK(pushes[2] == 3, "later impulse with the same tag was lost");
		hear(own_push(2, 50), 2);
		CHECK(pushes[2] == 4, "one prediction suppressed two pushes");
	}
	CASE("handoff")
	{
		deal(own_push(2, 50), 2, TRUE);
		objects[2].unit.driver_object_index = 1;
		objects[1].unit.player_index = 0;
		hear(own_push(2, 50), 2);
		CHECK(pushes[2] == 2, "another driver's prediction was used");
	}
	CASE("nested")
	{
		nested = TRUE;
		deal(own_push(2, 50), 2, TRUE);
		CHECK(pushes[2] == 1 && !vehicle_effect_damage, "nested damage changed the outer effect");
	}
	CASE("no-push")
	{
		connection = _game_connection_network_server;
		rejected = TRUE;
		deal(own_push(2, 50), 2, TRUE);
		CHECK(!noted, "damage rejected before aftermath changed the speed limit");
		rejected = FALSE;
		objects[2].unit.flags = FLAG(_unit_impervious_bit);
		deal(own_push(2, 50), 2, TRUE);
		objects[2].unit.flags = 0;
		boost.damage.instantaneous_acceleration = 0;
		deal(own_push(2, 50), 2, TRUE);
		CHECK(!noted && !sent.kill_flags, "non-accelerating damage raised the speed limit");
	}

	CASE("own")
	{
		CHECK(!deal(own_push(2, 50), 2, TRUE), "a client dealt damage");
		CHECK(pushes[2] == 1 && !replayed_harm, "the push was given %d times", pushes[2]);
		CHECK(!damage_report_count, "the push was reported as a hit");
	}
	CASE("late")
	{
		/* (the boost held 100 ticks, the host's word 6 ticks behind and 6 after it ends) */
		for (index = 0; index < 106; index++, now++)
		{
			if (index < 100)
				deal(own_push(2, 50), 2, TRUE);
			if (index >= 6)
				hear(own_push(2, 50), 2);
		}
		CHECK(pushes[2] == 100, "100 ticks' boost pushed %d times", pushes[2]);
	}
	CASE("foreign")
	{
		struct damage_data rocket = own_push(4, 50);

		deal(own_push(2, 50), 2, TRUE);
		hear(rocket, 2);
		CHECK(pushes[2] == 2, "another object's push was left out");
		CHECK(!deal(own_push(4, 50), 2, TRUE) && pushes[2] == 2, "another object's effect was given here");
	}
	CASE("passenger")
	{
		deal(own_push(3, 50), 3, TRUE);
		CHECK(!pushes[3], "a vehicle another machine drives was pushed here");
		hear(own_push(3, 50), 3);
		CHECK(pushes[3] == 1, "the host's push of it was left out");
	}
	CASE("weapon")
	{
		deal(own_push(4, 50), 4, TRUE);
		CHECK(!pushes[4], "what is no vehicle was pushed here");
	}
	CASE("impulse")
	{
		deal(own_push(2, 50), 2, FALSE);
		CHECK(!pushes[2], "damage of no looping effect was given here");
		hear(own_push(2, 50), 2);
		CHECK(pushes[2] == 1, "the host's word of it was left out");
	}
	CASE("unpredicted")
	{
		deal(own_push(2, 50), 2, TRUE);
		hear(own_push(2, 51), 2);
		CHECK(pushes[2] == 2, "a push this machine never gave was left out");
	}
	CASE("expired")
	{
		deal(own_push(2, 50), 2, TRUE);
		now += PREDICTED_PUSH_TICKS + 1;
		hear(own_push(2, 50), 2);
		CHECK(pushes[2] == 2, "an old push left out the host's");
	}
	CASE("two")
	{
		for (index = 0; index < 20; index++, now++)
		{
			deal(own_push(2, 50), 2, TRUE);
			deal(own_push(2, 51), 2, TRUE);
			hear(own_push(2, 50), 2);
			hear(own_push(2, 51), 2);
		}
		CHECK(pushes[2] == 40, "two effects' pushes for 20 ticks: %d", pushes[2]);
	}
	CASE("host")
	{
		connection = _game_connection_network_server;
		CHECK(deal(own_push(2, 50), 2, TRUE), "the host did not deal the push");
		CHECK(!pushes[2], "the host gave it twice");
		CHECK(noted == 1 && TEST_FLAG(sent.kill_flags, _damage_event_vehicle_push_bit), "unmarked boost");
		CHECK(deal(own_push(4, 50), 2, TRUE) && deal(own_push(2, 50), 2, FALSE), "the host did not deal damage");
		CHECK(noted == 1 && !sent.kill_flags, "damage that is no boost was noted as one");
	}
	CASE("discard")
	{
		static struct effect_part_definition const tags[5] =
		{
			{ { 1 }, DAMAGE_EFFECT_DEFINITION_TAG }, { { 1 }, DAMAGE_EFFECT_DEFINITION_TAG },
			{ { 1 }, OBJECT_DEFINITION_TAG }, { { 1 }, LIGHT_DEFINITION_TAG }, { { 1 }, DAMAGE_EFFECT_DEFINITION_TAG },
		};
		static struct effect_part_definition parts[5];
		static struct effect_event_definition events[5];

		memcpy(parts, tags, sizeof(parts));
		for (index = 0; index < 5; index++)
		{
			events[index].parts.count = definitions[index].events.count = 1;
			events[index].parts.address = &parts[index];
			definitions[index].events.address = &events[index];
			effects[index].header.identifier = 1;
			effects[index].definition_index = index;
			effects[index].object_index = effects[index].owner_object_index = 2;
			/* (0 a boost, 1 an explosion on the vehicle, 2 a looping effect that makes objects, 3 a light,
			4 a looping effect of no object's) */
			effects[index].header.flags = index == 1 ? 0 : FLAG(_effect_loop_bit);
		}
		effects[4].object_index = NONE;
		effects_discard_gameplay();
		CHECK(effects[0].header.identifier, "the vehicle's boost was discarded");
		CHECK(!effects[1].header.identifier, "an explosion's delayed damage stayed");
		CHECK(!effects[2].header.identifier, "an effect that makes objects stayed");
		CHECK(effects[3].header.identifier, "a light was discarded");
		CHECK(!effects[4].header.identifier, "an unattached effect's damage stayed");
		effects[0].object_index = effects[0].owner_object_index = 0;
		effects_discard_gameplay();
		CHECK(!effects[0].header.identifier, "a biped's damage loop stayed");
		effects[0].header.identifier = 1;
		effects[0].object_index = 2;
		effects_discard_gameplay();
		CHECK(!effects[0].header.identifier, "a foreign attachment stayed");
		effects[0].header.identifier = 1;
		effects[0].owner_object_index = 2;
		boost.damage.instantaneous_acceleration = 0;
		effects_discard_gameplay();
		CHECK(!effects[0].header.identifier, "a damage loop with no acceleration stayed");
		boost.damage.instantaneous_acceleration = 1;
		effects[0].header.identifier = 1;
		objects[2].object.owner_player_index = 0;
		effects_discard_gameplay();
		CHECK(!effects[0].header.identifier, "a player's damage loop stayed");
		objects[2].object.owner_player_index = NONE;
		effects[0].header.identifier = 1;
		objects[2].unit.driver_object_index = NONE;
		effects_discard_gameplay();
		CHECK(effects[0].header.identifier, "an empty vehicle lost its boost before a driver joined");
	}
	return 0;
}
