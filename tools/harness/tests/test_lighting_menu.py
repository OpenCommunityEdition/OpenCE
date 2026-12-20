"""Grouped ON/OFF controls only write on Save; migration is tested separately."""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run, function, structure


def test_groups():
    source = re.sub(r'^#include.*$', '', read('port/linux/game/lighting_menu.c'), flags=re.M)
    import port_settings
    tags = read('port/linux/game/menu_tags.c')
    choices = port_settings.SCREENS['video_settings/shadows']['rows'][0][2]
    spinner = ', '.join('"' + '|'.join(column) + '"' for column in zip(*choices))
    source += function(tags, 'split') + function(tags, 'spinner_split')
    menus = read('port/linux/game/menu_functions.c')
    names = ('text_is_number', 'spinner_item', 'setting_value_index', 'setting_text', 'setting_write', 'setting_load', 'setting_save', 'setting_changed_save', 'setting_default_show', 'descendant', 'named', 'focus_row', 'shadow_setting_choice', 'shadow_rows_show')
    source += '\n' + '\n'.join(function(menus, name) for name in names)
    status, output = run(build('lighting_menu', (('under_test_types.inc', structure(menus, 'pc_menu_setting')), ('under_test.inc', source), ('spinner.inc', spinner))), 'groups')
    assert status == 0, output
