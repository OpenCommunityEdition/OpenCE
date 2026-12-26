"""HDR Calibration in a Custom Edition map's Video Setup: its row, its patterns and the way back."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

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


def generated(control=None):
    menu = read("port/linux/game/custom_edition_menu_settings.inl")
    table = menu[menu.index("#define VIDEO_CALIBRATION_ROWS"):]
    code = "\n".join([
        table[:table.index("\n};") + 3],
        function(read("port/linux/game/menu_functions.c"), "sibling_index"),
        function(read("port/linux/game/menu_functions.c"), "text_is_number"),
    ] + [function(menu, name) for name in (
        "video_brightness_nearest", "video_values_read", "video_page_parent", "video_hdr_update", "video_number_shown", "video_calibration_update", "video_pages_update",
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
