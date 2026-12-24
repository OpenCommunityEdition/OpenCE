"""How fast the host takes a client's driven vehicle to go: twice its tag's top speed, or as fast as the vehicle's own
effect (Extinction's Spectre boost) pushes the host's copy, so that a boost is not pulled back and a cheat still is."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run


def generated(fault=None):
    source = read('port/linux/game/network_objects.c')
    names = ('VEHICLE_PREDICTION_JITTER_TICKS', 'VEHICLE_PREDICTION_ANCHOR_TICKS', 'VEHICLE_PREDICTION_REFERENCE_TICKS',
             'VEHICLE_PREDICTION_SPEED_TICKS')
    constants = 'enum\n{\n' + ''.join(
        re.search(rf'^\t{name} = [^,]+,', source, re.M).group() + '\n' for name in names) + '};\n'
    constants += '\n'.join(re.search(rf'^#define {name} [^\n]+', source, re.M).group() for name in (
        'VEHICLE_PREDICTION_STILL_DISTANCE', 'HOST_VEHICLE_ACCEPT_TOLERANCE', 'MAXIMUM_PREDICTED_VEHICLE_SPEED',
        'MAXIMUM_PREDICTED_VEHICLE_ANGULAR_SPEED', 'PREDICTED_VEHICLE_SPEED_MARGIN'))
    end = source.index('} objects_host_vehicle_predictions[MAXIMUM_TRACKED_PLAYERS];')
    state = source[source.rindex('static struct\n{', 0, end):source.index(';', end) + 1]
    code = '\n'.join([constants, state] + [function(source, name) for name in (
        'distributed_vector_clamp', 'network_objects_note_own_push', 'network_objects_apply_vehicle_predictions')])
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


CASES = ['boost', 'coast', 'cheat', 'cheat-boosting', 'cheat-after', 'other-vehicle']


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('vehicle_boost_speed', generated()), case)
    assert status == 0, output


PUSHED = 'objects_host_vehicle_predictions[player_index].pushed_vehicle_index != state->object_index ||'


@pytest.mark.parametrize('before,after,case', [
    (PUSHED, 'TRUE ||', 'boost'),
    ('taken_speed > top_speed &&', 'FALSE &&', 'cheat-after'),
    (PUSHED, '', 'other-vehicle'),
    ('objects_host_vehicle_predictions[player_index].pushed_time <\n'
     '\t\t\t\t\t\t\tobjects_host_vehicle_predictions[player_index].accepted_host_time', 'FALSE', 'cheat-after'),
])
def test_negative_control(before, after, case):
    status, output = run(build('vehicle_boost_speed', generated((before, after))), case)
    assert status == CHECK_FAILED, output
