"""Halo PC's kill feed (display.kill_feed, on by default; the Xbox game told a death only to the player who died and to
their killer): every other local player gets the line of a death too ("Guven was killed by Chester", "Guven was killed
by a vehicle"), once each, and a killer's multi-kill or killing spree line follows "You killed Chester" instead of
replacing it. Off, by the player's setting or by the host's for everyone (network.kill_feed), the lines are the
Xbox's. The code is game_engine_player_killed's end, as every machine runs it."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ['bystander', 'own-death', 'own-kill', 'own-double-kill', 'own-spree', 'vehicle', 'fall', 'suicide', 'betrayal',
         'split-screen', 'quit', 'setting-off', 'host-off', 'no-local-players']
POLICY_CASES = ['offline', 'host', 'client', 'client-untrusted', 'next-session']


def generated(fault=None):
    engine = read('source/game/game_engine.c')
    killed = function(engine, 'game_engine_player_killed')
    # (from where the death is announced: what it does before is the respawn's and the teams')
    announce = killed[killed.index('\tif (!dead_player->quit_out_of_game)\n\t{\n\t\tif (killing_player_index == NONE)'):]
    code = '\n'.join([
        *(function(engine, name) for name in ('multiplayer_message', 'game_show_score_one_player',
                                              'game_show_score_extended', 'game_engine_kill_feed_enabled',
                                              'game_engine_kill_feed_show')),
        'static void announce(long killing_player_index, long killing_object_index, long dead_player_index,\n'
        '\tboolean friendly_fire)\n{\n\tstruct player_datum *dead_player = player_get(dead_player_index);\n'
        '\tlong message = NONE;\n', announce])
    if fault:
        code = mutated(code, *fault)
    return (('messages.inc', enum_with(engine, '_game_engine_message_welcome = 0,')), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('kill_feed', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (the feed not sent)
    ('bystander', ('\t\tgame_engine_kill_feed_show(killing_player_index, dead_player_index, message);\n', '')),
    # (the dead told twice)
    ('own-death', ('iterator.datum_index != dead_player_index &&', '')),
    # (the killer told in the third person too)
    ('own-kill', (' &&\n\t\t\titerator.datum_index != killing_player_index', '')),
    # (the setting not read)
    ('setting-off', ('!game_engine_kill_feed_enabled() ||', '')),
    ('setting-off', ('_killed_enemy && game_engine_kill_feed_enabled()', '_killed_enemy')),
    # (the host's word not asked)
    ('host-off', (' && network_kill_feed_allowed()', '')),
    # (whom a multi-kill killed not told)
    ('own-double-kill', ('message != _game_engine_message_killed_enemy &&', '0 &&')),
    # (told twice for a single kill)
    ('own-kill', ('message != _game_engine_message_killed_enemy &&', '1 &&')),
    # (another machine's players given lines)
    ('no-local-players', ('if (player->local_player_index != NONE &&', 'if (')),
])
def test_negative_control(case, fault):
    status, output = run(build('kill_feed', generated(fault)), case)
    assert status == CHECK_FAILED, output


def policy(fault=None):
    enums = '\n'.join([enum_with(read('port/linux/game/network_host_policy.h'), '_shield_effects_stock'),
                       enum_with(read('source/game/game.h'), '_game_connection_local = 0'),
                       enum_with(read('port/linux/game/network_distributed.h'), '_distributed_message_kill_feed')])
    code = re.sub(r'^#include .*$', '', read('port/linux/game/network_host_policy.c'), flags=re.M)
    if fault:
        code = mutated(code, *fault)
    return (('enums.inc', enums), ('under_test.inc', code))


@pytest.mark.parametrize('case', POLICY_CASES)
def test_policy(case):
    status, output = run(build('kill_feed_policy', policy()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (a client going by its own copy of the host's setting)
    ('client', ('return client_allows_kill_feed;', 'return config_boolean("network.kill_feed") != 0;')),
    # (off until the host says: an older host's clients never have it)
    ('next-session', ('\tclient_allows_kill_feed = TRUE;\n', '\tclient_allows_kill_feed = FALSE;\n')),
    # (a client joining not told)
    ('host', ('\thost_policy_send_word(machine_index, _distributed_message_kill_feed, network_kill_feed_allowed());\n',
              '')),
    # (a change not sent)
    ('host', ('\thost_policy_update_word(&sent_kill_feed, _distributed_message_kill_feed, '
              'network_kill_feed_allowed());\n', '')),
])
def test_policy_negative_control(case, fault):
    status, output = run(build('kill_feed_policy', policy(fault)), case)
    assert status == CHECK_FAILED, output


def test_setting_and_menu():
    assert re.search(r'"display\.kill_feed", _config_boolean, "true", "HALO_KILL_FEED"',
                     read('port/linux/src/port_config.c'))
    menu = read('port/assets/menus/ce/main_menu.settings_select.player_setup.player_profile_edit.network_setup.'
                'multiplayer_hud.xml')
    assert 'setting="display.kill_feed" values="true|false"' in menu


def test_host_setting_and_menu():
    config = read('port/linux/src/port_config.c')
    assert re.search(r'"network\.kill_feed", _config_boolean, "true", "HALO_NET_KILL_FEED"', config)
    assert '"network.kill_feed"' in read('port/linux/game/server_commands.c')
    folder = 'port/assets/menus/ce/'
    page = 'main_menu.settings_select.multiplayer_setup.indicator_options_edit'
    assert '/op_kill_feed" x="54"' in read(f'{folder}{page}.xml')
    # (its words in the order of menu_functions.c's values, its helps after the rows' above it)
    words = read(f'{folder}{page}.port.xml')
    assert words.index("PLAYER'S CHOICE") < words.index('FORCED OFF')
    assert '"network.kill_feed", { "true", "false" }' in read('port/linux/game/menu_functions.c')
    helps = read(f'{folder}strings.xml').split('/cap_indicator_options"')[1].split('</strings>')[0]
    assert 'own kills and deaths."/>' in helps.strip().splitlines()[-1]
