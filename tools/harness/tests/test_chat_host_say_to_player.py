"""The host's notice to one player alone (port/linux/game/network_chat.c's network_chat_host_say_to_player, which
Headhunter tells each player their skulls carried with): a client's player's machine is sent it, the host's own player
sees it on the host, a bot and every other machine nothing."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

CASES = ['client', 'host_player', 'bot', 'not_host']


def generated(fault=None):
    code = function(read('port/linux/game/network_chat.c'), 'network_chat_host_say_to_player') + '\n'
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('chat_host_say_to_player', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('chat_host_notice(machine_index, text);', 'chat_host_notice(NONE, text);'), 'client'),
    (('else if (player_get(player_index)->local_player_index != NONE)', 'else if (FALSE)'), 'host_player'),
    (('else if (player_get(player_index)->local_player_index != NONE)', 'else'), 'bot'),
    (('game_connection() != _game_connection_network_server || ', ''), 'not_host'),
    ((' || player_index == NONE)', ')'), 'not_host'),
])
def test_negative_control(fault, case):
    status, output = run(build('chat_host_say_to_player', generated(fault)), case)
    assert status == CHECK_FAILED, output
