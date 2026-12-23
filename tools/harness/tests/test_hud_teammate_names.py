"""F3 (controls.teammate_names) hides teammates' names above their heads and shows them again."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

# a fault, and the case that must catch it
NEGATIVE_CONTROLS = {
    "every-frame-held": (("was_down = down;", "was_down = FALSE;"), "toggle"),
    "hidden-at-start": (("hidden = FALSE;", "hidden = TRUE;"), "toggle"),
    "enemies-hidden-too": (("!ally && setting == _player_names_allies", "!teammates_shown"), "toggle"),
}


def generated(fault=None):
    hud = read("source/interface/hud.c")
    code = "\n".join((function(read("port/linux/src/port_config.c"), "config_f3_bound"),
                      function(read("port/linux/src/xinput_sdl.c"), "halo_teammate_names_shown"),
                      function(hud, "hud_draw_player_names")))
    return (("under_test.inc", mutated(code, *fault) if fault else code),
            ("halo_keyboard.h", read("port/linux/include/halo_keyboard.h")))


@pytest.mark.parametrize("case", ["toggle", "settings", "upgrade"])
def test_case(case):
    status, output = run(build("hud_teammate_names", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("hud_teammate_names", generated(fault)), case)
    assert status == CHECK_FAILED, f"a fault ({control}) passed '{case}': the test cannot see it"


def test_key_and_labels():
    """The key is F3, and each control has its name and label in the tables that go by its place."""
    actions = re.search(r"enum halo_keyboard_action\n\{(.*?)\n\};", read("port/linux/include/halo_keyboard.h"), re.S)
    names = [name.lower() for name in re.findall(r"^\tHALO_KEYBOARD_(\w+)", actions.group(1), re.M)]
    table = re.search(r"binding_settings\[.*?\n\{(.*?)\n\};", read("port/linux/src/xinput_sdl.c"), re.S).group(1)
    assert re.findall(r'"controls\.(\w+)"', table) == names

    assert re.search(r'"controls\.teammate_names", _config_string, "\\"F3\\""', read("port/linux/src/port_config.c"))

    menus = read("port/linux/game/menu_functions.c")
    controls = re.search(r"\} const controls\[\] =\n\{(.*?)\n\};", menus, re.S).group(1)
    rows = re.findall(r'\{ "controls\.(\w+)", L"([^"]+)", (\d) \}', controls)
    assert sorted(row[0] for row in rows) == sorted(names)
    limit = int(re.search(r"#define CONTROL_ROWS (\d+)", menus).group(1))
    assert all(sum(row[2] == group for row in rows) <= limit for group in "0123")
    strings = re.search(r"control_label_strings\[\] =\n\{(.*?)\n\};", menus, re.S).group(1).replace(",", " ").split()
    assert len(strings) == len(rows)
    labels = re.findall(r'L"([^"]+)"', re.search(r"control_labels\[\] =\n\{(.*?)\n\};",
                                                read("source/interface/ui_widget.c"), re.S).group(1))
    for (_, label, _), string in zip(rows, strings):
        if string.startswith("0x70"):
            assert labels[int(string, 16) - 0x7000] == label
