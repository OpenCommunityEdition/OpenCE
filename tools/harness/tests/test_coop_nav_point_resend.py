"""The host's co-op nav points resent to its clients skip one on an object that is gone or dead, as a player's HUD
drops it: a marker a script left on a dead enemy flashed up on every client at each resend. The nav point is kept, so
a checkpoint's revert, which brings the enemy back, brings its marker back too. A long list is resent a few a tick, so it
leaves the event queue to the other events."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run

CASES = ['alive', 'dead', 'gone', 'flag', 'mixed', 'revert', 'full', 'spread', 'taken-off', 'no-refresh',
         'overrides', 'separate', 'busy', 'during']


def generated(fault=None):
    coop = read('port/linux/game/network_coop.c')
    header = read('port/linux/game/network_coop.h')
    config = enum_with(read('source/objects/objects.h'), '_object_dead_bit') + '\n'
    config += enum_with(header, '_coop_nav_point_team_flag') + '\n'
    # (by their declarations: the file names some of them earlier)
    config += enum_with(coop, '\t_coop_event_hud,') + '\n'
    config += enum_with(header, '\t_coop_hud_objective,') + '\n'
    maximum = constant(read('port/linux/include/halo_port_capacity.h'), 'HALO_PORT_MAXIMUM_NAV_POINTS')
    config += f'#define HALO_PORT_MAXIMUM_NAV_POINTS {maximum}\n'
    config += enum_with(coop, '\tMAXIMUM_NAV_POINTS =') + '\n'
    state = re.search(r'^struct host_nav_points\n\{.*?^\} host_hud_state;\n', coop, re.M | re.S)
    if not state:
        raise LookupError('host_hud_state not found in the sources')
    code = '\n'.join(function(coop, name) for name in ('host_nav_point_object_dead', 'host_note_nav_point',
        'host_player_nav_points', 'network_coop_note_nav_point', 'host_resend_nav_points', 'host_send_hud_state'))
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('state.inc', state.group(0)), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('coop_nav_point_resend', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    ('dead', (' || TEST_FLAG(object->object.damage_flags, _object_dead_bit)', '')),
    # (the dead forgotten: a revert's enemy back without its marker)
    ('revert', ('if (host_nav_point_object_dead(list, index))\n\t\t{',
        'if (host_nav_point_object_dead(list, index))\n\t\t{\n\t\t\tlist->count--;')),
    ('full', ('index < list->count && !host_nav_point_object_dead(list, index)', 'index < list->count')),
    ('spread', ('\t\tsent++;\n', '')),
    ('no-refresh', ('\tif (host_resend.refresh)\n', '')),
])
def test_negative_control(case, fault):
    status, output = run(build('coop_nav_point_resend', generated(fault)), case)
    assert status == CHECK_FAILED, output
