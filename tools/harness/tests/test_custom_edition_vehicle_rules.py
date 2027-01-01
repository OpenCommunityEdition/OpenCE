"""A Custom Edition map's multiplayer vehicles placed as Custom Edition places them (custom_edition_objects.c), and the
host's decision for each game, which a client of an older host never sees (network_coop.c): made as the game starts,
only when every machine in it joined able to place them so, and refusing a machine without them only while such a game
loads or plays (network_server_manager.c)."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure

CASES = ['filled-set', 'default', 'one-type', 'custom', 'free-for-all', 'team-byte', 'none', 'pc', 'globals', 'older-host',
         'other-games', 'host-decision', 'host-negotiation']
RULES = ('default_spawn_flag_bit', 'custom_edition_multiplayer_game', 'placement_team',
         'placement_multiplayer_vehicle_type', 'vehicle_set_count', 'custom_edition_vehicle_rules_game',
         'custom_edition_vehicle_rules', 'custom_edition_vehicles_by_placement',
         'custom_edition_vehicle_placement_allowed')


def rules_code():
    source = read('port/linux/game/custom_edition_objects.c')
    defines = [line for line in source.splitlines()
               if line.startswith(('#define VEHICLE_SET_TYPE_COUNT ', '#define MULTIPLAYER_SPAWN_ALLOWED_BIT('))]
    assert len(defines) == 2, defines
    verifies = re.findall(r'^typedef char verify_custom_edition_vehicle_placement_\w+\[\n[^;]+;', source, re.M)
    assert len(verifies) == 2, verifies
    types = re.search(r'^static byte const multiplayer_vehicle_variant_types\[[^;]+;', source, re.M | re.S)
    return '\n'.join([
        enum_with(source, '_game_engine_vehicles_default = 0'),
        enum_with(source, '_multiplayer_spawn_slayer_default_bit = 0'),
        enum_with(source, '_multiplayer_vehicle_warthog = 0'),
        *defines,
        structure(source, 'custom_edition_vehicle_placement'),
        *verifies,
        types.group(0),
        *(function(source, name) for name in RULES),
    ])


def network_code():
    coop = read('port/linux/game/network_coop.c')
    server = read('source/networking/network_server_manager.c')
    return '\n'.join([
        function(coop, 'network_game_port_custom_edition_vehicles_enabled'),
        function(coop, 'network_game_port_custom_edition_vehicles_start'),
        function(coop, 'network_game_port_custom_edition_vehicles'),
        function(server, 'network_game_server_requires_custom_edition_vehicles'),
        function(server, 'network_game_server_custom_edition_vehicles_start'),
    ])


def generated(rules_fault=None, network_fault=None):
    engine = read('source/game/game_engine.h')
    enums = '\n'.join((
        enum_with(engine, 'game_engine_none = 0'),
        enum_with(engine, '_variant_vehicle_warthog = 0'),
        enum_with(read('source/game/game.h'), '_game_connection_local = 0'),
        enum_with(read('source/networking/network_game_manager.h'), '_network_game_custom_edition_vehicles_bit'),
    ))
    rules = rules_code()
    network = network_code()
    if rules_fault:
        rules = mutated(rules, *rules_fault)
    if network_fault:
        network = mutated(network, *network_fault)
    return (('enums.inc', enums), ('rules.inc', rules), ('network.inc', network))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('custom_edition_vehicle_rules', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (placed by default without being allowed)
    ('default', ('if (type == NONE || !TEST_FLAG(vehicle->multiplayer_spawn_flags, allowed_bit))',
                 'if (type == NONE)')),
    # (the globals' first three alone typed, as this build's own rule has them)
    ('default', ('type < NUMBER_OF_MULTIPLAYER_VEHICLES &&', 'type < 3 &&')),
    # (the globals' banshee, gun turret and rocket warthog counted as the variant's types of their places)
    ('custom', ('_variant_vehicle_banshee,\n\t_variant_vehicle_gun_turret,\n\t_variant_vehicle_rocket_warthog,',
                '_variant_vehicle_rocket_warthog,\n\t_variant_vehicle_banshee,\n\t_variant_vehicle_gun_turret,')),
    # (a placement not allowed counted among its team's)
    ('one-type', ('if (TEST_FLAG(other->multiplayer_spawn_flags, allowed_bit) &&\n\t\t\tplacement_multiplayer_vehicle_type',
                  'if (placement_multiplayer_vehicle_type')),
    # (a free for all's placements of each team by its own set)
    ('free-for-all', ('side = teams ? team : 0;', 'side = team;')),
    # (a free for all's count stopped when one team's placements are used up)
    ('free-for-all', ('\t\tif (placed[next] >= listed[next])\n\t\t\tnext = 1 - next;\n', '')),
    # (any team byte but red's blue)
    ('team-byte', ('return vehicle->multiplayer_team_index == 1 ? 1 : 0;',
                   'return vehicle->multiplayer_team_index == 0 ? 0 : 1;')),
    # (no vehicles: none by placement, so a script cannot create one)
    ('none', ('return custom_edition_vehicle_rules() ||', 'return FALSE ||')),
    # (the PC set by Custom Edition's rules)
    ('pc', ('if (options->vehicle_set[side] == VARIANT_VEHICLE_SET_PC)', 'if (FALSE)')),
    # (the settings read before the map and game are known to be Custom Edition's)
    ('other-games', ('\tif (!custom_edition_vehicles_by_placement())\n\t\treturn TRUE;',
                     '\toptions = game_variant_options_get();\n\tif (!custom_edition_vehicles_by_placement())\n'
                     '\t\treturn TRUE;')),
    ('older-host', ('\tif (!custom_edition_vehicle_rules())\n\t\treturn TEST_FLAG',
                    '\tplacements = &global_scenario_get()->vehicles;\n\tif (!custom_edition_vehicle_rules())\n'
                    '\t\treturn TEST_FLAG')),
    # (a game type without vehicle spawn flags decided for)
    ('host-decision', (' && default_spawn_flag_bit(game_engine_index) != NONE;', ';')),
])
def test_negative_control_rules(case, fault):
    status, output = run(build('custom_edition_vehicle_rules', generated(rules_fault=fault)), case)
    assert status == CHECK_FAILED, output


@pytest.mark.parametrize('case, fault', [
    # (the rules whatever the host said: a client of an older host places otherwise than its host)
    ('older-host', ('return game && TEST_FLAG(game->cooperative_flags, _network_game_custom_edition_vehicles_bit);',
                    'return game != NULL;')),
    # (the rules played with a machine that cannot place them so)
    ('host-decision', ('every_machine && network_game_port_custom_edition_vehicles_enabled(game)',
                       'network_game_port_custom_edition_vehicles_enabled(game)')),
    # (the lobby refusing an older machine for its next game)
    ('host-negotiation', ('\t\treturn FALSE;\n\treturn TEST_FLAG(server->game.cooperative_flags',
                          '\t\treturn network_game_port_custom_edition_vehicles_enabled(&server->game);\n'
                          '\treturn TEST_FLAG(server->game.cooperative_flags')),
    # (an older machine taken while a game playing the rules loads)
    ('host-negotiation', ('pregame &&\n\t\t!network_game_server_game_is_loading(server))', 'pregame)')),
    # (the host's own machine, or one not yet joined, deciding)
    ('host-negotiation', ('\t\t\t!network_game_server_client_machine_is_local(server, machine) &&\n', '')),
    ('host-negotiation', ('machine->connection && network_game_server_client_machine_is_joined_to_game(server, machine) &&',
                          'machine->connection &&')),
    # (the rules decided anew mid-round)
    ('host-negotiation', ('\treturn TEST_FLAG(server->game.cooperative_flags, _network_game_custom_edition_vehicles_bit);',
                          '\treturn network_game_port_custom_edition_vehicles_enabled(&server->game);')),
])
def test_negative_control_network(case, fault):
    status, output = run(build('custom_edition_vehicle_rules', generated(network_fault=fault)), case)
    assert status == CHECK_FAILED, output
