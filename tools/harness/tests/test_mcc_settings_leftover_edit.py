"""An MCC map's pause menu Settings opens whatever an earlier map's Settings left being edited."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

CASES = ["nothing-edited", "leftover-profile", "leftover-gametype", "leftover-no-active", "split-screen"]
FUNCTIONS = ("mcc_ui_settings_profile_released", "mcc_ui_settings_close", "mcc_ui_settings_begin")
END_LEFTOVER = "        player_ui_end_editing_profile();\n    mcc_settings_controller = NONE;"

# a fault in mcc_ui_settings_begin, and the case that must catch it
NEGATIVE_CONTROLS = {
    "refused": ((END_LEFTOVER, "        return FALSE;\n    mcc_settings_controller = NONE;"), "leftover-profile"),
    "gametype-refused": ((END_LEFTOVER, "        return FALSE;\n    mcc_settings_controller = NONE;"),
                         "leftover-gametype"),
    "not-ended": ((END_LEFTOVER, "        ;\n    mcc_settings_controller = NONE;"), "leftover-no-active"),
    "split-screen-opens": ((" || local_player_count() != 1", ""), "split-screen"),
}


def generated(control=None):
    source = read("port/linux/game/mcc_ui.c")
    text = ""
    for name in FUNCTIONS:
        code = function(source, name)
        if control and name == "mcc_ui_settings_begin":
            code = mutated(code, *NEGATIVE_CONTROLS[control][0])
        if not code.startswith("static"):
            code = "static " + code
        text += code + "\n"
    return (("under_test.inc", text),)


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("mcc_settings_leftover_edit", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    status, output = run(build("mcc_settings_leftover_edit", generated(control)), NEGATIVE_CONTROLS[control][1])
    assert status == CHECK_FAILED, f"a fault ({control}) passed: the test cannot see it"
