"""OpenCE's gametypes: options' defaults and range, Hardcore's restore of a killer, the modes a gametype allows
(Headhunter's King's), Infection's round and state, Gun Game's weapons (port/linux/game/game_modes.c, infection.c,
gun_game.c)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    engine = read('source/game/game_engine.h')
    network = read('port/linux/game/network_infection.h')
    enums = '\n'.join([
        enum_with(engine, 'game_engine_none = 0'), enum_with(engine, '_loadout_weapon_none = 0'),
        enum_with(engine, '_variant_vehicle_warthog = 0'), enum_with(engine, '_game_mode_none = 0'),
        enum_with(engine, '_gun_game_order_strongest_first = 0'), enum_with(engine, '_starting_grenades_game = 0'),
        enum_with(network, '_distributed_infection_waiting = 0'),
        enum_with(network, '_distributed_infection_role_none = 0')]) + '\n'
    structures = '\n'.join([
        structure(engine, 'universal_variant'), 'union game_engine_variant { long data[6]; };',
        structure(engine, 'game_variant').replace('wchar_t', 'unsigned short'),
        structure(engine, 'game_variant_options'),
        structure(network, 'distributed_infection_player'), structure(network, 'distributed_infection_state')]) + '\n'
    modes = read('port/linux/game/game_modes.c')
    infection = read('port/linux/game/infection.c')
    gun_game = read('port/linux/game/gun_game.c')
    defaults = re.search(r'/\* Infection\'s options when a gametype has none.*?\};', modes, re.S).group(0)
    order = re.search(r'static byte const gun_game_strongest_first\[\] =.*?\};', gun_game, re.S).group(0)
    code = '\n'.join([
        defaults, function(modes, 'game_modes_option'), function(modes, 'game_modes_options_default'),
        function(modes, 'game_modes_options_sanitize'), function(modes, 'game_modes_player_killed'),
        function(modes, 'game_modes_mode_engine'), function(modes, 'game_modes_variant_mode'),
        '#define GAME_MODES_KIND_HARDCORE 0x80',
        function(modes, 'game_modes_kind'), function(modes, 'game_modes_kind_name'),
        function(infection, 'infection_round_result'),
        function(infection, 'infection_state_valid'), order,
        '#define GUN_GAME_MAXIMUM_LEVELS NUMBEROF(gun_game_strongest_first)',
        function(gun_game, 'gun_game_levels_build')])
    if fault:
        code = mutated(code, *fault)
    return (('enums.inc', enums), ('structures.inc', structures), ('under_test.inc', code))


CASES = ['options_default', 'hardcore_restore', 'hardcore_no_restore', 'sanitize_defaults', 'sanitize_range',
         'sanitize_keeps', 'variant_mode', 'round_result', 'state_valid', 'gun_game_order', 'gun_game_missing',
         'gun_game_random', 'kind', 'kind_untrusted']


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('game_modes', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('!= FALSE;\n\tcsmemset(options->reserved, 0,', '!= FALSE;\n\tcsmemset(options->reserved, 1,'), 'sanitize_range'),
    (('options->starting_plasma_grenades >= NUMBER_OF_STARTING_GRENADES_VALUES',
      'options->starting_plasma_grenades > 255'), 'sanitize_range'),
    (('\toptions->starting_fragmentation_grenades = _starting_grenades_game;\n\toptions->starting_plasma',
      '\toptions->starting_plasma'), 'options_default'),
    (('unit->object.shield_vitality < 1.0f', 'TRUE'), 'hardcore_restore'),
    (('friendly_fire ||\n', ''), 'hardcore_no_restore'),
    (('return variant->universal_variant.teams ? _game_mode_infection', 'return 1 ? _game_mode_infection'),
     'variant_mode'),
    (('if (!humans)\n\t\treturn 1;', 'if (!humans)\n\t\treturn NONE;'), 'round_result'),
    (('state->revision < revision ||', ''), 'state_valid'),
    (('player->reserved[0] || player->reserved[1] || player->reserved[2]', 'player->reserved[0]'), 'state_valid'),
    (('if (game_engine_loadout_weapon_definition(weapon) != NONE)', 'if (TRUE)'), 'gun_game_missing'),
    (('&& !network_game_distributed_client()', ''), 'gun_game_random'),
    (('NUMBER_OF_GAME_MODES && game_engine_index == game_modes_mode_engine(mode)', 'NUMBER_OF_GAME_MODES'),
     'kind_untrusted'),
    (('case _game_mode_headhunter:\n\t\treturn game_engine_king;', 'case _game_mode_headhunter:\n\t\treturn NONE;'),
     'variant_mode'),
    (('if (!hardcore || game_engine_index', 'if (game_engine_index'), 'kind_untrusted'),
])
def test_negative_control(fault, case):
    status, output = run(build('game_modes', generated(fault)), case)
    assert status == CHECK_FAILED, output


def test_headhunter_two_moving_hills():
    """Headhunter's built-in gametypes play two hills at once, which move each minute (King's moving hill, Multi-Hill's
    others with it), as Halo: Reach's drop zones."""
    source = read('port/linux/game/game_modes.c')
    assert re.search(r'HEADHUNTER_HILLS_AT_ONCE = (\d+)', source).group(1) == '2'
    case = source[source.index('case _gametype_team_headhunter:\n\t\toptions->mode'):]
    case = case[:case.index('break;')]
    assert 'king.moving_hill = TRUE;' in case and 'king.multi_hill = HEADHUNTER_HILLS_AT_ONCE;' in case, case


def test_headhunter_respawns_in_5_seconds():
    """Headhunter's built-in gametypes, free for all and on teams, respawn players after 5 seconds (Team King's
    respawn is 10): the Headhunter case sets it from HEADHUNTER_RESPAWN_SECONDS."""
    source = read('port/linux/game/game_modes.c')
    assert re.search(r'HEADHUNTER_RESPAWN_SECONDS = (\d+)', source).group(1) == '5'
    case = source[source.index('case _gametype_team_headhunter:\n\t\toptions->mode'):]
    case = case[:case.index('break;')]
    assert 'respawn_time = HEADHUNTER_RESPAWN_SECONDS * TICKS_PER_SECOND;' in case, case



def test_headhunter_starts_with_assault_rifle_and_pistol():
    """Headhunter's built-in gametypes start everyone with an assault rifle and a pistol, not the map's King of the
    Hill weapons: a custom loadout, as SWAT's, whose first weapon is the assault rifle."""
    source = read('port/linux/game/game_modes.c')
    case = source[source.index('case _gametype_team_headhunter:\n\t\toptions->mode'):]
    case = case[:case.index('break;')]
    assert 'options->loadout = _loadout_custom;' in case, case
    assert 'options->primary_weapon = _loadout_weapon_assault_rifle;' in case, case
    assert 'options->secondary_weapon = _loadout_weapon_pistol;' in case, case
    assert 'no_map_weapons' not in case, case

def test_headhunter_goal_radar_is_nav_point_in_view():
    """Headhunter's built-in gametypes show the hills' nav points in view only: their goal_radar is game_engine.c's
    _radar_nav_point_in_view, which server_rotation.c names nav_point_in_view."""
    radar = re.search(r'enum goal_radar\s*\{(.*?)\};', read('source/game/game_engine.c'), re.S).group(1)
    radar = re.sub(r'/\*.*?\*/', '', radar, flags=re.S)
    names = [name.split('=')[0].strip() for name in radar.split(',') if name.strip()]
    value = re.search(r'HEADHUNTER_GOAL_RADAR = (\d+)', read('port/linux/game/game_modes.c')).group(1)
    assert names.index('_radar_nav_point_in_view') == int(value), names
    words = re.search(r'goal_radar_words\[\] = \{([^}]*)\}', read('port/linux/src/server_rotation.c')).group(1)
    assert re.findall(r'"(\w+)"', words).index('nav_point_in_view') == int(value), words
