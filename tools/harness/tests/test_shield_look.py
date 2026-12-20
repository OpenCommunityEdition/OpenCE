"""Exercise the real stock-plasma test, recharge lifetime and procedural frames."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    look = read("port/linux/game/shield_look.c")
    arcs = read("port/linux/game/shield_arcs.inl")
    code = "\n".join([
        structure(look, "shield_plasma"), structure(look, "shield_recharge"),
        function(look, "shield_stock_plasma"), function(look, "shield_ease"),
        function(look, "shield_recharge_fade"), enum_with(arcs, "SHIELD_ARC_FRAMES"),
        *(function(arcs, name) for name in ("shield_arc_random", "shield_arc_noise",
                                           "shield_arc_spark", "shield_arc_channel", "shield_arc_frame")),
    ])
    if fault:
        code = mutated(code, *fault)
    return (("look.inc", code),)


@pytest.mark.parametrize("case", ["authored", "recharge", "arcs"])
def test_look(case):
    status, output = run(build("shield_look", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("case,fault", [
    ("authored", ("p->intensity_exponent == 1.f", "TRUE")),
    ("recharge", ("state->object_index != object_index", "FALSE")),
    ("arcs", ("if (*pixel)", "if (0)")),
    ("arcs", ("int key = frame / interval;", "int key = 0; frame = 0;")),
    ("arcs", ("red / 8 + core * 5 / 4 + flash", "red / 8 + core / 2 + flash")),
])
def test_negative_control(case, fault):
    status, output = run(build("shield_look", generated(fault)), case)
    assert status == CHECK_FAILED, output
