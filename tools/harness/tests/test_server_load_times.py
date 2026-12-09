"""The dedicated server's log of the machines' loading times (server_director.c): the slowest machine named, the
server's own machine too."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

FUNCTIONS = ('server_director_loading_started', 'server_loading_seconds', 'server_director_machine_loaded',
             'server_director_machines_loaded')
CASES = ['server-slowest', 'player-slowest', 'next-game']

# a fault in server_director.c, and the case that must catch it
NEGATIVE_CONTROLS = {
    'server-not-compared': (('\t\tserver.loading_slowest_server = local;\n', ''), 'server-slowest'),
    'server-not-named': (('\tif (server.loading_slowest_server)\n\t\tsnprintf(names, sizeof(names), "the server");\n'
                          '\telse if', '\tif'), 'server-slowest'),
    'server-not-reset': (('\tserver.loading_slowest_server = FALSE;\n}', '}'), 'next-game'),
}


def generated(fault=None):
    director = read('port/linux/game/server_director.c')
    code = '\n'.join(function(director, name) for name in FUNCTIONS)
    if fault:
        code = mutated(code, *fault)
    return (('load_times.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_server_load_times(case):
    status, output = run(build('server_load_times', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('name', sorted(NEGATIVE_CONTROLS))
def test_negative(name):
    fault, case = NEGATIVE_CONTROLS[name]
    status, output = run(build('server_load_times', generated(fault)), case)
    assert status == CHECK_FAILED, output
