/*
SCENERY_PERMUTATIONS.C

The same scenario placements made again with different random choices.
*/

#include "harness.h"
#include "config.inc"

#define VALID_INDEX(i, n) ((i) >= 0 && (i) < (n))
#define PIN(i, lo, hi) ((i) < (lo) ? (lo) : (i) > (hi) ? (hi) : (i))
#define csmemcpy memcpy
#define csmemset memset
enum { _object_type_scenery = 6, MAXIMUM_TRACKED_OBJECTS = 1, HALO_PORT_MAXIMUM_NETWORK_MACHINES = 1 };
static long objects_host_told[1], objects_client_has[1], objects_host_told_count, objects_client_creating_index;
static struct { long time; } objects_host_machines[1];
static boolean objects_client_local_allocation, objects_client_creating, objects_client_deleting;
static void network_objects_reverted(void) {}

struct object_datum
{
	long definition_index;
	struct
	{
		short type, variant_number;
		byte region_permutations[MAXIMUM_REGIONS_PER_OBJECT];
	} object;
};

static struct scenario
{
	struct { long count; } scenery, structure_bsp_references;
} map = { { MAXIMUM_SCENERY_DATUMS_PER_SCENARIO }, { 2 } };
static struct object_datum datum;
static struct object_datum *object_get(long index)
{
	CHECK(index == 7, "invalid placement reached object lookup");
	return &datum;
}
static struct scenario *global_scenario_get(void) { return &map; }
static boolean multiplayer = TRUE, networked = TRUE, local;
static boolean game_engine_running(void) { return multiplayer; }
static boolean network_game_is_active(void) { return networked; }
static boolean network_game_is_splitscreen_local(void) { return local; }

#include "under_test.inc"

static void place(short index, long definition, short type, short rolled, short expected)
{
	int i;

	datum.definition_index = definition;
	datum.object.type = type;
	datum.object.variant_number = rolled;
	for (i = 0; i < MAXIMUM_REGIONS_PER_OBJECT; i++)
		datum.object.region_permutations[i] = (byte)(rolled + i);
	network_objects_preserve_scenery_permutations(index, VALID_INDEX(index, scenery_permutation_count) ? 7 : NONE);
	CHECK(datum.object.variant_number == expected, "placement %d changed variant", index);
	for (i = 0; i < MAXIMUM_REGIONS_PER_OBJECT; i++)
		CHECK(datum.object.region_permutations[i] == expected + i, "placement %d region %d", index, i);
}

int main(int argc, char **argv)
{
	const char *case_name = argv[1];
	short last = MAXIMUM_SCENERY_DATUMS_PER_SCENARIO - 1;

	network_objects_new_game();
	place(0, 0, _object_type_scenery, 2, 2);
	CASE("reconnect")
	{
		place(last, 0, _object_type_scenery, 3, 3);
		place(last, 0, _object_type_scenery, 4, 3);
		place(0, 0, _object_type_scenery, 1, 2);
		place(0, 0, _object_type_scenery, 4, 2);
	}
	CASE("new-game")
	{
		objects_host_told_count = 1;
		objects_client_creating_index = 7;
		objects_client_local_allocation = objects_client_creating = objects_client_deleting = TRUE;
		network_objects_new_game();
		CHECK(objects_host_told_count == 0, "host kept objects from the previous game");
		CHECK(objects_client_creating_index == NONE && !objects_client_local_allocation &&
			!objects_client_creating && !objects_client_deleting, "client kept object state from the previous game");
		place(0, 0, _object_type_scenery, 4, 4);
		place(0, 0, _object_type_scenery, 3, 4);
	}
	CASE("definition")
	{
		place(0, 1, _object_type_scenery, 4, 4);
		place(0, 1, _object_type_scenery, 3, 4);
	}
	CASE("excluded")
	{
		boolean *gates[] = { &multiplayer, &networked, &local };
		int i;

		place(0, 0, 0, 3, 3);
		place(0, 0, _object_type_scenery, 3, 2);
		for (i = 0; i < (int)(sizeof(gates) / sizeof(*gates)); i++)
		{
			*gates[i] = !*gates[i];
			network_objects_new_game();
			place(0, 0, _object_type_scenery, 1, 1);
			place(0, 0, _object_type_scenery, 3, 3);
			*gates[i] = !*gates[i];
		}
		map.structure_bsp_references.count = 1;
		network_objects_new_game();
		place(0, 0, _object_type_scenery, 1, 1);
		place(0, 0, _object_type_scenery, 3, 3);
	}
	CASE("bounds")
	{
		map.scenery.count = 1;
		network_objects_new_game();
		place(1, 0, _object_type_scenery, 1, 1);
		place(1, 0, _object_type_scenery, 3, 3);
		map.scenery.count = last + 2;
		network_objects_new_game();
		CHECK(scenery_permutation_count == last + 1, "oversized scenery block");
		place(NONE, 0, _object_type_scenery, 3, 3);
		place(last + 1, 0, _object_type_scenery, 3, 3);
	}
	return 0;
}
