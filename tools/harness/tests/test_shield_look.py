"""Stock shield recognition, map lifetime, recharge and procedural arcs."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    look = read("port/linux/game/shield_look.c")
    arcs = read("port/linux/game/shield_arcs.inl")
    objects = read("source/objects/object_definitions.h")
    types = "\n".join([
        enum_with(read("source/math/periodic_functions.h"), "_transition_function_linear"),
        enum_with(read("source/objects/objects.h"), "_object_function_recent_shield_damage"),
        enum_with(objects, "_object_function_clip_to_bounds"),
        *(structure(objects, name) for name in ("object_function_definition", "object_attachment_definition",
                                               "_object_definition", "object_definition")),
        structure(read("port/linux/game/model_geometry_types.h"), "model_shader_reference"),
        structure(look, "shader_transparent"),
    ])
    code = "\n".join([
        enum_with(look, "_bitmap_type_3d"),
        enum_with(read("source/objects/objects.h"), "_object_function_reference_none"),
        structure(look, "shader_transparent_plasma_definition"), structure(look, "shield_recharge"),
        function(look, "shield_stock_plasma"), function(look, "shield_ease"),
        function(look, "shield_recharge_fade"), enum_with(arcs, "SHIELD_ARC_FRAMES"),
        *(function(arcs, name) for name in ("shield_arc_random", "shield_arc_noise",
                                           "shield_arc_spark", "shield_arc_channel", "shield_arc_frame")),
        look[look.index("static struct shield_recharge recharges"):look.index('#include "shield_arcs.inl"')],
        *(function(look, name) for name in ("shield_look_reset", "shield_look_update", "shield_stock_noise",
                                           "shield_stock_model", "shield_stock_definition", "shield_stock")),
        function(arcs, "shield_arcs_draw"), function(look, "shield_look_apply"),
    ])
    # The fixture's linear ARGB volume is all zeros. Only its expected checksum differs.
    code = mutated(code, "0xe7f72da4u", "0xc6093795u")
    if fault:
        code = mutated(code, *fault)
    return (("look.inc", code), ("types.inc", types))


@pytest.mark.parametrize("case", ["authored", "recharge", "arcs", "batch"])
def test_look(case):
    status, output = run(build("shield_look", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("case,fault", [
    ("authored", ("p->intensity_exponent == 1.f", "TRUE")),
    ("authored", ("hit->square_wave_threshold || ", "")),
    ("authored", ("shield_noise_index = NONE;\n\tmemset", "memset")),
    ("authored", ("plasma->offset_amount = .0125f;", "plasma->offset_amount = .03f;")),
    ("batch", ("if (age >= life)", "if (FALSE)")),
    ("recharge", ("state->object_index != object_index", "FALSE")),
    ("arcs", ("if (*pixel)", "if (0)")),
    ("arcs", ("int key = frame / interval;", "int key = 0; frame = 0;")),
    ("arcs", ("red / 8 + core * 5 / 4 + flash", "red / 8 + core / 2 + flash")),
])
def test_negative_control(case, fault):
    status, output = run(build("shield_look", generated(fault)), case)
    assert status == CHECK_FAILED, output
