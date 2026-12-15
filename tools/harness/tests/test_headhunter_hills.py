"""King of the Hill's hills in Headhunter: the announcer says neither "hill controlled" nor "hill contested", as the
hill takes skulls and its time scores nothing (source/game/game_engine_king.c's king_calculate_hill_state); the hills
moved to others are told apart from those kept (king_hills_changed); and a host's Headhunter says "Destination moved!"
in the chat when they move (port/linux/game/headhunter.c's headhunter_hills_moved)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ['king_voice', 'headhunter_quiet', 'changed', 'moved']


def generated(fault=None):
    king = read('source/game/game_engine_king.c')
    hunter = read('port/linux/game/headhunter.c')
    world = '\n'.join([enum_with(king, 'HILL_CONTROL_TIME = '), enum_with(king, '_multiplayer_sound_hill_controlled,'),
                       enum_with(read('source/game/game_engine_king.h'), 'king_hill_uncontrolled = 0'),
                       structure(king, 'king_hill')]) + '\n'
    code = '\n'.join([function(hunter, 'headhunter_enabled'), function(hunter, 'headhunter_hills_moved'),
                      function(king, 'king_calculate_hill_state'), function(king, 'king_hills_changed')]) + '\n'
    if fault:
        code = mutated(code, *fault)
    return (('world.inc', world), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('headhunter_hills', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('if (hill->hill_controlled_count == HILL_CONTROL_TIME && !headhunter_enabled())',
      'if (hill->hill_controlled_count == HILL_CONTROL_TIME)'), 'headhunter_quiet'),
    (('/* port: (nor here) */\n\t\t\tif (hill->hill_controlled_count > HILL_CONTROL_TIME && !headhunter_enabled())',
      '/* port: (nor here) */\n\t\t\tif (hill->hill_controlled_count > HILL_CONTROL_TIME)'), 'headhunter_quiet'),
    (('scores nothing) */\n\t\t\t\tif (hill->hill_controlled_count > HILL_CONTROL_TIME && !headhunter_enabled())',
      'scores nothing) */\n\t\t\t\tif (hill->hill_controlled_count > HILL_CONTROL_TIME)'), 'headhunter_quiet'),
    (('if (previous_count != king_hill_count)\n\t\treturn TRUE;', ''), 'changed'),
    (('\t\tif (!was_in_play)\n', '\t\tif (!was_in_play && FALSE)\n'), 'changed'),
    (('if (headhunter_enabled() && !network_game_distributed_client())', 'if (TRUE)'), 'moved'),
])
def test_negative_control(fault, case):
    status, output = run(build('headhunter_hills', generated(fault)), case)
    assert status == CHECK_FAILED, output
