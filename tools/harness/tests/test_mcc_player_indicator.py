"""Player arrows and names must agree on MCC bitmap units, and on a Custom Edition map's Halo PC high resolution HUD
bitmaps, across map changes."""
import pytest
from tools.harness import build, enum_with, function, mutated, read, run


def code():
    hud = read("source/interface/hud.c")
    custom_edition = read("port/linux/game/custom_edition_hud_scale.c")
    return "\n".join([
        function(read("port/linux/game/mcc_hud_draw.c"), "mcc_hud_bitmap_scale"),
        enum_with(custom_edition, "CUSTOM_EDITION_BITMAP_HALF_HUD_SCALE_BIT"),
        function(custom_edition, "custom_edition_hud_bitmap_scale"),
        function(hud, "hud_draw_friendly_indicator"),
        function(hud, "hud_draw_player_name"),
    ])


def execute(source, case):
    return run(build("mcc_player_indicator", (("under_test.inc", source),)), case)


@pytest.mark.parametrize("case", ["plain", "half", "highres", "custom-edition", "transitions"])
def test_indicator_and_name_units(case):
    status, output = execute(code(), case)
    assert status == 0, output


MCC_SCALE = "mcc_hud_bitmap_scale(interface_get_tag_index(_interface_bitmap_multiplayer_hud))"
CE_SCALE = "custom_edition_hud_bitmap_scale(interface_get_tag_index(_interface_bitmap_multiplayer_hud))"
ARROW = MCC_SCALE + " *\n\t\t\t\t\t" + CE_SCALE + ","
NAME = "y -= (short)(bitmap->registration_point.y *\n\t\t\t\t" + MCC_SCALE + " *\n\t\t\t\t" + CE_SCALE + ");"


@pytest.mark.parametrize("fault, case", [
    ("arrow", "half"), ("name", "half"), ("ce-arrow", "custom-edition"), ("ce-name", "custom-edition"),
])
def test_missing_scaling_is_detected(fault, case):
    source = code()
    if fault == "arrow":
        source = mutated(source, ARROW, "1.0f,")
    elif fault == "name":
        source = mutated(source, NAME, "y -= bitmap->registration_point.y;")
    elif fault == "ce-arrow":
        source = mutated(source, ARROW, MCC_SCALE + ",")
    else:
        source = mutated(source, NAME, "y -= (short)(bitmap->registration_point.y *\n\t\t\t\t" + MCC_SCALE + ");")
    status, output = execute(source, case)
    assert status == 1 and "check failed" in output, output
