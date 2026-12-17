"""The main menu's switch between the Xbox's menus and the PC version's: Y or a click on the Xbox's main menu (its line
shown for five seconds), User Interface's MAIN MENU on the way back to the main menu, and ui.map loaded again once only."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, mutated, read, run, structure


def generated(fault=None):
    input_header = read('source/input/input.h')
    types = '\n'.join([enum_with(input_header, 'MAXIMUM_GAMEPADS'),
                       enum_with(input_header, '_gamepad_analog_button_y'),
                       enum_with(input_header, 'NUMBER_OF_GAMEPAD_STICKS'),
                       structure(input_header, 'gamepad_state')])
    code = re.sub(r'^#include .*$', '', read('port/linux/game/menu_switch.c'), flags=re.M)
    if fault:
        code = mutated(code, *fault)
    return (('under_test_types.inc', types), ('under_test.inc', code))


@pytest.mark.parametrize('case', ['pc_loaded_stays', 'xbox_y', 'video_setup', 'not_now', 'line_fades', 'click',
                                  'campaign_transition', 'touch_return'])
def test_case(case):
    status, output = run(build('menu_switch', generated()), case)
    assert status == 0, output


@pytest.mark.parametrize('fault,case', [
    # (the choice ui.map was loaded with not taken as display.menus' now: the
    # PC version's menus loaded again every frame)
    (('\t\tmenu_switch.pc_chosen = menu_switch.pc_menus;\n', ''), 'pc_loaded_stays'),
    (('state->buttons[_gamepad_analog_button_y] == 1', 'state->buttons[_gamepad_analog_button_y]'), 'xbox_y'),
    (('return definition_tag_index == menu_switch.main_menu_tag;', 'return TRUE;'), 'video_setup'),
    (('if (menu_switch_pc_chosen() == menu_switch.pc_menus)', 'if (FALSE)'), 'video_setup'),
    (('network_game_is_active() || ', ''), 'not_now'),
    (('y < menu_switch_click_bounds.y0 || ', ''), 'click'),
    (('if (elapsed >= MENU_SWITCH_LINE_MILLISECONDS)\n\t\treturn 0.0f;\n', ''), 'line_fades'),
    (('\t\tmenu_switch.main_menu_focused = FALSE;\n\t\treturn FALSE;', '\t\treturn FALSE;'), 'line_fades'),
])
def test_negative_control(fault, case):
    status, output = run(build('menu_switch', generated(fault)), case)
    assert status == CHECK_FAILED, output
