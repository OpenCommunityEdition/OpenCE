"""Multi-kills and kills in a row in everyone's chat, as the announcer names them (network_distributed.c,
game_engine.c)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, mutated, CHECK_FAILED

FUNCTIONS = ['distributed_multiple_kills_line', 'distributed_kills_in_a_row_line', 'distributed_kills_text',
             'distributed_announce_kills', 'distributed_announce_multiple_kills', 'distributed_announce_kills_in_a_row']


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
        code = mutated(code, '\t\treturn "%s got a Double Kill!";\n\treturn NULL;',
                       '\t\treturn "%s got a Double Kill!";\n\treturn "%s got a Kill!";')
    if fault == 'riot-at-each-kill':
        code = mutated(code, 'kills_in_a_row > 5 && kills_in_a_row % 5 == 0', 'kills_in_a_row > 5')
    if fault == 'no-riot':
        code = mutated(code, '\t\treturn "%s is Running Riot!";', '\t\treturn NULL;')
    if fault == 'spree-again':
        code = mutated(code, 'if (kills_in_a_row == 5)', 'if (kills_in_a_row % 5 == 0)')
    names = function(read('source/game/players.c'), 'player_name_character_ascii')
    return (('player_name_ascii.inc', names), ('multi_kill_lines.inc', code))


CASES = ['run', 'client', 'no-killer', 'full-name', 'not-ascii', 'spree', 'spree-client']


@pytest.mark.parametrize('case', CASES)
def test_multi_kill_chat_lines(case):
    status, output = run(build('multi_kill_chat_lines', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('only-four', 'run'), ('clients-too', 'client'),
                                        ('name-not-ascii', 'not-ascii'), ('single-kills', 'run'),
                                        ('riot-at-each-kill', 'spree'), ('no-riot', 'spree'),
                                        ('spree-again', 'spree'), ('clients-too', 'spree-client')])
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


def test_kills_in_a_row_where_the_announcer_says_them():
    # (only when the announcer says Killing Spree or Running Riot: a multi-kill on the same kill comes first, as its
    # voice does)
    engine = read('source/game/game_engine.c')
    at = engine.index('distributed_announce_multiple_kills(killing_player_index,')
    shown = engine.index('game_show_score_extended(', at)
    hook = engine[at:shown]
    assert ('else if (message == _game_engine_message_five_kills_in_row ||\n'
            '\t\t\tmessage == _game_engine_message_ten_kills_in_a_row)') in hook
    assert ('distributed_announce_kills_in_a_row(killing_player_index,\n'
            '\t\t\t\tkilling_player->statistics.kills_in_a_row);') in hook


def test_said_in_the_chat_only():
    # (among the chat's lines, as the chat is shown: not the console's notice)
    announce = function(read('port/linux/game/network_distributed.c'), 'distributed_announce_kills')
    assert 'network_chat_host_say(text);' in announce
    assert 'distributed_send_notice' not in announce
