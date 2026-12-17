"""What Discord shows: the SET_ACTIVITY command's JSON (its lines escaped, a line Discord refuses left out, the party,
an invite's secret and the timer, none of the server's with discord.show_server off) and when a presence is sent
again (port/linux/src/p2p_discord.c); the presence's
UTF-8 of the game's wide text (port/linux/game/discord_presence.c)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run, structure  # noqa: E402

CASES = ['menus', 'game', 'host', 'escaped', 'refused', 'fits', 'timer', 'utf8', 'session', 'restart', 'hidden',
         'host-opt-out', 'guest-opt-out', 'queued-opt-out', 'availability']

DISCORD = ['json_add', 'text_characters', 'json_add_text', 'p2p_discord_activity_json', 'p2p_discord_set_presence',
           'p2p_discord_set_session', 'discord_close', 'discord_flush', 'discord_send', 'send_activity']
PRESENCE = ['text_add', 'text_add_wide', 'presence_phase_seconds', 'discord_presence_level_restarted']


def generated(fault=None, faulty=None):
    discord = read('port/linux/src/p2p_discord.c')
    presence = read('port/linux/game/discord_presence.c')
    internal = read('port/linux/src/p2p_internal.h')
    sizes = {name: constant(source, name) for name, source in [
        ('P2P_PRESENCE_TEXT_SIZE', read('port/linux/src/p2p.h')), ('P2P_DISCORD_SECRET_SIZE', internal),
        ('P2P_DISCORD_SESSION_ID_SIZE', internal), ('TIMER_SLACK_SECONDS', discord)]}
    definitions = 'enum\n{\n' + ''.join(f'\t{name} = {value},\n' for name, value in sizes.items()) + '};\n'
    definitions += structure(internal, 'p2p_discord_activity') + '\n'
    functions = []
    for source, names in [(read('port/linux/src/p2p.c'), ['p2p_hex', 'p2p_presence_enabled']), (discord, DISCORD),
                          (read('port/linux/src/xnet.c'), ['XNetRegisterKey', 'XNetUnregisterKey']),
                          (presence, PRESENCE)]:
        for name in names:
            code = function(source, name)
            if fault and name == faulty:
                code = mutated(code, *fault)
            functions.append(('static ' if not code.startswith('static') else '') + code)
    return (('definitions.inc', definitions), ('under_test.inc', '\n\n'.join(functions) + '\n'))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('discord_presence', generated()), case)
    assert status == 0, output


def test_direct_mcc_title():
    maps = read('port/linux/game/mcc_maps.c')
    code = function(read('port/linux/game/mcc_package.c'), 'mcc_package_name')
    for name in ('mcc_map_package_is_item', 'mcc_map_titles', 'mcc_maps_playing_title'):
        code += '\n' + function(maps, name)
    status, output = run(build('mcc_playing_title', (('under_test.inc', code),)), 'direct')
    assert status == 0, output


@pytest.mark.parametrize('fault,faulty,case', [
    (("if (escaped && character < 0x20)\n\t\t\tcontinue;", ""), 'json_add', 'escaped'),
    (("(character == '\"' || character == '\\\\')", "(character == '\"')"), 'json_add', 'escaped'),
    (("if (text_characters(text) < 2)", "if (!*text)"), 'json_add_text', 'refused'),
    (("((unsigned char)*text & 0xC0) != 0x80", "1"), 'text_characters', 'refused'),
    (("activity->player_count <= activity->maximum_player_count", "1"), 'p2p_discord_activity_json', 'escaped'),
    (("activity->secret, 1)", "activity->secret, 0)"), 'p2p_discord_activity_json', 'host'),
    (('activity->counting_down ? "end" : "start"', '"start"'), 'p2p_discord_activity_json', 'game'),
    (('discord.hosting && show_server', 'discord.hosting'), 'send_activity', 'hidden'),
    (("if (*length >= size - 1)\n\t\t\treturn 0;\n\t\tjson[(*length)++] = (char)character;",
      "json[(*length)++] = (char)character;"), 'json_add', 'fits'),
    (("moved <= TIMER_SLACK_SECONDS", "moved <= 60"), 'p2p_discord_set_presence', 'timer'),
    (("moved <= TIMER_SLACK_SECONDS", "(moved || 1)"), 'p2p_discord_set_presence', 'timer'),
    (("(character >= 0xD800 && character < 0xE000)", "0"), 'text_add_wide', 'utf8'),
    (("length + count >= size", "length + 1 >= size"), 'text_add', 'utf8'),
])
def test_negative_control(fault, faulty, case):
    status, output = run(build('discord_presence', generated(fault, faulty)), case)
    assert status == CHECK_FAILED, output
