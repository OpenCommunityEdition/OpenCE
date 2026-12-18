/* Every encounter the scenario schema permits keeps all its squads and platoons. */
#include "harness.h"
#include "constants.inc"

struct tag_block { long count; void *address; };
struct squad_definition { char name[32]; struct tag_block starting_locations; };
struct encounter_definition
{
	char name[32];
	struct tag_block squads;
	struct tag_block platoons;
	struct tag_block firing_positions;
};
struct squad_datum { unsigned long required_locations[1]; };

static struct squad_datum squad_storage[1];
static struct squad_datum *squad_array = squad_storage;
static long error_count;

#define _error_silent 0
#define error(...) (error_count++)
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define NUMBEROF(array) (sizeof(array) / sizeof(array[0]))
#define LONG_BITS 32
struct squad_definition *tag_block_get_element_fast(
	struct tag_block const *block,
	long index,
	unsigned long size);

#define TAG_BLOCK_GET_ELEMENT(block_address, index, type) \
	((type *)tag_block_get_element_fast((block_address), (index), sizeof(type)))

struct squad_definition *tag_block_get_element_fast(
	struct tag_block const *block,
	long index,
	unsigned long size)
{
	return (struct squad_definition *)((byte *)block->address + index * size);
}

#include "fit.inc"

int main(int argc, char **argv)
{
	struct encounter_definition encounter;
	struct squad_definition squad_entries[MAXIMUM_SQUADS_PER_ENCOUNTER];
	int encounter_index;

	memset(&encounter, 0, sizeof(encounter));
	memset(squad_entries, 0, sizeof(squad_entries));
	encounter.squads.address = squad_entries;

	for (encounter_index = 0; encounter_index < MAXIMUM_ENCOUNTERS_PER_SCENARIO; encounter_index++)
	{
		short squad_base = (short)(encounter_index * MAXIMUM_SQUADS_PER_ENCOUNTER);
		short platoon_base = (short)(encounter_index * MAXIMUM_PLATOONS_PER_ENCOUNTER);

		encounter.squads.count = MAXIMUM_SQUADS_PER_ENCOUNTER;
		encounter.platoons.count = MAXIMUM_PLATOONS_PER_ENCOUNTER;
		encounter.firing_positions.count = MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER;
		encounter_definition_fit(&encounter, squad_base, platoon_base);
		CHECK(encounter.squads.count == MAXIMUM_SQUADS_PER_ENCOUNTER,
			"encounter %d cut its squads", encounter_index);
		CHECK(encounter.platoons.count == MAXIMUM_PLATOONS_PER_ENCOUNTER,
			"encounter %d cut its platoons", encounter_index);
		CHECK(encounter.firing_positions.count == MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER,
			"encounter %d cut its firing positions", encounter_index);
	}
	CHECK(error_count == 0, "an encounter was cut");
	return 0;
}
