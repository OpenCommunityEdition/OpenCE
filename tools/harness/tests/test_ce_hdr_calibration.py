"""HDR Calibration in a Custom Edition map's Video Setup: its row, its patterns, its buttons and the way back."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure

CASES = ["row", "pattern", "between", "back", "frame"]
CONTROLS = {
    "focus-kept": (("focus += shown ? -1 : 1;", ";"), "row"),
    "row-stays": (("video_entries[VIDEO_CALIBRATION - 1] != NULL", "halo_hdr_calibration_available() != 0"), "row"),
    "buttons-pattern": (("row < VIDEO_CALIBRATION_ROWS)", "row < VIDEO_CALIBRATION_ROWS + 1)"), "pattern"),
    "values-swapped": (("video_number_shown(list, V_PAPER), video_number_shown(list, V_PEAK)",
                        "video_number_shown(list, V_PEAK), video_number_shown(list, V_PAPER)"), "pattern"),
    "unbounded": (("index >= 0 && index < video_choices[choice].count", "index >= 0"), "pattern"),
    "between-is-auto": (("if (!found && (choice", "if (FALSE && (choice"), "between"),
    "farthest": (("number < distance", "number > distance"), "between"),
    "low-is-auto": (("wanted <= 0.0", "wanted < 100.0"), "between"),
    "back-to-main": (("page == VIDEO_CALIBRATION ? VIDEO_HDR : VIDEO_MAIN", "VIDEO_MAIN"), "back"),
    "no-pattern": (("\t\tvideo_calibration_update(list);\n", ""), "frame"),
    "row-never-comes": (("\t\tvideo_hdr_update(list);\n", ""), "frame"),
    "any-list": (("list != ce_video_list", "list != ce_video_list && FALSE"), "frame"),
}
# The buttons, on the screen's whole code
BUTTON_CASES = ["cancel", "defaults", "ok", "whole-screen", "no-memory"]
BUTTON_CONTROLS = {
    "cancel-keeps": (("if (video_page != VIDEO_CALIBRATION)\n\t\tvideo_capture(list);", "video_capture(list);"), "cancel"),
    "parent-forgotten": (("if (video_page != VIDEO_CALIBRATION)\n\t\tvideo_capture(list);",
                          "video_values_read(FALSE);"), "cancel"),
    "defaults-held": (("selected_index = video_value_index(choice, TRUE)",
                       "selected_index = video_choices[choice].value = video_value_index(choice, TRUE)"), "cancel"),
    "defaults-everywhere": (("if (video_page == VIDEO_CALIBRATION)\n\t\t\tvideo_calibration_defaults(list);",
                             "if (FALSE)\n\t\t\t;"), "defaults"),
    "defaults-as-loaded": (("video_value_index(choice, TRUE)", "video_value_index(choice, FALSE)"), "defaults"),
    "ok-saves-the-parents": (("if (video_page == VIDEO_CALIBRATION && video_places[choice] == NONE)", "if (FALSE)"), "ok"),
    "ok-saves-one": (("video_places[choice] == NONE)\n\t\t\tcontinue;", "choice != V_PEAK)\n\t\t\tcontinue;"), "ok"),
    "own-rows-on-every-page": (("video_page == VIDEO_CALIBRATION && video_places[choice] == NONE",
                                "video_places[choice] == NONE"), "whole-screen"),
}


def generated(control=None):
    menu = read("port/linux/game/custom_edition_menu_settings.inl")
    table = menu[menu.index("#define VIDEO_CALIBRATION_ROWS"):]
    code = "\n".join([
        table[:table.index("\n};") + 3],
        function(read("port/linux/game/menu_functions.c"), "sibling_index"),
        function(read("port/linux/game/menu_functions.c"), "text_is_number"),
    ] + [function(menu, name) for name in (
        "video_brightness_nearest", "video_value_index", "video_values_read", "video_page_parent", "video_hdr_update", "video_number_shown", "video_calibration_update", "video_pages_update",
        "video_leave")])
    if control:
        code = mutated(code, *CONTROLS[control][0])
    return (("pages.inc", enum_with(menu, "VIDEO_CALIBRATION")), ("calibration.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("ce_hdr_calibration", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("ce_hdr_calibration", generated(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def screen(control=None):
    """all of the screen's code, from its first comment to its last function, with what it shares with the others"""
    menu = read("port/linux/game/custom_edition_menu_settings.inl")
    settings = read("port/linux/game/menu_functions.c")
    last = function(menu, "pc_menu_video_function")
    names = menu[menu.index("static wchar_t const *const settings_open_names"):]
    code = "\n".join(
        [function(settings, name) for name in ("descendant", "named", "screen_of", "sibling_index", "text_is_number")]
        + [function(menu, name) for name in ("settings_list", "settings_button_bar", "settings_focus_row",
                                             "settings_discard_rows", "settings_replace_rows", "row_spinner")]
        + [structure(menu, "settings_row"), names[:names.index(";") + 1],
           menu[menu.index("#define VIDEO_MAX"):menu.index(last) + len(last)]])
    if control:
        code = mutated(code, *BUTTON_CONTROLS[control][0])
    return (("functions.inc", enum_with(read("port/linux/game/custom_edition_menu.h"), "_halo_pc_function_video_init")),
            ("video.inc", code))


@pytest.mark.parametrize("case", BUTTON_CASES)
def test_buttons(case):
    status, output = run(build("ce_hdr_calibration_buttons", screen()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", BUTTON_CONTROLS)
def test_buttons_negative_control(control):
    status, output = run(build("ce_hdr_calibration_buttons", screen(control)), BUTTON_CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_same_rows_as_the_ports_screen():
    """the same settings, in the same order, with the same help, as the port's own calibration screen"""
    import port_settings
    menu = read("port/linux/game/custom_edition_menu_settings.inl")
    rows = port_settings.SCREENS["video_settings/hdr_calibration"]["rows"]
    table = menu[menu.index("video_calibration_rows[VIDEO_CALIBRATION_ROWS]"):]
    table = table[:table.index("\n};")]
    assert [row[1] for row in rows] == ["display.hdr_peak_brightness", "display.hdr_paper_white"]
    assert table.index("V_PEAK") < table.index("V_PAPER")
    for row in rows:
        assert row[3].replace("\n", "\\r\\n") in table, row[3]
    entries = function(menu, "video_build")
    assert "index + 1 == VIDEO_CALIBRATION && !halo_hdr_calibration_available()" in entries
