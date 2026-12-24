#include "harness.h"
#include <math.h>

typedef unsigned short word;
#define TICKS_PER_SECOND 30
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define HOST_VEHICLE_BLEND_DISTANCE 0.5f
enum { MAXIMUM_TRACKED_PLAYERS = 1, _object_mask_vehicle = 2, _object_at_rest_bit = 5, _network_vehicle_write_prediction = 1 };

/* (the vectors whole: how they are packed is not under test) */
struct distributed_object_state
{
	long object_index;
	short time;
	real_point3d position;
	real_vector3d velocity;
};
struct unit_datum
{
	long definition_index;
	struct
	{
		long parent_object_index; unsigned long flags;
		real_point3d position; real_vector3d translational_velocity;
	} object;
	struct { long driver_object_index, player_index; } unit;
};
struct vehicle_definition { real maximum_forward_speed, maximum_reverse_speed; };

/* the Spectre: its tag's top speed, what its boost adds a tick, and the drag that ends it near 1 */
#define TOP_SPEED 0.225f
#define PUSH 0.02f
#define DRAG 0.98f
#define TERMINAL (PUSH / (1.0f - DRAG))

/* the vehicle 0, its driver 1 (the client's player 0) and another vehicle 2 */
static struct unit_datum objects[3];
static struct vehicle_definition const definition = { TOP_SPEED, 0.0f };
static long now;
static long game_time_get(void) { return now; }
static struct unit_datum *unit_get(long index) { return &objects[index]; }
static void *object_try_and_get_and_verify_type(long index, unsigned long mask)
{
	return index == 0 || index == 2 ? &objects[index] : NULL;
}
static struct vehicle_definition const *vehicle_specific_definition_get(long index) { return &definition; }
static boolean distributed_machine_has_player(long machine_index, short player_index) { return TRUE; }
static boolean network_coop_player_has_structure_bsp(long player_index) { return TRUE; }
static void network_objects_note_vehicle_ground(short player_index) { }
static boolean network_objects_vehicle_below_ceiling(short player_index, long index, real_point3d const *position)
{
	return TRUE;
}
static void distributed_object_state_unpack(struct distributed_object_state const *state, real_vector3d *forward,
	real_vector3d *up, real_vector3d *velocity, real_vector3d *angular_velocity)
{
	memset(forward, 0, sizeof(*forward));
	memset(up, 0, sizeof(*up));
	memset(angular_velocity, 0, sizeof(*angular_velocity));
	*velocity = state->velocity;
}
static boolean distributed_transform_valid(real_point3d const *position, real_vector3d const *forward,
	real_vector3d const *up, real_vector3d const *velocity, real_vector3d const *angular_velocity,
	real_vector3d *valid_forward, real_vector3d *valid_up)
{
	return TRUE;
}
static boolean network_objects_reconcile(long index, real_point3d const *position, real_vector3d const *forward,
	real_vector3d const *up, real_vector3d const *velocity, real_vector3d const *angular_velocity, real blend, short kind)
{
	objects[index].object.position = *position;
	objects[index].object.translational_velocity = *velocity;
	return TRUE;
}

#include "under_test.inc"

/* (client_claim: a speed it says it goes and does not) */
static real client_x, client_speed, client_claim;
static int refused;

/* a tick of the host's copy, boosted or not, then the client's word of its own */
static void tick(boolean pushed, long pushed_index)
{
	struct unit_datum *vehicle = &objects[0];
	real speed = vehicle->object.translational_velocity.i * DRAG;

	if (pushed)
	{
		speed += PUSH;
		network_objects_note_own_push(pushed_index);
	}
	vehicle->object.translational_velocity.i = speed;
	vehicle->object.position.x += speed;
	now++;
	client_x += client_speed;
	objects_host_vehicle_predictions[0].valid = TRUE;
	objects_host_vehicle_predictions[0].state.object_index = 0;
	objects_host_vehicle_predictions[0].state.time = (short)(word)now;
	objects_host_vehicle_predictions[0].state.position.x = client_x;
	objects_host_vehicle_predictions[0].state.velocity.i = client_claim ? client_claim : client_speed;
	network_objects_apply_vehicle_predictions();
	if (objects_host_vehicle_predictions[0].accepted_host_time != now)
		refused++;
}

static real host_speed(void) { return objects[0].object.translational_velocity.i; }

int main(int argc, char **argv)
{
	char const *case_name = argv[1];
	int index;

	for (index = 0; index < 3; index++)
	{
		objects[index].object.parent_object_index = NONE;
		objects[index].unit.driver_object_index = index == 1 ? NONE : 1;
		objects[index].unit.player_index = index == 1 ? 0 : NONE;
	}
	now = 1000;
	objects_host_vehicle_predictions[0].accepted_vehicle_index = NONE;
	objects_host_vehicle_predictions[0].pushed_vehicle_index = NONE;
	objects_host_vehicle_predictions[0].rest_vehicle_index = NONE;

	/* an honest client boosts for ten seconds; the host hears of it each tick */
	if (!strcmp(case_name, "boost") || !strcmp(case_name, "coast") || !strcmp(case_name, "cheat-after"))
	{
		for (index = 0; index < 300; index++)
		{
			client_speed = client_speed * DRAG + PUSH;
			tick(TRUE, 0);
		}
		CHECK(!refused, "a boost was refused %d times", refused);
		CHECK(client_speed > 0.9f && host_speed() > client_speed - 0.02f, "the host's copy boosts to %f of %f",
			host_speed(), client_speed);
	}
	CASE("coast")
	{
		/* (let go: it slows, nothing refused) */
		for (index = 0; index < 300; index++)
		{
			client_speed *= DRAG;
			tick(FALSE, 0);
		}
		CHECK(!refused, "a boost's end was refused %d times", refused);
	}
	CASE("cheat-after")
	{
		/* (it says it goes on as fast, with no boost: for a few seconds only, as before for one thrown) */
		for (index = 0; index < 600; index++)
			tick(FALSE, 0);
		CHECK(host_speed() <= 2.0f * TOP_SPEED + 0.01f, "still %f long after the boost", host_speed());
		CHECK(refused, "its place was taken all the same");
	}
	CASE("cheat")
	{
		client_speed = 1.0f;
		for (index = 0; index < 300; index++)
		{
			tick(FALSE, 0);
			CHECK(host_speed() <= 2.0f * TOP_SPEED + 0.001f, "%f with no boost", host_speed());
		}
		CHECK(refused > 100, "its place was taken (%d refused)", refused);
	}
	CASE("cheat-boosting")
	{
		/* (it boosts, and says it goes three times as fast as a boost does) */
		client_speed = 3.0f;
		for (index = 0; index < 900; index++)
		{
			tick(TRUE, 0);
			CHECK(host_speed() <= TERMINAL + 0.001f, "%f, a boost goes %f", host_speed(), TERMINAL);
		}
		CHECK(refused > 100, "its place was taken (%d refused)", refused);
	}
	CASE("other-vehicle")
	{
		/* (another vehicle's push says nothing of this one: here one it was in before) */
		client_speed = 2.0f * TOP_SPEED;
		client_claim = 1.0f;
		for (index = 0; index < 300; index++)
		{
			objects[0].object.translational_velocity.i += PUSH;
			tick(FALSE, 0);
			objects_host_vehicle_predictions[0].pushed_vehicle_index = 2;
			objects_host_vehicle_predictions[0].pushed_time = now;
			CHECK(host_speed() <= 2.0f * TOP_SPEED + 2.0f * PUSH, "%f by another vehicle's boost", host_speed());
		}
	}
	return 0;
}
