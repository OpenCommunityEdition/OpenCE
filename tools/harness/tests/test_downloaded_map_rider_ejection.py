"""A downloaded map's scripts may set rider_ejection, kept only while it is played (hs.c)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, mutated, CHECK_FAILED


def lists_of(hs):
    start = hs.index('static char const *const hs_functions_denied_to_downloaded_maps[]')
    end = hs.index('};', hs.index('static char const *const hs_globals_denied_to_downloaded_maps[]')) + 2
    return hs[start:end]


def held_of(hs):
    start = hs.index('static boolean hs_downloaded_map_rider_ejection_held')
    end = hs.index('\n', hs.index('static boolean hs_downloaded_map_rider_ejection =', start))
    return hs[start:end]


def generated(fault=None):
    hs = read('source/hs/hs.c')
    code = '\n'.join((
        lists_of(hs),
        function(hs, 'hs_name_listed'),
        held_of(hs),
        function(hs, 'hs_downloaded_map_rider_ejection_hold'),
        function(hs, 'hs_downloaded_map_rider_ejection_restore'),
    ))
    if fault == 'still-denied':
        code = mutated(code, '\t"cheat_deathless_player",\n', '\t"cheat_deathless_player",\n\t"rider_ejection",\n')
    if fault == 'not-restored':
        code = mutated(code, 'rider_ejection = hs_downloaded_map_rider_ejection;', ';')
    if fault == 'held-again':
        code = mutated(code, 'if (!hs_downloaded_map_rider_ejection_held)\n', '')
    return (('hs_downloaded.inc', code),)


@pytest.mark.parametrize('case', ['listed', 'restored', 'during', 'held-once', 'set-before', 'not-downloaded'])
def test_downloaded_map_rider_ejection(case):
    status, output = run(build('downloaded_map_rider_ejection', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('still-denied', 'listed'), ('not-restored', 'restored'), ('held-again', 'held-once')])
def test_negative(fault, case):
    status, output = run(build('downloaded_map_rider_ejection', generated(fault)), case)
    assert status == CHECK_FAILED, output
