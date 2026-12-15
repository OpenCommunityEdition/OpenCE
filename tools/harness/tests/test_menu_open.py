"""Opening a menu directly at startup must wait for the game's profile enumeration."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run


@pytest.mark.parametrize('fault', [False, True])
def test_menu_open(fault):
    code = function(read('source/interface/ui_widget.c'), 'ui_widget_port_wait_for_profiles')
    code += '\n' + function(read('port/linux/game/menu_tags.c'), 'pc_menus_root_name')
    if fault:
        code = mutated(code, 'if (!ui_widget_port_wait_for_profiles())', 'if (FALSE)')
    status, output = run(build('menu_open', (('under_test.inc', code),)), 'startup')
    assert status == (CHECK_FAILED if fault else 0), output
