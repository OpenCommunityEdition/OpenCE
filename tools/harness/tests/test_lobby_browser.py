"""The server browser's choice and order of the games found: host, population and campaign categories, its
Filters (empty, full, game type, missing maps) and its column titles' orders, both ways; a game of another network
version kept, last (port/linux/src/p2p_lobby.c's p2p_lobby_filter and p2p_lobby_sort)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    header = read('port/linux/src/p2p.h')
    version = constant(read('port/linux/include/halo_port_limits.h'), 'HALO_PORT_NETWORK_VERSION')
    ranges = re.findall(r'^#define HALO_PORT_NETWORK_VERSION_\w+(?:.*\\\n)*.*',
                        read('port/linux/include/halo_port_limits.h'), re.M)
    enums = '\n'.join([f'#define HALO_PORT_NETWORK_VERSION {version}'] + ranges + [
                       enum_with(header, 'P2P_MAP_UNKNOWN = 0'),
                       enum_with(header, 'P2P_LISTING_NAME_SIZE = 32'),
                       enum_with(header, 'P2P_LOBBY_SOURCE_ALL'),
                       enum_with(header, 'P2P_LOBBY_MAPS_YES'),
                       enum_with(header, 'P2P_LOBBY_MAP_INSTALLED'),
                       enum_with(header, 'P2P_LOBBY_SORT_DEDICATED'),
                       structure(header, 'p2p_local_game'),
                       structure(header, 'p2p_listing'),
                       structure(header, 'p2p_lobby_choices')]) + '\n'
    source = read('port/linux/src/p2p_lobby.c')
    names = re.search(r'static const char \*const sort_names\[NUMBER_OF_P2P_LOBBY_SORTS\] =.*?\};', source,
                      re.S).group(0)
    code = '\n'.join([names, function(source, 'favourite_find'), function(source, 'p2p_listing_toggle_favourite'),
                      function(source, 'p2p_listing_full'), function(source, 'p2p_lobby_filter'),
                      function(source, 'listing_order'), function(source, 'text_order'),
                      function(source, 'sort_order'), function(source, 'p2p_lobby_sort'),
                      function(source, 'p2p_lobby_sort_parse'), function(source, 'p2p_lobby_sort_text')])
    menu = read('port/linux/game/menu_functions.c')
    enums += f'#define MAXIMUM_ADVERTISED_GAMES {constant(menu, "MAXIMUM_ADVERTISED_GAMES")}\n'
    enums += enum_with(menu, '_multiplayer_mode_server_browser') + '\n' + structure(menu, 'advertised_game') + '\n'
    enums += f'#define BROWSER_MAP_HINT_LIFETIME {constant(menu, "BROWSER_MAP_HINT_LIFETIME")}\n'
    code += '\n' + function(read('port/linux/game/network_lobby.c'), 'network_lobby_map_format')
    enums += structure(menu, 'browser_map_hint') + '\n'
    enums += re.search(r'^#define SWAP4.*', read('source/memory/byte_swapping.h'), re.M)[0] + '\n'
    code += '\n' + function(read('source/game/players.c'), 'player_name_character_ascii')
    for name in ('scenario_name', 'browser_map_matches', 'browser_local_game', 'lobby_browser_joined_game', 'browser_stop_join',
                 'browser_find_hint', 'browser_remember_map', 'browser_map_format'):
        code += '\n' + function(menu, name)
    panel = read('port/linux/game/menu_lobby.h')
    drawing = read('port/linux/game/menu_lobby.c')
    enums += f'#define BROWSER_ROWS {constant(panel, "BROWSER_ROWS")}\n'
    enums += structure(panel, 'browser_row') + '\n' + structure(panel, 'browser_view') + '\n'
    enums += enum_with(read('source/input/input.h'), '_gamepad_analog_button_white') + '\n'
    enums += re.search(r'static struct\s*\{[^{}]*\} const browser_sources\[.*?\};', menu, re.S)[0] + '\n'
    for name in ('descendant', 'named', 'lobby_browser_focus_row', 'browser_choose',
                 'browser_change_page', 'browser_controller_button'):
        code += '\n' + function(menu, name)
    code += '\n' + function(menu, 'browser_population')
    code += '\n' + function(drawing, 'menu_browser_edge') + '\n' + function(drawing, 'menu_browser_row_top')
    code += '\n' + function(drawing, 'browser_dividers')
    if fault:
        code = mutated(code, *fault)
    return (('enums.inc', enums), ('under_test.inc', code))


CASES = ['targeted_join', 'rotation_during_join', 'mcc_listing_title', 'legacy_glyph',
         'favourites', 'pinned', 'player_ties', 'source', 'empty_full', 'game_type', 'maps', 'local_maps', 'local_join', 'dedicated_first', 'sort_each_way', 'other_version', 'older_in_range',
         'sort_text', 'population', 'bots_ping', 'totals', 'bounds', 'dividers', 'controller']


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('lobby_browser', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    (('address = SWAP4(address);', ''), 'targeted_join'),
    (('!browser_map_matches(selected->map, level)', '0'), 'rotation_during_join'),
    (('button == _gamepad_analog_button_left_trigger ? -1 : 1', '1'), 'controller'),
    (('!strcmp(hint->map, game->map)', '1'), 'legacy_glyph'),
    (('line.y0 = (y - thickness) / scale;', 'line.y0 = y / scale - 1.0f;'), 'dividers'),
    (('return strcmp(a->favourite_id, b->favourite_id);', 'return strcmp(a->name, b->name);'),
     'player_ties'),
    (('!match[length] || match[length] ==', '1 || match[length] =='), 'favourites'),
    (('return second->favourite - first->favourite;', 'return 0;'), 'pinned'),
    (('games[i].bot_count < 0', 'games[i].bot_count <= 0'), 'totals'),
    (('i < count; i++', 'i < count && i < BROWSER_ROWS; i++'), 'totals'),
    (('(choices->source == P2P_LOBBY_SOURCE_PLAYERS && game->dedicated)',
      '(choices->source == P2P_LOBBY_SOURCE_PLAYERS && !game->dedicated)'), 'source'),
    (('occupied >= game->maximum_player_count', 'occupied > game->maximum_player_count'),
     'empty_full'),
    (('memcmp(game->key_id, local->key_id, sizeof(local->key_id))', '0'), 'local_join'),
    (('game->local ? map_state', '0 ? map_state'), 'local_maps'),
    (('state == P2P_LOBBY_MAP_MISSING))', 'state != P2P_LOBBY_MAP_INSTALLED))'), 'maps'),
    (('difference = second->dedicated - first->dedicated;', 'difference = 0;'), 'dedicated_first'),
    (('return reverse ? -difference : difference;', 'return difference;'), 'sort_each_way'),
    (('game->bot_count != 0', 'game->bot_count > 0'), 'population'),
    (('before_other != other_version ? !before_other :', 'before_other != other_version ? before_other :'),
     'other_version'),
    (('*reverse = text && *text == \'-\';', '*reverse = 0;'), 'sort_text'),
    (('\treturn P2P_LOBBY_SORT_PLAYERS;', '\treturn P2P_LOBBY_SORT_DEDICATED;'), 'sort_text'),
    (('"dedicated", "players",', '"servers", "players",'), 'sort_text'),
    (('int other_version = !HALO_PORT_NETWORK_VERSION_PLAYS(game.network_version, 0);',
      'int other_version = game.network_version != HALO_PORT_NETWORK_VERSION;'), 'older_in_range'),
])
def test_negative_control(fault, case):
    status, output = run(build('lobby_browser', generated(fault)), case)
    assert status == CHECK_FAILED, output
