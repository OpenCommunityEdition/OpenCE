"""Infection's lines in everyone's chat: who got infected, the last man standing (infection.c)."""
import sys
from pathlib import Path
import pytest
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, mutated, CHECK_FAILED

FUNCTIONS = ['infection_name_text', 'infection_announce', 'infection_last_human_due']


def generated(fault=None):
    infection = read('port/linux/game/infection.c')
    code = '\n'.join(function(infection, name) for name in FUNCTIONS)
    if fault == 'name-not-ascii':
        code = mutated(code, 'player_name_character_ascii(name[index])', '(char)name[index]')
    if fault == 'told-again':
        code = mutated(code, ' || *last_human_told)', ')')
    if fault == 'from-the-start':
        code = mutated(code, ' || !*several_humans', '')
    if fault == 'without-zombies':
        code = mutated(code, 'humans != 1 || !zombies ||', 'humans != 1 ||')
    names = function(read('source/game/players.c'), 'player_name_character_ascii')
    return (('player_name_ascii.inc', names), ('infection_lines.inc', code))


CASES = ['infected', 'last-man', 'full-name', 'not-ascii', 'told-once', 'two-players', 'no-zombies',
         'turned-before-update']


@pytest.mark.parametrize('case', CASES)
def test_infection_chat_lines(case):
    status, output = run(build('infection_chat_lines', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [('name-not-ascii', 'not-ascii'), ('told-again', 'told-once'),
                                        ('from-the-start', 'two-players'), ('without-zombies', 'no-zombies')])
def test_negative(fault, case):
    status, output = run(build('infection_chat_lines', generated(fault)), case)
    assert status == CHECK_FAILED, output


def test_announced_where_the_host_decides():
    infection = read('port/linux/game/infection.c')
    killed = function(infection, 'infection_player_killed_player')
    update = function(infection, 'infection_update')
    assert 'infection_announce(dead_player_index, "%s got infected")' in killed
    assert 'infection_announce(human, "%s is the last man standing!")' in update
    # (each round starts untold: when it turns active, and on a new map)
    assert update.count('infection.last_human_told = FALSE;') == 1
    # (the humans left once the first zombies are chosen; not cleared after)
    assert 'infection.several_humans = humans - MIN(count - 1, (long)options->infection_initial_zombies) > 1;' in update
    assert 'infection.several_humans = FALSE;' not in update
    # (only in everyone's chat, as the chat is shown: not the console's notice)
    assert 'distributed_send_notice' not in infection
    assert 'network_chat_host_say(notice);' in function(infection, 'infection_announce')
    assert 'infection.last_human_told = FALSE;' in function(infection, 'infection_initialize_for_new_map')
