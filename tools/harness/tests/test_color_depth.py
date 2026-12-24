"""display.color_depth: a 10-bit window where the display takes one, one of 8 bits where it or the driver does not, the
back buffer's format for it, and Color Depth's rows in Video Setup."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ["window", "displays", "refused", "offered", "format", "menu", "web"]
CONTROLS = {
    "display-ignored": ("window.inc", ("if (!bits || bits >= 10)", "if (bits >= 0)"), "window"),
    "refused-for-ever": ("window.inc", ("\tplatform_window_color = _window_color_8_bit;\n", ""), "refused"),
    "cannot-turn-off": ("window.inc", ("return config_integer(\"display.color_depth\") >= 10;", "return FALSE;"),
                        "offered"),
    "still-offered": ("window.inc", ("return config_integer(\"display.color_depth\") >= 10;", "return TRUE;"),
                      "offered"),
    "drawn-in-8-bits": ("format.inc", ("return GL_RGBA16;", "return GL_RGBA8;"), "format"),
}


def generated(control=None, web=False):
    platform = read("port/linux/src/sdl_platform.c")
    desktop = platform[platform.index("static int platform_window_color ="):]
    menu = read("port/linux/game/menu_functions.c")
    files = {
        "window.inc": "\n".join([
            "#define HALO_WEB 1" if web else "",
            enum_with(platform, "_window_color_none"),
            desktop.splitlines()[0],
            function(platform, "platform_fullscreen_kind_apply"),
            function(desktop, "platform_ten_bit_window_place"),
        ] + [function(desktop, name) for name in (
            "platform_ten_bit_color_offered", "platform_window_color_setting", "platform_window_color_attributes",
            "platform_window_color_refused")]),
        "menu.inc": "\n".join(function(menu, name) for name in (
            "descendant", "named", "focus_row", "sibling_index", "color_depth_row_show")),
        "ce.inc": function(read("port/linux/game/custom_edition_menu_settings.inl"), "video_display_update"),
        "format.inc": function(read("port/linux/src/d3d8_gl.c"), "back_buffer_format"),
    }
    if control:
        name, change, _ = CONTROLS[control]
        files[name] = mutated(files[name], *change)
    return tuple(files.items())


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("color_depth", generated(web=case == "web")), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("color_depth", generated(control)), CONTROLS[control][2])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_menu_rows():
    import port_settings
    rows = port_settings.SCREENS["video_settings/display"]["rows"]
    # (last, so that hiding it leaves no gap)
    assert rows[-1][:3] == ("COLOR DEPTH:", "display.color_depth", [("8-BIT", "8"), ("10-BIT", "10")])
    assert rows[-1][4] == "desktop"
    custom_edition = read("port/linux/game/custom_edition_menu_settings.inl")
    assert '"8-BIT:8;10-BIT:10"' in custom_edition
    assert re.search(r'"display.color_depth", L"COLOR DEPTH:",\s+L"[^"]+", VIDEO_DISPLAY', custom_edition)
    assert "platform_ten_bit_color_offered()" in function(custom_edition, "video_build")
