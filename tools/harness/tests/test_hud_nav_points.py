"""The nav points a map's scripts put on a player's HUD: as many as the port has room for, not the Xbox's four, for each
local player and inside the memory the game state gives them."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure

CASES = ['empty', 'many', 'full', 'again']


def generated(fault=None):
    hud = read('source/interface/hud_nav_points.c')
    maximum = constant(read('port/linux/include/halo_port_capacity.h'), 'HALO_PORT_MAXIMUM_NAV_POINTS')
    config = f'#define HALO_PORT_MAXIMUM_NAV_POINTS {maximum}\n'
    config += enum_with(hud, 'MAXIMUM_NUMBER_OF_NAV_POINTS =') + '\n' + enum_with(hud, '_hud_nav_point_type_flag') + '\n'
    structures = structure(hud, 'hud_nav_point_datum') + '\n' + structure(hud, 'hud_nav_point_player_datum') + '\n'
    code = '\n'.join(function(hud, name) for name in ('get_nav_point_datum', 'hud_activate_nav_point',
        'hud_deactivate_nav_point', 'hud_initialize_nav_points', 'hud_initialize_nav_points_for_new_map'))
    if fault:
        code = mutated(code, *fault)
    return (('config.inc', config), ('structures.inc', structures), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('hud_nav_points', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (the Xbox's size, for four)
    ('many', ('NULL,\n\t\tMAXIMUM_NUMBER_OF_LOCAL_PLAYERS * sizeof(*nav_point_data)', 'NULL,\n\t\t0xC0')),
    ('empty', ('NONE, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS * sizeof(*nav_point_data)', 'NONE, 0xC0')),
])
def test_negative_control(case, fault):
    status, output = run(build('hud_nav_points', generated(fault)), case)
    assert status == CHECK_FAILED, output
