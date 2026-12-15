"""Headhunter and King share the score field. Only the active row may set it."""
import json
import re
import sys
from pathlib import Path
from xml.etree import ElementTree

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure
import port_settings


def generated(fault=None):
    source = read('port/linux/game/menu_functions.c')
    modes = read('port/linux/game/game_modes.c')
    engine = read('source/game/game_engine.h')
    rows = re.findall(r'\{ "(?:koth_score_to_win|skulls_to_win|indicator_options_radar display)_spinner",'
                      r'[^{}]*\{[^{}]*\} \},', source)
    assert len(rows) == 3
    code = '\n'.join([
        enum_with(engine, 'game_engine_none = 0'), enum_with(engine, '_game_mode_none = 0'),
        function(modes, 'game_modes_mode_engine'), function(modes, 'game_modes_variant_mode'),
        f"#define WIDGET_NAME_LENGTH {constant(source, 'WIDGET_NAME_LENGTH')}",
        enum_with(source, '_option_long,'), structure(source, 'gametype_option'),
        'static struct gametype_option const gametype_options[] = {', *rows, '};',
        *[function(source, name) for name in ('visible_set', 'gametype_option_named', 'gametype_option_value',
                                             'gametype_option_value_set', 'gametype_option_index', 'gametype_options_each')]])
    if fault:
        code = mutated(code, *fault)
    return (('under_test.inc', code),)


@pytest.mark.parametrize('fault', [None, ('if (!show)', 'if (FALSE)'),
                                   ('if (!skulls || option->values[index] != NONE)', 'if (TRUE)'),
                                   ('goal_radar), 0, 4,', 'goal_radar), 0, 3,')])
def test_gametype_editor(fault):
    status, output = run(build('headhunter_options', generated(fault)), 'edit')
    assert status == (CHECK_FAILED if fault else 0), output


def test_score_rows_and_help():
    base = port_settings.KOTH_EDIT
    menus = 'port/assets/menus/ce/'
    path = menus + base.replace('/', '.')
    rows = ElementTree.fromstring(read(path + '.xml')).find(f"widget[@name='{base}/koth_options_menu']")
    children = {row.get('widget').split('/')[-1]: row.get('y') for row in rows.findall('child')}
    assert children['op_score_to_win'] == children['op_skulls_to_win'] == '103'
    assert children['op_koth_multi_hill'] == '163' and children['op_time_limit'] == '193'
    manifest = json.loads(read('port/assets/menus/menus.json'))
    assert 'ce/' + base.replace('/', '.') + '.port.xml' in manifest['files']
    extra = ElementTree.fromstring(read(path + '.port.xml'))
    strings = ElementTree.fromstring(read(menus + 'strings.xml').encode('latin-1'))
    choices = extra.find(f"strings[@name='{base}/var_skulls_to_win']")
    help_text = strings.find(f"strings[@name='{base}/cap_koth']")
    for index, score in [(7, '25'), (10, '50')]:
        assert choices[index].get('text') == score and score in help_text[7 + index].get('text')
    assert help_text[7 + len(choices)].get('map') == '7'
    assert help_text[7 + len(choices) + 2 + 5].get('map') == '9'
    indicator = port_settings.INDICATOR_EDIT
    assert strings.find(f"strings[@name='{indicator}/var_radar display']")[3].get('text') == 'IN VIEW'
    assert strings.find(f"strings[@name='{indicator}/cap_indicator_options']")[4].get('map') == '3'


@pytest.mark.parametrize('fault', [None, 'minutes', 'zero-in-list', 'zero-in-lobby'])
def test_headhunter_rules(fault):
    modes = read('port/linux/game/game_modes.c')
    engine = read('source/game/game_engine.h')
    lobby = function(read('port/linux/game/menu_lobby.c'), 'lobby_rules')
    description = function(read('port/linux/game/menu_functions.c'), 'gametype_rules_text')
    if fault == 'minutes':
        lobby = mutated(lobby, 'case _game_mode_headhunter:', 'case -1:')
    if fault == 'zero-in-list':
        description = mutated(description, 'if (variant.universal_variant.score_to_win > 0)', 'if (TRUE)')
    if fault == 'zero-in-lobby':
        lobby = mutated(lobby, 'if (target <= 0)', 'if (FALSE)')
    # The game's wide printf takes a wide string for %s. ISO C spells it %ls.
    code = '\n'.join([
        enum_with(engine, 'game_engine_none = 0'), enum_with(engine, '_game_mode_none = 0'),
        *[function(modes, name) for name in ('game_modes_mode_engine', 'game_modes_variant_mode', 'game_modes_kind',
                                            'game_modes_kind_name', 'game_modes_variant_kind_name',
                                            'game_modes_variant_is_opence')],
        lobby, description]).replace('%s', '%ls')
    status, output = run(build('headhunter_rules', (('under_test.inc', code),)), 'rules')
    assert status == (CHECK_FAILED if fault else 0), output
