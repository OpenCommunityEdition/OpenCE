"""display.draw_distance as the camera's far clip distance (port/linux/game/draw_distance.c): put in place as a map
loads and when it changes, a value the console or a script set kept until then; and the menus' rows for it, which
keep a distance config.toml has that is none of their choices as its own."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run, structure

CASES = ["stock", "first-frame", "map-start", "changed", "console-kept", "next-map", "range"]
CONTROLS = {
    "console-overwritten": (("if (draw_distance_read && distance == draw_distance_applied)\n\t\treturn;\n", ""),
                            "console-kept"),
    "map-start-skipped": (("\tdraw_distance_apply(draw_distance_setting());\n", ""), "next-map"),
    "unpinned": (("return PIN(distance, DRAW_DISTANCE_MINIMUM, DRAW_DISTANCE_MAXIMUM);", "return distance;"),
                 "range"),
}
MENU_VALUES = [("DEFAULT", "1024"), ("MEDIUM", "2048"), ("HIGH", "4096")]
MENU_CONTROLS = {
    # (Custom Edition's row without the distance's own choice: shown as Default, which Defaults leaves)
    "custom-edition-choice-missing": ("video_choice_add(choice, value, value);", ";"),
    # (the main menu's without it: its choices not Custom Edition's)
    "main-menu-choice-missing": ("count += split(value, pieces + count);", ";"),
    # (High's distance taken for a distance of its own)
    "preset-taken-for-own": ("distance != 4096.0", "TRUE"),
}


def generated(control=None):
    cseries = read("source/cseries/cseries.h")
    code = "\n".join(re.findall(r"^#define (?:CEILING|PIN)\(.*$", cseries, re.M))
    # (the file whole, its includes left out: the fake world declares what they would)
    code += "\n" + re.sub(r"^#include .*$", "", read("port/linux/game/draw_distance.c"), flags=re.M)
    code = code.replace("\r\n", "\n")
    if control:
        code = mutated(code, *CONTROLS[control][0])
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("draw_distance", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("draw_distance", generated(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def menus(control=None):
    import port_settings
    menu = read("port/linux/game/custom_edition_menu_settings.inl")
    settings = read("port/linux/game/menu_functions.c")
    tags = read("port/linux/game/menu_tags.c")
    spinner = ", ".join('"' + "|".join(column) + '"' for column in zip(*MENU_VALUES))
    code = "\n".join([function(settings, name) for name in
                      ["text_is_number", "pc_menu_custom_reticle_size", "pc_menu_custom_draw_distance",
                       "setting_value_index"]] +
                     [function(tags, name) for name in ["split", "spinner_split"]] +
                     [function(menu, name) for name in
                      ["video_choice_add", "video_choice_list", "video_draw_distance_choices",
                       "video_brightness_nearest", "video_value_index", "video_values_read", "video_save"]])
    if control:
        code = mutated(code, *MENU_CONTROLS[control])
    return (("choice.inc", structure(menu, "video_choice")), ("setting.inc", structure(settings, "pc_menu_setting")),
            ("menu.inc", code), ("spinner.inc", spinner))


def test_menus_keep_a_distance_none_of_their_choices():
    status, output = run(build("draw_distance_menu", menus()), "")
    assert status == 0, output


@pytest.mark.parametrize("control", MENU_CONTROLS)
def test_menus_negative_control(control):
    status, output = run(build("draw_distance_menu", menus(control)), "")
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_default_is_the_games_own():
    defaults = re.search(r"rasterizer_global_defaults =\s*\{\s*([^}]*)\}", read("source/rasterizer/rasterizer.c"))
    far_clip_distance = defaults.group(1).split(",")[1].strip()
    assert far_clip_distance == "1024.f"
    assert '{ "display.draw_distance", _config_integer, "1024", "HALO_DRAW_DISTANCE"' in \
        read("port/linux/src/port_config.c")
    assert "| `display.draw_distance` | `1024` | `HALO_DRAW_DISTANCE` |" in read("port/linux/README.md")


def test_graphics_row():
    import port_settings
    screen = port_settings.SCREENS["video_settings/graphics"]
    row = next(row for row in screen["rows"] if row[1] == "display.draw_distance")
    assert row[0] == "DRAW DISTANCE:" and row[2] == MENU_VALUES and row[4] is None
    # (the desktop's places, the most of any platform: its last clear of the help)
    places = len([row for row in screen["rows"] if row[4] is None or "desktop" in row[4].split()])
    places += len([category for category in screen["categories"] if len(category) < 4 or "desktop" in category[3]])
    assert 73 + screen["spacing"] * (places - 1) + 28 <= screen["help_top"]


def test_custom_edition_row():
    """A Custom Edition map's own video screen (custom_edition_menu_settings.inl) offers the same values."""
    source = read("port/linux/game/custom_edition_menu_settings.inl")
    members = re.search(r"enum\s*\{\s*(V_MODE,.*?)\};", source, re.S).group(1).replace("\n", " ").split(",")
    members = [member.strip() for member in members if member.strip()]
    rows = re.findall(r'\{ "(display\.[a-z_]+)", L"([^"]*)",',
                      re.search(r"video_rows\[VIDEO_CHOICES\] =\s*\{(.*?)\n\};", source, re.S).group(1))
    assert len(members) == len(rows) == int(re.search(r"#define VIDEO_CHOICES (\d+)", source).group(1))
    assert rows[members.index("V_DRAW")] == ("display.draw_distance", "DRAW DISTANCE:")
    values = ";".join(f"{shown}:{value}" for shown, value in MENU_VALUES)
    assert f'video_choice_list(choice, "{values}");' in function(source, "video_draw_distance_choices")
    assert "video_draw_distance_choices(&video_choices[V_DRAW]);" in function(source, "video_choices_read")
