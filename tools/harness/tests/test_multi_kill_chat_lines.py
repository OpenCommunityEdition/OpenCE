"""Multi-kills in everyone's chat, as the announcer names them (network_distributed.c, game_engine.c)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, mutated, CHECK_FAILED

FUNCTIONS = ['distributed_multiple_kills_name', 'distributed_multiple_kills_text', 'distributed_announce_multiple_kills']


def generated(fault=None):
    distributed = read('port/linux/game/network_distributed.c')
    code = '\n'.join(function(distributed, name) for name in FUNCTIONS)
    if fault == 'only-four':
        code = mutated(code, 'if (multiple_kills >= 4)', 'if (multiple_kills == 4)')
    if fault == 'clients-too':
        code = mutated(code, ' || game_connection() != _game_connection_network_server', '')
    if fault == 'name-not-ascii':
        code = mutated(code, 'player_name_character_ascii(name[index])', '(char)name[index]')
    if fault == 'single-kills':
        code = mutated(code, '\treturn NULL;\n}', '\treturn "Kill";\n}')
    names = function(read('source/game/players.c'), 'player_name_character_ascii')
    return (('player_name_ascii.inc', names), ('multi_kill_lines.inc', code))


CASES = ['run', 'client', 'no-killer', 'full-name', 'not-ascii']


@pytest.mark.parametrize('case', CASES)
def test_multi_kill_chat_lines(case):
    status, output = run(build('multi_kill_chat_lines', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('only-four', 'run'), ('clients-too', 'client'),
                                        ('name-not-ascii', 'not-ascii'), ('single-kills', 'run')])
def test_negative(fault, case):
    status, output = run(build('multi_kill_chat_lines', generated(fault)), case)
    assert status == CHECK_FAILED, output


def test_called_where_the_announcer_is_chosen():
    engine = read('source/game/game_engine.c')
    at = engine.index('message = _game_engine_message_multi_kill;')
    hook = engine.index('distributed_announce_multiple_kills(killing_player_index,', at)
    shown = engine.index('game_show_score_extended(', at)
    assert hook < shown
    assert 'killing_player->statistics.multiple_kills);' in engine[hook:shown]


def test_said_in_the_chat_only():
    # (among the chat's lines, as the chat is shown: not the console's notice)
    announce = function(read('port/linux/game/network_distributed.c'), 'distributed_announce_multiple_kills')
    assert 'network_chat_host_say(text);' in announce
    assert 'distributed_send_notice' not in announce
