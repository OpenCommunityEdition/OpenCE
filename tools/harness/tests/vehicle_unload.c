/*
VEHICLE_UNLOAD.C

A vehicle carries two riders and an attachment with no seat. A rider
in another vehicle must stay there when the first vehicle unloads.
*/

#include "harness.h"

struct object_iterator { long index; };
struct unit_datum
{
	long definition_index;
	struct { long parent_object_index; } object;
	struct { short parent_seat_index; } unit;
};
struct unit_seat { char const *label; };
struct unit_definition { struct { struct unit_seat seats[2]; } unit; };

static struct unit_definition definition = {{{{"driver"}, {"passenger"}}}};
static struct unit_datum units[] = {
	{0, {NONE}, {NONE}}, {0, {0}, {NONE}}, {0, {0}, {0}}, {0, {0}, {1}}, {0, {1}, {0}}
};
static unsigned exited;

#define unit_get(index) (&units[index])
#define unit_definition_get(index) ((void)(index), &definition)
#define object_iterator_new(it, mask, flags) ((it)->index = NONE)
#define object_iterator_next(it) (++(it)->index < (long)(sizeof(units) / sizeof(units[0])) ? &units[(it)->index] : NULL)
#define TAG_BLOCK_GET_ELEMENT(block, index, type) get_seat(*(block), index)
#define csstrlen strlen
#define csstrcpy strcpy
#define strlwr(text) ((void)(text))

static struct unit_seat *get_seat(struct unit_seat *seats, short index)
{
	CHECK(index >= 0 && index < 2, "looked up seat %d for an attachment", index);
	return &seats[index];
}

static boolean unit_try_and_exit_seat(long index)
{
	exited |= FLAG(index);
	return TRUE;
}

#include "under_test.inc"

int main(void)
{
	CHECK(vehicle_scripting_unload(0, "passenger") == 1 && exited == FLAG(3), "wrong passenger");
	exited = 0;
	CHECK(vehicle_scripting_unload(0, "") == 2 && exited == (FLAG(2) | FLAG(3)), "wrong riders");
	return 0;
}
