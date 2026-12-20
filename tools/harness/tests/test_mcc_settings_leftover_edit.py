"""MCC Settings discards abandoned edits and keeps its controller across a Gamepads save."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, read, run  # noqa: E402

CASES = ["nothing-edited", "leftover-profile", "leftover-gametype", "leftover-no-active",
         "split-screen", "gamepads", "other-editor"]
FUNCTIONS = ("mcc_ui_settings_profile_released", "mcc_ui_settings_controller",
             "mcc_ui_settings_profile_reopen", "mcc_ui_settings_begin", "mcc_ui_settings_close")
END = "player_ui_end_editing_profile();"
REFUSE = "if (player_ui_get_edit_player_profile() || player_ui_get_edit_playlist_profile()) return FALSE;"
REUSE = """if (player_ui_get_edit_player_profile() &&
            player_ui_get_edit_profile_index() == player_ui_get_active_player_profile_index(controller)) {
        mcc_settings_controller = controller;
        return TRUE;
    }"""


def generated(fault=None):
    source = read("port/linux/game/mcc_ui.c")
    code = "\n".join(function(source, name) for name in FUNCTIONS)
    code += "\n" + function(read("port/linux/game/menu_functions.c"), "profile_settings_save")
    if fault:
        # Only the first end of editing discards the previous map's changes.
        code = code.replace(*fault, 1)
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("mcc_settings_leftover_edit", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("fault,case", [
    ((END, REFUSE), "leftover-profile"),
    ((END, REFUSE), "leftover-gametype"),
    ((END, REUSE), "leftover-profile"),
    ((END, ""), "leftover-no-active"),
    (("local_player_count() != 1", "FALSE"), "split-screen"),
    (("mcc_ui_settings_controller();", "NONE;"), "gamepads"),
])
def test_negative_control(fault, case):
    status, output = run(build("mcc_settings_leftover_edit", generated(fault)), case)
    assert status == CHECK_FAILED, output
