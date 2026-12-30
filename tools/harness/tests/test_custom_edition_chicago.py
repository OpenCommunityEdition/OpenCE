"""gearbox_chicago_multiply: a listed Custom Edition map's transparent chicago shaders faded by Halo PC's weights."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

DRAW = "source/rasterizer/xbox/rasterizer_xbox_transparent_geometry.c"
FADE = "port/linux/game/custom_edition_chicago.inl"

CONTROLS = {
    # (the Xbox's weights kept)
    "xbox-weights": (("((fade^0x20)<<24)|0x000C0000|(fade<<8)|0x20", "0x0C000000|(fade<<16)|0x2000|(fade^0x20)"),
                     "multiply"),
    # (double multiply without the colour's half)
    "no-colour": (("(fade<<24)|0x00A00CA0", "(fade<<24)|0x00A00000"), "double-multiply"),
    # (every Custom Edition map, listed or not)
    "every-map": (("if (!custom_edition_cache_relies_on(", "if (0 && !custom_edition_cache_relies_on("), "unlisted"),
}


def xbox_stage(source, blend):
    """The Xbox's fade stage for a blend function, from the chicago case (the one that reads combiner_constant)."""
    chicago = source[source.index("case _shader_type_transparent_chicago:"):source.index("case _shader_type_transparent_water:")]
    match = re.search(r"case _framebuffer_blend_function_" + blend +
                      r":\s*(?:case \w+:\s*)?pixel_shader\.rgb_inputs\[stage_count\] =\s*([^;]+);", chicago)
    assert match and "combiner_constant" in match[1], blend
    return " ".join(match[1].split())


def generated(control=None):
    draw = read(DRAW)
    code = function(read(FADE), "custom_edition_chicago_fade")
    if control:
        code = mutated(code, *CONTROLS[control][0])
    enums = enum_with(draw, "_framebuffer_blend_function_multiply") + "\n" + \
        enum_with(read("port/linux/game/cache_file_formats.h"), "_custom_edition_behaviour_gearbox_chicago_multiply")
    xbox = (f"#define XBOX_MULTIPLY(combiner_constant) ({xbox_stage(draw, 'multiply')})\n"
            f"#define XBOX_DOUBLE_MULTIPLY(combiner_constant) ({xbox_stage(draw, 'double_multiply')})\n")
    return (("enums.inc", enums + "\n"), ("fade.inc", code + "\n"), ("xbox.inc", xbox))


@pytest.mark.parametrize("case", ["multiply", "double-multiply", "other-blends", "unlisted", "xbox"])
def test_case(case):
    status, output = run(build("custom_edition_chicago", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("custom_edition_chicago", generated(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_drawn_after_the_xbox_stage_and_logged_as_followed():
    draw = read(DRAW)
    chicago = draw[draw.index("case _shader_type_transparent_chicago:"):draw.index("case _shader_type_transparent_water:")]
    # (after the blend function's switch has written the stage, before the MCC blend)
    call = chicago.index("custom_edition_chicago_fade(&shader_transparent_chicago->chicago,")
    assert chicago.rindex('"### ERROR unsupported framebuffer blend function"', 0, call) > \
        chicago.rindex("combiner_constant = 0x14;", 0, call)
    assert call < chicago.index("mcc_chicago_blend(")
    followed = read("port/linux/game/custom_edition_cache.c")
    followed = followed[followed.index("#define FOLLOWED_BEHAVIOURS"):]
    assert "_custom_edition_behaviour_gearbox_chicago_multiply" in followed[:followed.index("\n\n")]
