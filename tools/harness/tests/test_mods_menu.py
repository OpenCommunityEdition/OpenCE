"""Keep the mod list alive while Community Maps owns the controls."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run


def mods_menu(fault=None):
    menu = read("port/linux/game/menu_functions.c")
    mods = read("port/linux/src/port_mods.c")
    math = read("source/math/integer_math.c")
    tabs = re.sub(r"^#include .*$", "", read("port/linux/game/menu_mods.c"), flags=re.M)
    end = menu.index("} mods_screen;") + len("} mods_screen;")
    code = "\n".join([
        enum_with(read("source/input/input.h"), "_gamepad_analog_button_white"),
        enum_with(menu, "NUMBER_OF_MOD_TEXT_BOXES"), enum_with(menu, "_port_mod_unplayable"),
        f"#define MOD_ROWS {constant(menu, 'MOD_ROWS')}",
        menu[menu.rindex("static struct\n{", 0, end):end],
        function(math, "set_rectangle2d"), function(math, "offset_rectangle2d"), tabs,
        *(function(mods, f) for f in ("mod_on", "port_mods_on", "port_mods_count", "port_mods_at",
                                     "port_mods_move", "port_mods_turn")),
        *(function(menu, f) for f in ("pc_menu_mods_active", "pc_menu_map_selection_active", "mod_row",
                                     "mod_row_place", "mod_at_place", "mods_screen_reset", "mods_toggle",
                                     "mods_move", "mods_save")),
        function(read("source/interface/ui_widget.c"), "ui_widget_map_selection_active"),
    ])
    if fault:
        code = mutated(code, *fault)
    return build("mods_menu", (("under_test.inc", code),))


@pytest.mark.parametrize("case", ["switch", "targets", "back", "empty", "keyboard"])
def test_mods_menu(case):
    status, output = run(mods_menu(), case)
    assert status == 0, output


def test_switch_detects_dropped_selection():
    status, output = run(mods_menu(("mods_menu.community = !mods_menu.community;",
                                   "mods_menu.community = !mods_menu.community; mods_screen.chosen = 0;")), "switch")
    assert status == CHECK_FAILED, output
