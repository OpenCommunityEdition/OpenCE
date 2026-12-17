"""A gametype's FRAG GRENADES and PLASMA GRENADES (Item Options, a dedicated server's frag_grenades and
plasma_grenades): the grenades of each kind every player spawns with, 0 to 4, over the game's own count (the most a
player carries with four players or fewer, two with five to eight, one with nine or more, then the map's starting
equipment and the weapon set's), never more than a player carries; DEFAULT, or a value no build knows, keeps the
game's own (game_engine.c's game_engine_postspawn_player_update)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure

# (the gametype's frag grenades, as game_engine.c sets them after the weapon set's and the map's)
FRAG = ('\t\t\tstarting_fragmentation_grenade_count = game_engine_starting_grenade_count(\n'
        '\t\t\t\tgame_variant_options_get()->starting_fragmentation_grenades,\n'
        '\t\t\t\tstarting_fragmentation_grenade_count,\n'
        '\t\t\t\tfragmentation_grenade);\n')

CASES = ['stock', 'counts', 'over_weapon_set', 'over_map', 'carry_limit', 'out_of_range', 'infinite',
         'custom_loadout']


def generated(fault=None):
    header = read('source/game/game_engine.h')
    engine = read('source/game/game_engine.c')
    units = read('source/units/units.h')
    enums = '\n'.join([
        enum_with(header, '_game_engine_disable_integrated_lights_bit'),
        enum_with(header, '_game_variant_draw_object_in_motion_sensor_bit = 0'),
        enum_with(header, '_loadout_category = 0'), enum_with(header, '_variant_vehicle_warthog = 0'),
        enum_with(header, '_starting_grenades_game = 0'),
        enum_with(engine, '_game_engine_9_or_more_players_bit = 3'),
        enum_with(engine, '_game_engine_weapons_normal = 0'),
        enum_with(units, '_unit_grenade_human_fragmentation = 0')]) + '\n'
    structures = '\n'.join([structure(header, 'universal_variant'), structure(header, 'game_variant_options')]) + '\n'
    code = '\n'.join([function(engine, 'game_engine_starting_grenade_count'),
                      function(engine, 'game_engine_postspawn_player_update')])
    for before, after in fault or ():
        code = mutated(code, before, after)
    return (('enums.inc', enums), ('structures.inc', structures), ('under_test.inc', code))


@pytest.mark.parametrize('case', CASES)
def test_case(case):
    status, output = run(build('starting_grenades', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('case, fault', [
    # (the gametype's counts not read: the game's own always)
    ('counts', [('\tif (starting_grenades == _starting_grenades_game ||', '\tif (1 ||')]),
    # (a count kept as itself, not one more than it: one more grenade than chosen)
    ('counts', [('MIN(starting_grenades - 1, grenade->maximum_count)', 'MIN(starting_grenades, grenade->maximum_count)')]),
    # (more than a player carries)
    ('carry_limit', [('MIN(starting_grenades - 1, grenade->maximum_count)', '(starting_grenades - 1)')]),
    # (a value no build knows taken as a count)
    ('out_of_range', [(' || starting_grenades >= NUMBER_OF_STARTING_GRENADES_VALUES', '')]),
    # (the frags chosen before the weapon set's, which then takes them away)
    ('over_weapon_set', [(FRAG, ''), ('\t\t\tswitch (global_variant.universal_variant.weapon_set)',
                                       FRAG + '\t\t\tswitch (global_variant.universal_variant.weapon_set)')]),
    # (the frags chosen before the map's starting equipment, which then takes them away)
    ('over_map', [(FRAG, ''), ('\t\t/* port: a custom loadout\'s weapons',
                               FRAG + '\t\t/* port: a custom loadout\'s weapons')]),
    # (the stock counts changed: plasma grenades given where the game gives none)
    ('stock', [('\t\tlong starting_plasma_grenade_count = 0;', '\t\tlong starting_plasma_grenade_count = 1;')]),
])
def test_negative_control(case, fault):
    status, output = run(build('starting_grenades', generated(fault)), case)
    assert status == CHECK_FAILED, output
