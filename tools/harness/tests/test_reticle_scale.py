"""The reticle's size apart from the field of view (port/linux/game/view_fov.c, display.reticle_scale): its multiple
at any view, the field of view's own scale by default, its menu rows, and the HUD's one place that scales it."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run, structure

CASES = ["match", "fixed", "range", "live", "split", "ratio-kept"]
CONTROLS = {
    # the view's scale used whatever display.reticle_scale is
    "fixed-ignored": (("if (multiple != 0.0f)", "if (FALSE)"), "fixed"),
    # the default no longer following the view
    "ratio-ignored": (("return render_fov_reticle_scale(local_player_index);", "return 1.0f;"), "match"),
    # a multiple outside the range accepted
    "no-range": (("value >= 0.25 && value <= 4.0", "value >= 0.0 && value <= 4.0"), "range"),
    # the setting read once, a change needing a restart
    "stale": (("if (!initialized || read_at != changes)", "if (!initialized || read_at == ~0ul)"), "live"),
}


def state(source):
    return "\n".join(line for line in source.splitlines()
                     if line.startswith(("static real reticle_scales[", "static real authored_vertical[")))


def generated(control=None):
    source = read("port/linux/game/view_fov.c")
    code = "\n".join([state(source)] + [function(source, name) for name in
                                        ("reticle_scale_setting", "render_fov_reticle_scale", "render_reticle_scale")])
    if control:
        code = mutated(code, *CONTROLS[control][0])
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("reticle_scale", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("reticle_scale", generated(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_hud_scales_only_the_centre_crosshair():
    draw = function(read("source/interface/hud_draw.c"), "hud_draw_bitmap_with_meter")
    assert "absolute_placement->corner == _hud_anchor_center ?" in draw
    assert "render_reticle_scale(render.local_player_index) : 1.0f" in draw
    assert "render_fov_reticle_scale" not in draw


def test_fog_keeps_the_view_ratio():
    """The fog asks whether the view is the stock one (view_fov.c's ratio), not the reticle's size."""
    assert "render_fov_reticle_scale(render.local_player_index) != 1.0f" in \
        read("source/rasterizer/xbox/rasterizer_xbox_environment_fog.c")


def test_menu_row():
    import port_settings
    screen = port_settings.SCREENS["video_settings/fov_viewmodels"]
    rows = screen["rows"]
    assert rows[0][1] == "display.fov" and rows[1][1] == "display.reticle_scale"
    assert [label for label, value in rows[1][2]] == ["MATCH FOV"] + [f"{n}%" for n in range(50, 201, 10)]
    assert [value for label, value in rows[1][2]] == ["0"] + [f"{n / 100:g}" for n in range(50, 201, 10)]
    # (its 28px row clears the help at 350, as the screen's others do)
    assert 73 + screen["spacing"] * (len(rows) - 1) + 28 <= 350
    assert '{ "display.reticle_scale", _config_real, "0.0", "HALO_RETICLE_SCALE"' in \
        read("port/linux/src/port_config.c")
    assert "| `display.reticle_scale` | `0.0` | `HALO_RETICLE_SCALE` |" in read("port/linux/README.md")


def test_custom_edition_row():
    """The Custom Edition menus' own video screen lists the same rows (custom_edition_menu_settings.inl)."""
    source = read("port/linux/game/custom_edition_menu_settings.inl")
    choices = int(re.search(r"#define VIDEO_CHOICES (\d+)", source).group(1))
    members = ["V_MODE"] + [part.strip() for part in
                            re.search(r"enum\s*\{\s*V_MODE,(.*?)\};", source, re.S).group(1)
                            .replace("\n", " ").split(",") if part.strip()]
    assert len(members) == choices
    rows = re.search(r"video_rows\[VIDEO_CHOICES\] =\s*\{(.*?)\n\};", source, re.S).group(1)
    entries = re.findall(r'\{ "(display\.[a-z_]+)", L"([^"]*)",', rows)
    assert len(entries) == choices
    assert entries[members.index("V_RETICLE")] == ("display.reticle_scale", "RETICLE:")
    assert 'video_reticle_choices(&video_choices[V_RETICLE]);' in source


def test_passenger_reticle_stays_on_projected_shot():
    geometry = function(read("source/interface/hud_draw.c"), "hud_draw_bitmap_internal")
    offset = function(read("port/linux/game/passenger_camera.c"), "passenger_camera_reticle_offset")
    status, output = run(build("reticle_geometry", (("geometry.inc", offset + geometry),)), "")
    assert status == 0, output


def test_custom_edition_reticle_load_save_and_defaults():
    import port_settings
    menu = read("port/linux/game/custom_edition_menu_settings.inl")
    settings = read("port/linux/game/menu_functions.c")
    tags = read("port/linux/game/menu_tags.c")
    choices = port_settings.SCREENS["video_settings/fov_viewmodels"]["rows"][1][2]
    spinner = ', '.join('"' + '|'.join(column) + '"' for column in zip(*choices))
    functions = ["video_choice_add", "video_reticle_choices", "video_brightness_nearest", "video_value_index",
                 "video_values_read", "video_save"]
    includes = (("choice.inc", structure(menu, "video_choice")),
                ("menu.inc", function(settings, "text_is_number") + function(settings, "pc_menu_custom_reticle_size")
                 + function(settings, "pc_menu_custom_draw_distance")
                 + function(tags, "split") + function(tags, "spinner_split")
                 + "\n".join(function(menu, name) for name in functions)),
                ("spinner.inc", spinner))
    status, output = run(build("ce_reticle_setting", includes), "")
    assert status == 0, output
