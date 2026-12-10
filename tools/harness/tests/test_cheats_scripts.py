"""A client's rules from its host: what the map's scripts set stays (cheats.c)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, structure, mutated, CHECK_FAILED

FUNCTIONS = ['cheats_network_client_enforce', 'cheats_network_client_scripts_ran',
             'cheats_network_client_scripts_release', 'cheats_dispose_from_old_map', 'cheats_initialize_for_new_map']


def globals_of(cheats):
    start = cheats.index('static struct cheat_globals cheats_scripts_cheat')
    end = cheats.index('\n', cheats.index('static boolean cheats_scripts_kept', start))
    return cheats[start:end]


def generated(fault=None):
    cheats = read('source/game/cheats.c')
    code = globals_of(cheats) + '\n' + '\n'.join(function(cheats, name) for name in FUNCTIONS)
    if fault == 'stock-only':
        code = mutated(code, 'cheats_scripts_rider_ejection = rider_ejection;', ';')
    if fault == 'kept-across-maps':
        code = mutated(code, 'cheats_scripts_rider_ejection = TRUE;\n\tcheats_scripts_player_autoaim', 'cheats_scripts_player_autoaim')
    if fault == 'not-released':
        code = mutated(code, '\tcsmemset(&cheat, 0, sizeof(cheat));\n\trider_ejection = TRUE;\n\tplayer_autoaim_flag = TRUE;\n'
                       '\tplayer_magnetism_flag = TRUE;\n\tcheats_scripts_kept = FALSE;', '\tcheats_scripts_kept = FALSE;')
    if fault == 'released-always':
        code = mutated(code, '\tif (!cheats_scripts_kept)\n\t\treturn;\n', '')
    if fault == 'not-on-dispose':
        code = mutated(code, "\t/* port: a client's map's rules go with the map */\n\tcheats_network_client_scripts_release();\n", '')
    if fault == 'host-recorded':
        code = mutated(code, 'if (!network_game_distributed_client())\n\t\treturn;\n\tcheats_scripts_cheat = cheat;', 'cheats_scripts_cheat = cheat;')
    return (('cheat_globals.inc', structure(read('source/game/cheats.h'), 'cheat_globals')), ('cheats.inc', code))


@pytest.mark.parametrize('case', ['map-script', 'map-script-cheat', 'before-joining', 'between-ticks', 'next-map', 'host',
                                  'client-then-host', 'client-then-menu', 'host-keeps-own'])
def test_cheats_scripts(case):
    status, output = run(build('cheats_scripts', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('stock-only', 'map-script'), ('kept-across-maps', 'next-map'), ('host-recorded', 'host'),
                                        ('not-released', 'client-then-host'), ('released-always', 'host-keeps-own'),
                                        ('not-on-dispose', 'client-then-menu')])
def test_negative(fault, case):
    status, output = run(build('cheats_scripts', generated(fault)), case)
    assert status == CHECK_FAILED, output
