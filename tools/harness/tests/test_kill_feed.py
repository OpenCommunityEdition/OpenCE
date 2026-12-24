"""Halo PC's kill feed (display.kill_feed, off by default; the Xbox game told a death only to the player who died and to
their killer): every other local player gets the line of a death too ("Guven was killed by Chester", "Guven was killed
by a vehicle"), once each, and a killer's multi-kill or killing spree line follows "You killed Chester" instead of
replacing it. Off, by the player's setting or by the host's for everyone (network.kill_feed), the lines are the
Xbox's. The code is game_engine_player_killed's end, as every machine runs it."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure

CASES = ['bystander', 'own-death', 'own-kill', 'own-double-kill', 'own-spree', 'vehicle', 'guardian',
         'guardian-client', 'killer-gone', 'fall', 'suicide', 'betrayal', 'split-screen', 'quit', 'setting-off', 'host-off', 'no-local-players']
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
    ('setting-off', ('if (!game_engine_kill_feed_enabled())', 'if (0)')),
    ('setting-off', ('_killed_enemy && game_engine_kill_feed_enabled()', '_killed_enemy')),
    # (a client not told that an actor did it)
    ('guardian-client', ('network_distributed_player_killed_by_biped(dead_player_index)', 'FALSE')),
    # (an actor deleted since read)
    ('killer-gone', (' || !object_try_and_get(killing_object_index)', '')),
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


@pytest.mark.parametrize("players", [32, 64, 128])
def test_busy_hud(players):
    hud = read('source/interface/hud_messaging.c')
    code = [f"#define NUMBER_OF_HUD_MESSAGES_PER_DATUM {constant(hud, 'NUMBER_OF_HUD_MESSAGES_PER_DATUM')}",
            structure(hud, 'hud_message_definition')]
    functions = [function(hud, name) for name in ('find_free_hud_message', 'hud_print_message', 'hud_print_kill_feed_message')]
    files = (('messages.inc', '\n'.join(code)), ('under_test.inc', '\n'.join(functions)))
    status, output = run(build('kill_feed_hud', files), str(players))
    assert status == 0, output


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


DEATH_CASES = ['actor', 'blow', 'blow-lost', 'vehicle', 'player', 'alive', 'next-life']


def deaths(fault=None):
    network = read('port/linux/game/network_distributed.c')
    damage = read('port/linux/game/network_damage.c')
    code = '\n'.join([
        re.search(r'^static struct distributed_death\n.*?^\} distributed_deaths\[MAXIMUM_TRACKED_PLAYERS\];$', network,
                  re.M | re.S).group(0),
        *(function(network, name) for name in ('network_distributed_player_killed',
                                               'network_distributed_player_killed_by_biped', 'distributed_set_death',
                                               'distributed_get_death')),
        # (the dead's flags in a state, as the host writes them and a client reads them)
        'static void state_write(struct distributed_unit_state *state, struct distributed_death const *death)\n{',
        *re.findall(r'^\t\tSET_FLAG\(state->flags, \w+, death->\w+\);$', network, re.M), '}',
        'static void state_read(struct distributed_unit_state const *state, struct distributed_death *death,\n'
        '\tboolean alive)\n{', *re.findall(r'^\t\tdeath->\w+ = [^;]*TEST_FLAG\(state->flags, \w+\);$', network, re.M),
        '}'])
    if fault:
        code = mutated(code, *fault)
    enums = '\n'.join([enum_with(network, '_distributed_unit_killed_by_vehicle_bit'),
                       enum_with(damage, '_damage_event_killed_by_biped_bit'),
                       enum_with(read('source/game/game.h'), '_game_connection_local = 0')])
    return (('enums.inc', enums), ('under_test.inc', code))


@pytest.mark.parametrize('case', DEATH_CASES)
def test_deaths(case):
    status, output = run(build('kill_feed_deaths', deaths()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    ('actor', ('\t\tSET_FLAG(state->flags, _distributed_unit_killed_by_biped_bit, death->killed_by_biped);\n', '')),
    ('blow', ('\tdeath->killed_by_biped = killed_by_biped;\n', '')),
    # (a living player's shield bit taken for it)
    ('alive', ('killed_by_biped = !alive && ', 'killed_by_biped = ')),
    # (a player's own unit is a biped too)
    ('player', ('death->killed_by_biped = *killing_player_index == NONE && ', 'death->killed_by_biped = ')),
])
def test_deaths_negative_control(case, fault):
    status, output = run(build('kill_feed_deaths', deaths(fault)), case)
    assert status == CHECK_FAILED, output


def test_setting_and_menu():
    assert re.search(r'"display\.kill_feed", _config_boolean, "false", "HALO_KILL_FEED"',
                     read('port/linux/src/port_config.c'))
    menu = read('port/assets/menus/ce/main_menu.settings_select.player_setup.player_profile_edit.video_settings.'
                'multiplayer_hud.xml')
    assert 'setting="display.kill_feed" values="true|false"' in menu
    # (an AI enemy's kill is told in the map's own words)
    assert 'killed by a guardian' not in read('source/game/game_engine.c')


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
