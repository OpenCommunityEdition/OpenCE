"""Goal radar visibility and the per-view fallback for Headhunter's hills."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ['in_view', 'nav_point', 'no_nav_points', 'drawn']


def generated(fault=None):
    engine = read('source/game/game_engine.c')
    hud = read('source/interface/hud_nav_points.c')
    # Only the decision to draw needs testing here, without a camera or renderer.
    draw = function(hud, 'hud_render_nav_point')
    choice = re.search(r'\tif \((waypoint_type != _waypoint_off_screen .+)\)\n', draw).group(1)
    world = '\n'.join([
        enum_with(hud, '_waypoint_on_screen,'), enum_with(engine, '_radar_motion_tracker = 0'),
        structure(engine, 'netgame_goal'),
        'static boolean nav_point_drawn(short waypoint_type, boolean in_view_only) { return ' + choice + '; }']) + '\n'
    code = '\n'.join([function(hud, 'custom_render_nav_point'),
                      function(engine, 'game_engine_render_nav_points')]) + '\n'
    if fault:
        before, after = fault
        if before in world:
            world = mutated(world, before, after)
        else:
            code = mutated(code, before, after)
    return (('world.inc', world), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('headhunter_nav_points', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('global_variant.universal_variant.goal_radar == _radar_nav_point_in_view,', 'FALSE,'), 'in_view'),
    (('global_variant.universal_variant.goal_radar == _radar_nav_point_in_view,', 'TRUE,'), 'nav_point'),
    (('global_variant.universal_variant.goal_radar == _radar_nav_point_in_view) &&', 'FALSE) &&'), 'in_view'),
    (('global_variant.universal_variant.goal_radar == _radar_nav_point ||', 'FALSE ||'), 'nav_point'),
    (('||\n\t\t\tglobal_variant.universal_variant.goal_radar == _radar_nav_point_in_view)', '|| TRUE)'), 'no_nav_points'),
    (('game_modes_mode() == _game_mode_headhunter', 'FALSE'), 'in_view'),
    (('game_modes_mode() == _game_mode_headhunter', 'TRUE'), 'nav_point'),
    ((' || !in_view_only', ''), 'drawn'),
    (('waypoint_type != _waypoint_off_screen || ', ''), 'drawn'),
])
def test_negative_control(fault, case):
    status, output = run(build('headhunter_nav_points', generated(fault)), case)
    assert status == CHECK_FAILED, output
