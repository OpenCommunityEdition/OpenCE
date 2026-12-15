"""Headhunter: the skulls a death drops, the host's skulls on the ground picked up and delivered on a hill, a
Skullamanjaro, and the chat's lines (port/linux/game/headhunter.c)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    source = read('port/linux/game/headhunter.c')
    state = re.search(r'static struct\n\{\n\tstruct game_engine engine;.*?\} headhunter;', source, re.S).group(0)
    names = ['headhunter_object_is_skull', 'headhunter_own_skull', 'headhunter_skulls_dropped', 'headhunter_drop_objects',
             'headhunter_drop_object_value', 'headhunter_skullamanjaro', 'headhunter_carried_text',
             'headhunter_delivery_text', 'headhunter_skullamanjaro_text', 'headhunter_player_name',
             'headhunter_carried', 'headhunter_forget_skull', 'headhunter_delete_skull', 'headhunter_skull_slot',
             'headhunter_drop_skulls', 'headhunter_pick_up_skulls', 'headhunter_deliver_skulls',
             'headhunter_tell_carried', 'headhunter_update', 'headhunter_player_killed_player',
             'headhunter_write_carried', 'headhunter_read_carried', 'headhunter_player_skulls',
             'headhunter_name_with_skulls']
    code = '\n'.join([enum_with(source, 'HEADHUNTER_MAXIMUM_SKULLS = 64'),
                      *re.findall(r'^#define HEADHUNTER_\w+ [^\n]+', source, re.M),
                      structure(source, 'headhunter_skull'), state] +
                     [function(source, name) for name in names])
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


CASES = ['drop_counts', 'own_skull', 'skullamanjaro', 'texts', 'drop', 'table_full', 'pick_up', 'deliver', 'last_delivery', 'tell', 'new_player',
         'killed_on_hill', 'carried_shown', 'names']


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('headhunter', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('return MAX(carried, 0) + (own_skull ? 1 : 0);', 'return MAX(carried, 0);'), 'drop_counts'),
    (('return MAX(carried, 0) + (own_skull ? 1 : 0);', 'return MAX(carried, 0) + 1;'), 'drop_counts'),
    ((' && killing_player_index != dead_player_index', ''), 'own_skull'),
    ((' && !friendly_fire;', ';'), 'own_skull'),
    (('killing_player_index != NONE && ', ''), 'own_skull'),
    (('placement.owner_team_index = 0;', ''), 'drop'),
    (('return delivered >= HEADHUNTER_SKULLAMANJARO_SKULLS;', 'return delivered > HEADHUNTER_SKULLAMANJARO_SKULLS;'),
     'skullamanjaro'),
    (('if (skull->expiry_tick < oldest->expiry_tick)', 'if (FALSE)'), 'table_full'),
    (('HEADHUNTER_PICKUP_DISTANCE * HEADHUNTER_PICKUP_DISTANCE', '1.0f'), 'pick_up'),
    (('TEST_FLAG(unit->object.damage_flags, _object_dead_bit))\n\t\treturn;\n\tfor', 'FALSE)\n\t\treturn;\n\tfor'),
     'pick_up'),
    ((' || !game_engine_king_player_on_hill(player_index))', ')'), 'deliver'),
    (('if (score_to_win > 0 && score >= score_to_win)', 'if (score >= score_to_win)'), 'deliver'),
    (('game_time_get() < headhunter.carried_tell_tick[slot])', 'FALSE)'), 'tell'),
    (('network_chat_host_say_to_player(player_index, text);', 'network_chat_host_say(text);'), 'tell'),
    (('if (headhunter.carrier[slot] != player_index)', 'if (FALSE)'), 'new_player'),
    (('if (!network_game_distributed_client() && !on_hill)', 'if (!network_game_distributed_client())'), 'killed_on_hill'),
    (('while (game_engine_can_score() && data_iterator_next(&iterator))', 'while (data_iterator_next(&iterator))'),
     'last_delivery'),
    (('if (on_hill && game_engine_can_score())', 'if (on_hill)'), 'last_delivery'),
    (('if (on_hill && game_engine_can_score())\n\t\theadhunter_deliver_skulls(dead_player_index);', ''), 'killed_on_hill'),
    (('boolean on_hill = !network_game_distributed_client() && ', 'boolean on_hill = '), 'killed_on_hill'),
    (('counts[slot] = (byte)PIN(headhunter.carried[slot], 0, 255);', 'counts[slot] = (byte)headhunter.carried[slot];'),
     'carried_shown'),
    ((' &&\n\t\t\theadhunter.carrier[slot] == iterator.datum_index)', ')'), 'carried_shown'),
    (('slot < count ? counts[slot] : 0', 'counts[slot]'), 'carried_shown'),
    (('\tif (network_game_distributed_client())\n\t\treturn headhunter.carried_shown[slot];\n', ''), 'carried_shown'),
    (('if (skulls <= 0 || !name || size <= 0)', 'if (skulls < 0 || !name || size <= 0)'), 'names'),
    (('length < size - 1; index++)', 'text[index]; index++)'), 'names'),
])
def test_negative_control(fault, case):
    status, output = run(build('headhunter', generated(fault)), case)
    assert status == CHECK_FAILED, output
