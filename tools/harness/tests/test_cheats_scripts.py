"""A client's rules from its host: what the map's scripts set stays (cheats.c)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, structure, mutated, CHECK_FAILED

FUNCTIONS = ['cheats_network_client_enforce', 'cheats_network_client_scripts_ran', 'cheats_initialize_for_new_map']


def globals_of(cheats):
    start = cheats.index('static struct cheat_globals cheats_scripts_cheat')
    end = cheats.index('\n', cheats.index('static boolean cheats_scripts_player_magnetism', start))
    return cheats[start:end]


def generated(fault=None):
    cheats = read('source/game/cheats.c')
    code = globals_of(cheats) + '\n' + '\n'.join(function(cheats, name) for name in FUNCTIONS)
    if fault == 'stock-only':
        code = mutated(code, 'cheats_scripts_rider_ejection = rider_ejection;', ';')
    if fault == 'kept-across-maps':
        code = mutated(code, 'cheats_scripts_rider_ejection = TRUE;\n\tcheats_scripts_player_autoaim', 'cheats_scripts_player_autoaim')
    if fault == 'host-recorded':
        code = mutated(code, 'if (!network_game_distributed_client())\n\t\treturn;\n\tcheats_scripts_cheat = cheat;', 'cheats_scripts_cheat = cheat;')
    return (('cheat_globals.inc', structure(read('source/game/cheats.h'), 'cheat_globals')), ('cheats.inc', code))


@pytest.mark.parametrize('case', ['map-script', 'map-script-cheat', 'before-joining', 'between-ticks', 'next-map', 'host'])
def test_cheats_scripts(case):
    status, output = run(build('cheats_scripts', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('stock-only', 'map-script'), ('kept-across-maps', 'next-map'), ('host-recorded', 'host')])
def test_negative(fault, case):
    status, output = run(build('cheats_scripts', generated(fault)), case)
    assert status == CHECK_FAILED, output
