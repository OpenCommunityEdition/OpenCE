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
        'enum\n{\n' + re.search(r'^\tMAXIMUM_PREDICTED_PUSHES = [^\n]+\n\tPREDICTED_PUSH_TICKS = [^\n]+',
                              network, re.M).group() + '\n};',
    ])
    code = '\n'.join([
        'static boolean damage_from_looping_effect;',
        re.search(r'^static struct predicted_push\n\{.*?\} damage_predicted_pushes\[MAXIMUM_PREDICTED_PUSHES\];',
                  network, re.M | re.S).group(),
        *(function(network, name) for name in (
            'network_damage_from_looping_effect', 'distributed_push_is_own', 'distributed_push_predict',
            'distributed_push_was_predicted', 'network_damage_deals', 'network_damage_handle_events')),
        function(effects, 'effects_discard_gameplay'),
    ])
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('under_test.inc', code))


@pytest.mark.parametrize('case', ['own', 'late', 'foreign', 'passenger', 'weapon', 'impulse', 'unpredicted', 'expired',
                                  'two', 'host', 'discard'])
def test_case(case):
    status, output = run(build('vehicle_own_push', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('before,after,case', [
    ('distributed_push_predict(damage, object_index);', ';', 'own'),
    (' &&\n\t\t\t\t!distributed_push_was_predicted(&damage, event->object_index)', '', 'late'),
    ('damage->owner_object_index != object_index', 'FALSE', 'foreign'),
    ('distributed_player_is_local(driver->unit.player_index);', 'TRUE;', 'passenger'),
    ('if (damage_from_looping_effect && distributed_push_is_own(', 'if (distributed_push_is_own(', 'impulse'),
    ('if (damage_from_looping_effect && damage->', 'if (damage->', 'host'),
    ('push->vehicle_index == object_index && push->definition_index == damage->definition_index &&',
     'push->vehicle_index != NONE &&', 'unpredicted'),
    ('game_time_get() - push->time <= PREDICTED_PUSH_TICKS', 'TRUE', 'expired'),
    (' && !attached', '', 'discard'),
])
def test_negative_control(before, after, case):
    status, output = run(build('vehicle_own_push', generated((before, after))), case)
    assert status == CHECK_FAILED, output


def test_effect_says_when_it_loops():
    """The effect's damage is told from any other's only while it is dealt."""
    part = function(read('source/effects/effects.c'), 'effect_generate_part')
    dealt = part.index('area_of_effect_cause_damage(&damage, NONE);')
    assert part.index('network_damage_from_looping_effect(effect->object_index != NONE') < dealt
    assert dealt < part.index('network_damage_from_looping_effect(FALSE);')
