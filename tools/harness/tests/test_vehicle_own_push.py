"""A vehicle's own looping effect that pushes it (Extinction's Spectre boost): its driver's machine gives the push at
once and leaves out the host's late word of it, and keeps the attached effect when it discards its prediction."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    network = read('port/linux/game/network_damage.c')
    effects = read('source/effects/effects.c')
    config = '\n'.join([
        enum_with(read('source/objects/object_types.h'), '_object_type_biped'),
        structure(read('source/objects/objects.h'), 'location'),
        structure(read('source/objects/damage.h'), 'damage_data'),
        enum_with(effects, '_effect_loop_bit'),
        enum_with(network, '_damage_event_friendly_fire_bit ='),
        'enum\n{\n' + re.search(r'^\tPREDICTED_PUSH_TICKS = [^\n]+\n\tMAXIMUM_PREDICTED_PUSHES = [^\n]+',
                              network, re.M).group() + '\n};',
    ])
    code = '\n'.join([
        network[network.index('static struct damage_data const *vehicle_effect_damage;'):
                network.index('/* whether this machine deals the damage:')],
        *(function(network, name) for name in (
            'network_damage_deals', 'network_damage_aftermath', 'network_damage_handle_events')),
        function(effects, 'effects_discard_gameplay'),
    ])
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('under_test.inc', code))


@pytest.mark.parametrize('case', ['own', 'late', 'foreign', 'passenger', 'weapon', 'impulse', 'unpredicted', 'expired',
                                  'two', 'host', 'discard', 'separate', 'handoff', 'legacy', 'nested', 'no-push'])
def test_case(case):
    status, output = run(build('vehicle_own_push', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('before,after,case', [
    ('distributed_push_predict(damage, object_index);', ';', 'own'),
    ('!distributed_push_was_predicted(&damage, event->object_index)', 'TRUE', 'late'),
    ('damage->owner_object_index != object_index', 'FALSE', 'foreign'),
    ('!distributed_player_is_local(driver->unit.player_index)', 'FALSE', 'passenger'),
    ('damage == vehicle_effect_damage && ', '', 'impulse'),
    ('!kill && distributed_vehicle_push(damage, object_index)', '!kill', 'host'),
    ('push->definition_index == damage->definition_index && ', '', 'unpredicted'),
    ('now - push->time <= PREDICTED_PUSH_TICKS', 'now >= 0', 'expired'),
    ('!looping || !network_damage_vehicle_effect', 'TRUE || !network_damage_vehicle_effect', 'discard'),
    ('push->vehicle_index = NONE;', ';', 'separate'),
    ('!TEST_FLAG(event->kill_flags, _damage_event_vehicle_push_bit) ||', '', 'separate'),
    ('!host_marks_vehicle_pushes || ', '', 'legacy'),
    ('push->driver_index == driver_index &&', '', 'handoff'),
    ('vehicle_effect_damage = previous;', 'vehicle_effect_damage = NULL; (void)previous;', 'nested'),
])
def test_negative_control(before, after, case):
    status, output = run(build('vehicle_own_push', generated((before, after))), case)
    assert status == CHECK_FAILED, output


def test_effect_says_when_it_loops():
    """The effect's damage is told from any other's only while it is dealt."""
    part = function(read('source/effects/effects.c'), 'effect_generate_part')
    assert 'network_damage_from_effect(&damage, TEST_FLAG(effect->header.flags, _effect_loop_bit)' in part
    assert 'effect->object_index : NONE' in part
