"""The teams a team game starts with when players are held for a map download (network_server_manager.c): the players
who start are evened as the lobby's are, by the gametype's auto team balance, before the settings go out; with nobody
held, the balance off or no teams, nobody is moved."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402

CASES = ['held-team-evened', 'held-odd-within-one', 'held-balance-off', 'nobody-held', 'no-teams']
FUNCTIONS = ('network_game_server_hold_map_fetcher_players', 'network_game_server_balance_teams_step',
             'network_game_server_restore_held_players', 'network_game_server_discard_held_players',
             'network_game_server_start_network_game')

# a fault in network_server_manager.c, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    'no-start-balance': (('\t\t\twhile (network_game_server_balance_teams_step(server))\n', '\t\t\twhile (0)\n'),
                         'network_game_server_start_network_game', 'held-team-evened'),
    'start-balance-once': (('\t\t\twhile (network_game_server_balance_teams_step(server))\n',
                            '\t\t\tif (network_game_server_balance_teams_step(server))\n'),
                           'network_game_server_start_network_game', 'held-team-evened'),
    'balance-ignores-option': (('|| !server->game.variant_options.auto_team_balance', ''),
                               'network_game_server_balance_teams_step', 'held-balance-off'),
    'balance-ignores-teams': (('!server->game.variant.universal_variant.teams || ', ''),
                              'network_game_server_balance_teams_step', 'no-teams'),
}


def generated(fault=None, faulty_function=None):
    server = read('source/networking/network_server_manager.c')
    limits = read('port/linux/include/halo_port_limits.h')
    config = ''
    for name in ('HALO_PORT_MAXIMUM_NETWORK_MACHINES', 'HALO_PORT_MAXIMUM_NETWORK_PLAYERS'):
        config += f'#define {name} {constant(limits, name)}\n'
    config += '#define MAXIMUM_NETWORK_MACHINE_COUNT HALO_PORT_MAXIMUM_NETWORK_MACHINES\n'
    config += '#define MAXIMUM_NETWORK_PLAYER_COUNT HALO_PORT_MAXIMUM_NETWORK_PLAYERS\n'
    code = ''
    for name in FUNCTIONS:
        text = function(server, name)
        if fault and name == faulty_function:
            text = mutated(text, *fault)
        if not text.startswith('static '):
            text = 'static ' + text
        code += text + '\n'
    return (('config.inc', config), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_start_team_balance(case):
    status, output = run(build('server_start_team_balance', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('control', NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run(build('server_start_team_balance', generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f'network_server_manager.c with a fault ({control}) passed {case!r}: the test cannot see it'
