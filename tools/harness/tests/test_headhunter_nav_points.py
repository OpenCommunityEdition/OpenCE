"""A gametype of nav points in view only (Headhunter's: game_engine.c's _radar_nav_point_in_view) shows each goal's
while in view, with no arrow at the screen's edge to those out of it; one of nav points as ever, and one of none or of
the motion tracker none (source/game/game_engine.c's game_engine_render_nav_points, source/interface/hud_nav_points.c's
custom_render_nav_point_in_view and custom_render_nav_point's choice of what to draw)."""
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
    # custom_render_nav_point's choice, which the rest of it (the drawing) needs a renderer for
    choice = re.search(r'\(custom_render_nav_point_in_view\) \*/\n\tif \((.+)\)\n', hud).group(1)
    world = '\n'.join([
        enum_with(hud, '_waypoint_on_screen,'), enum_with(engine, '_radar_motion_tracker = 0'),
        structure(engine, 'netgame_goal'),
        re.search(r'^static boolean nav_point_in_view_only[^\n]*', hud, re.M).group(0),
        'static boolean nav_point_drawn(short waypoint_type) { return ' + choice + '; }']) + '\n'
    code = '\n'.join([function(hud, 'custom_render_nav_point_in_view'),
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
    (('if (global_variant.universal_variant.goal_radar == _radar_nav_point_in_view)', 'if (FALSE)'), 'in_view'),
    (('if (global_variant.universal_variant.goal_radar == _radar_nav_point_in_view)', 'if (TRUE)'), 'nav_point'),
    (('global_variant.universal_variant.goal_radar == _radar_nav_point_in_view) &&', 'FALSE) &&'), 'in_view'),
    (('global_variant.universal_variant.goal_radar == _radar_nav_point ||', 'FALSE ||'), 'nav_point'),
    (('||\n\t\t\tglobal_variant.universal_variant.goal_radar == _radar_nav_point_in_view)', '|| TRUE)'), 'no_nav_points'),
    (('\tnav_point_in_view_only = TRUE;', '\tnav_point_in_view_only = FALSE;'), 'in_view'),
    (('\tnav_point_in_view_only = FALSE;\n\n\treturn;', '\n\treturn;'), 'in_view'),
    ((' || !nav_point_in_view_only', ''), 'drawn'),
    (('waypoint_type != _waypoint_off_screen || ', ''), 'drawn'),
])
def test_negative_control(fault, case):
    status, output = run(build('headhunter_nav_points', generated(fault)), case)
    assert status == CHECK_FAILED, output
