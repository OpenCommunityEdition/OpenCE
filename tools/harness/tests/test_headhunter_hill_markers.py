"""Headhunter's hills are marked with the oddball's skull (ball_blue) where the map's HUD has it, King of the Hill's
crown otherwise (port/linux/game/headhunter.c's headhunter_hill_nav_point, with source/interface/hud_nav_points.c's
hud_nav_point_index and find_nav_point), and King's markers ask it (source/game/game_engine_king.c)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

CASES = ['skull', 'king', 'no_skull', 'no_hud', 'index', 'find']


def generated(fault=None):
    hud = read('source/interface/hud_nav_points.c')
    headhunter = read('port/linux/game/headhunter.c')
    code = '\n'.join([function(hud, 'hud_nav_point_index'), function(hud, 'find_nav_point'),
                      function(headhunter, 'headhunter_enabled'),
                      function(headhunter, 'headhunter_hill_nav_point')]) + '\n'
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('headhunter_hill_markers', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('return "ball_blue";', 'return "crown_blue";'), 'skull'),
    (('headhunter_enabled() && ', ''), 'king'),
    ((' && hud_nav_point_index("ball_blue") != NONE', ''), 'no_skull'),
    (('if (!_stricmp(name, arrow->name))', 'if (!strcmp(name, arrow->name))'), 'index'),
    (('\tif (nav_index==NONE)\n\t{\n\t\terror(2, "could not find nav point");\n\t}\n', ''), 'find'),
])
def test_negative_control(fault, case):
    status, output = run(build('headhunter_hill_markers', generated(fault)), case)
    assert status == CHECK_FAILED, output


def test_king_markers_ask():
    """Both of King's hill markers, the first hill's and Multi-Hill's others, take the name from Headhunter."""
    king = read('source/game/game_engine_king.c')
    assert '"crown_blue"' not in re.sub(r'\?\?_C@[^\n]*', '', king)
    assert len(re.findall(r'game_engine_set_goal_position\([^;]*headhunter_hill_nav_point\(\)', king)) == 2
