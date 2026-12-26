"""display.dithering: values between the window's steps keep their mean, values on one stay there, and its rows."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run

CONTROLS = {
    # (plain rounding: the bands that dithering is for)
    "rounded": (("0.96875 * noise", "0.484375"), "between"),
    # (noise a whole step wide: grain on the HUD)
    "too-wide": (("0.96875 * noise", "1.1 * noise"), "exact"),
}


def shader(control=None, steps=255):
    source = read("port/linux/src/xgpu_post.c")
    start = source.index("static const char present_source[] =")
    lines = re.findall(r'^\t"(.*)"', source[start:source.index("\n\n", start)], re.M)
    text = "".join(lines).replace("\\n", "\n").replace("\\t", "\t")
    code = function(text, "dithered")
    return (("dithered.inc", mutated(code, *CONTROLS[control][0]) if control else code),
            ("steps.inc", f"#define WINDOW_STEPS {steps}.0f\n"))


@pytest.mark.parametrize("steps", [255, 1023])
@pytest.mark.parametrize("case", ["exact", "between"])
def test_case(case, steps):
    status, output = run(build("dithering", shader(steps=steps)), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("dithering", shader(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_off_by_default_and_in_the_menus():
    import port_settings
    assert re.search(r'"display\.dithering", _config_boolean, "false", [^\n]*_platform_desktop,',
                     read("port/linux/src/port_config.c"))
    row = port_settings.SCREENS["video_settings/screen_effects"]["rows"][-1]
    assert row[:3] == ("DITHERING:", "display.dithering", port_settings.ON_OFF) and row[4] == "desktop"
    # (Custom Edition maps: the rows and their choices are in the same order)
    settings = read("port/linux/game/custom_edition_menu_settings.inl")
    names = re.findall(r"V_\w+", settings[settings.index("V_MODE,"):settings.index("\n};", settings.index("V_MODE,"))])
    rows = settings[settings.index("video_rows[VIDEO_CHOICES]"):]
    keys = re.findall(r'\{ "([\w.]+)", L"', rows[:rows.index("\n};")])
    assert len(names) == len(keys) == int(re.search(r"#define VIDEO_CHOICES (\d+)", settings)[1])
    assert keys[names.index("V_DITHER")] == "display.dithering"
    assert keys[names.index("V_DEPTH")] == "display.color_depth"
