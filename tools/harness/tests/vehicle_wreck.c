#include "harness.h"

typedef unsigned short word;
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#include "config.inc"
enum { _object_type_biped, _object_type_vehicle };
enum { _object_mask_vehicle = FLAG(_object_type_vehicle) };
#define TAG_BLOCK_GET_ELEMENT(block, index, type) (&((type *)(block)->address)[index])
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

struct object_datum
{
	long definition_index;
	struct
	{
		short type; word damage_flags, regions_destroyed_flags; byte region_permutations[MAXIMUM_REGIONS_PER_OBJECT];
	} object;
};
#define unit_datum object_datum
struct object_definition { struct { struct { long index; } collision_model; } object; };
struct collision_model { struct damage_resistance { struct tag_block regions; } resistance; };

/* the client's copy of the vehicle 1: its hull and its cannon die with it, its glass does not */
static struct object_datum vehicle;
static struct object_definition definition;
static struct collision_model collision;
static struct damage_region regions[MAXIMUM_REGIONS_PER_OBJECT + 1];
static boolean gone, deleted_by_kill;
static int kills, effects[MAXIMUM_REGIONS_PER_OBJECT + 1], dead_when_wrecked;

static struct object_datum *object_get(long index)
{
	CHECK(index == 1 && !gone, "a vehicle that is there");
	return &vehicle;
}
static struct object_definition *object_definition_get(long index) { return &definition; }
static struct collision_model *collision_model_definition_get(long index)
{
	CHECK(index == 5, "the vehicle's collision model");
	return &collision;
}
static void *object_try_and_get_and_verify_type(long index, unsigned long mask)
{
	return index == 1 && !gone && TEST_FLAG(mask, vehicle.object.type) ? &vehicle : NULL;
}
static void damage_effect_new_on_object(long effect, long index) { effects[effect]++; }
static void object_permute_region(long index, char *name, short region, boolean active)
{
	CHECK(!strcmp(name, "~damaged") && active, "the damaged permutation");
	dead_when_wrecked = TEST_FLAG(vehicle.object.damage_flags, _object_dead_bit) != 0;
	vehicle.object.region_permutations[region] = 1;
}
static void object_deplete_body(long index) { SET_FLAG(vehicle.object.damage_flags, _object_dead_bit, TRUE); }
static void object_type_handle_region_destroyed(long index, short region, unsigned long flags) { }
static void unit_kill_no_statistics(long index) { kills++; }
/* (the kill, as damage.c's: outright, the body dead before its regions are looked at) */
static void object_damage_update(long index)
{
	object_deplete_body(index);
	gone = deleted_by_kill;
}

#include "under_test.inc"

int main(int argc, char **argv)
{
	char const *test = argv[1];
	short index;

	vehicle.object.type = _object_type_vehicle;
	definition.object.collision_model.index = 5;
	collision.resistance.regions.count = 3;
	collision.resistance.regions.address = regions;
	for (index = 0; index <= MAXIMUM_REGIONS_PER_OBJECT; index++)
		regions[index].destroyed_effect.index = index;
	regions[0].flags = FLAG(_object_region_dies_when_object_dies_bit);
	regions[1].flags = FLAG(_object_region_lives_until_object_dies_bit);
	regions[2].flags = FLAG(_object_region_dies_when_object_dies_bit) | FLAG(_object_region_forces_object_to_die_bit);

	if (!strcmp(test, "wreck"))
	{
		distributed_client_dead_vehicle(1);
		CHECK(kills == 1, "the vehicle is killed");
		CHECK(vehicle.object.region_permutations[0] == 1 && vehicle.object.region_permutations[2] == 1,
			"the regions that die with it are the wreck's");
		CHECK(vehicle.object.region_permutations[1] == 0, "the others stay");
		CHECK(vehicle.object.regions_destroyed_flags == 5, "they are noted destroyed");
		CHECK(dead_when_wrecked, "killed first: a region that kills it would keep its death from being dealt");
	}
	else if (!strcmp(test, "again"))
	{
		/* (the host says so with each of the vehicle's states) */
		distributed_client_dead_vehicle(1);
		distributed_client_dead_vehicle(1);
		CHECK(kills == 1 && effects[0] == 1 && effects[2] == 1, "it is wrecked once");
	}
	else if (!strcmp(test, "deleted"))
	{
		deleted_by_kill = TRUE;
		distributed_client_dead_vehicle(1);
		CHECK(gone && kills == 1, "one its tag destroys at once is let go");
	}
	else if (!strcmp(test, "regions"))
	{
		/* (a map's count: more than an object holds) */
		collision.resistance.regions.count = MAXIMUM_REGIONS_PER_OBJECT + 1;
		regions[MAXIMUM_REGIONS_PER_OBJECT].flags = FLAG(_object_region_dies_when_object_dies_bit);
		distributed_client_dead_vehicle(1);
		CHECK(effects[MAXIMUM_REGIONS_PER_OBJECT] == 0, "no more regions than the object holds");
	}
	else if (!strcmp(test, "no_collision"))
	{
		definition.object.collision_model.index = NONE;
		distributed_client_dead_vehicle(1);
		CHECK(kills == 1 && !vehicle.object.regions_destroyed_flags, "a vehicle with no regions");
	}
	else if (!strcmp(test, "alive"))
	{
		damage_replay_dying_regions(1);
		CHECK(!vehicle.object.regions_destroyed_flags, "one alive keeps its regions");
	}
	else
		CHECK(FALSE, "a case");
	return 0;
}
