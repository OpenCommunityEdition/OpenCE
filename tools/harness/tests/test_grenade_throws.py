"""Another player's throw reaches a client that misses its button: the host's count of their grenades says so."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure

CASES = ['count-first', 'button-first', 'repeated-count', 'old-throw', 'no-throw', 'busy']
CONTROLS = [
    ('if (!unit_throw_grenade_begin(unit_index, NULL))', 'if (TRUE)', 'count-first'),
    ('unit->unit.current_grenade_index = (char)grenade_type;', '(void)0;', 'count-first'),
    ('if (throw_time == NONE || game_time_get() - throw_time > GRENADE_THROW_TICKS)',
     'if (throw_time == NONE || TRUE)', 'button-first'),
    ('return host_count;', 'return count;', 'button-first'),
    ('return count + 1;', 'return count;', 'repeated-count'),
    ('\tgrenades->throw_times[grenade_type] = NONE;\n\tif (count != host_count - 1)',
     '\tif (count != host_count - 1)', 'button-first'),
    (' || game_time_get() - throw_time > GRENADE_THROW_TICKS)', ')', 'old-throw'),
    ('if (count != host_count - 1)', 'if (FALSE)', 'no-throw'),
    ('!may_have_thrown || ', '', 'no-throw'),
    ('infection_unit_is_zombie(unit_index) ||', '', 'no-throw'),
    ('if (grenades->unit_index != unit_index)', 'if (grenades->unit_index == NONE)', 'no-throw'),
    ('unit->unit.player_index == NONE ||', '', 'no-throw'),
    ('unit->unit.current_grenade_index = current_type;', '(void)0;', 'busy'),
]


def generated(fault=None):
    network = read('port/linux/game/network_objects.c')
    units = read('source/units/units.h')
    config = '\n'.join([
        'typedef struct { real i, j; } real_vector2d;',
        '#define TICKS_PER_SECOND %d' % constant(read('source/cseries/cseries.h'), 'TICKS_PER_SECOND'),
        'enum { GRENADE_THROW_TICKS = 2 * TICKS_PER_SECOND, MAXIMUM_CLIENT_GRENADE_TYPES = %d };' %
        constant(network, 'MAXIMUM_CLIENT_GRENADE_TYPES'),
        enum_with(units, 'NUMBER_OF_UNIT_GRENADE_TYPES\n'),
        enum_with(units, '_unit_grenade_throw_idle ='),
    ]) + '\n'
    code = '\n'.join([
        structure(network.replace('static struct distributed_unit_grenades\n', 'struct distributed_unit_grenades\n')
                  .replace('} objects_client_unit_grenades[MAXIMUM_TRACKED_OBJECTS];', '};'),
                  'distributed_unit_grenades'),
        'static struct distributed_unit_grenades objects_client_unit_grenades[MAXIMUM_TRACKED_OBJECTS];',
        function(network, 'distributed_client_unit_grenades'),
        function(network, 'network_objects_note_grenade_throw'),
        function(network, 'network_objects_client_grenade_count'),
    ])
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('grenade_throws', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('before,after,case', CONTROLS)
def test_negative_control(before, after, case):
    status, output = run(build('grenade_throws', generated((before, after))), case)
    assert status == CHECK_FAILED, output


def test_wired():
    # Every throw is noted, and the counts of all four types (MCC's two in their own message) are looked at.
    assert 'network_objects_note_grenade_throw(' in function(read('source/units/units.c'), 'unit_throw_grenade_begin')
    network = read('port/linux/game/network_objects.c')
    assert 'network_objects_client_grenade_count(' in function(network, 'distributed_client_apply_inventory')
    assert 'csmemset(objects_client_unit_grenades, NONE' in function(network, 'network_objects_reverted')
    assert 'network_objects_client_grenade_count(' in function(read('port/linux/game/mcc_network.c'),
                                                               'mcc_network_handle_inventories')
    # A change of what a unit carries goes more than once.
    assert 'repeats = INVENTORY_REPEATS + 1;' in function(network, 'distributed_host_send_inventories')
