"""A vehicle the host says is dead is shown as its wreck on a client: the regions that die with it (a campaign
Banshee's, Ghost's and Wraith's hull) are destroyed there too, once, after the kill that leaves them out."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    damage = read('source/objects/damage.c')
    config = '\n'.join([
        enum_with(read('source/objects/object_definitions.h'), 'MAXIMUM_REGIONS_PER_OBJECT'),
        enum_with(read('source/objects/objects.h'), '_object_dead_bit'),
        enum_with(damage, '_object_region_lives_until_object_dies_bit'),
        'struct tag_reference { long unused[3]; long index; };',
        'struct tag_block { long count; void *address; void *definition; };',
        '#define TAG_STRING_LENGTH 31',
        structure(damage, 'damage_region'),
    ])
    code = '\n'.join([
        function(damage, 'object_destroy_region'),
        function(damage, 'damage_replay_dying_regions'),
        function(read('port/linux/game/network_objects.c'), 'distributed_client_dead_vehicle'),
    ])
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('under_test.inc', code))


@pytest.mark.parametrize('case', ['wreck', 'again', 'deleted', 'regions', 'no_collision', 'alive'])
def test_case(case):
    status, output = run(build('vehicle_wreck', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('before,after,case', [
    ('\t\tdamage_replay_dying_regions(object_index);', '\t\t;', 'wreck'),
    ('\tif (object_try_and_get_and_verify_type(object_index, _object_mask_vehicle))\n', '', 'deleted'),
    ('MIN(damage_resistance->regions.count, MAXIMUM_REGIONS_PER_OBJECT)', 'damage_resistance->regions.count',
     'regions'),
    ('collision_model_index == NONE || ', '', 'no_collision'),
    (' || !TEST_FLAG(object->object.damage_flags, _object_dead_bit)', '', 'alive'),
    ('if (TEST_FLAG(region->flags, _object_region_dies_when_object_dies_bit))', '', 'wreck'),
])
def test_negative_control(before, after, case):
    status, output = run(build('vehicle_wreck', generated((before, after))), case)
    assert status == CHECK_FAILED, output
