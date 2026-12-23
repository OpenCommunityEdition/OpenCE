"""Halo PC's kill feed (display.kill_feed, on by default; the Xbox game told a death only to the player who died and to
their killer): every other local player gets the line of a death too ("Guven was killed by Chester", "Guven was killed
by a vehicle"), once each, and a killer's multi-kill or killing spree line follows "You killed Chester" instead of
replacing it. Off, the lines are the Xbox's. The code is game_engine_player_killed's end, as every machine runs it."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ['bystander', 'own-death', 'own-kill', 'own-double-kill', 'own-spree', 'vehicle', 'fall', 'suicide', 'betrayal',
         'split-screen', 'quit', 'setting-off', 'no-local-players']


def generated(fault=None):
    engine = read('source/game/game_engine.c')
    killed = function(engine, 'game_engine_player_killed')
    # (from where the death is announced: what it does before is the respawn's and the teams')
    announce = killed[killed.index('\tif (!dead_player->quit_out_of_game)\n\t{\n\t\tif (killing_player_index == NONE)'):]
    code = '\n'.join([
        *(function(engine, name) for name in ('multiplayer_message', 'game_show_score_one_player',
                                              'game_show_score_extended', 'game_engine_kill_feed_show')),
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
    ('setting-off', ('!config_boolean("display.kill_feed") ||', '')),
    ('setting-off', (' && config_boolean("display.kill_feed")', '')),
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


def test_setting_and_menu():
    assert re.search(r'"display\.kill_feed", _config_boolean, "true", "HALO_KILL_FEED"',
                     read('port/linux/src/port_config.c'))
    menu = read('port/assets/menus/ce/main_menu.settings_select.player_setup.player_profile_edit.network_setup.'
                'multiplayer_hud.xml')
    assert 'setting="display.kill_feed" values="true|false"' in menu
