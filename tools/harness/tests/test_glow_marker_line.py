"""The real points glow.c's get_particle_world_position puts between a glow's two or three markers: on the line between
them, where the original added a marker's y to their z."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, inline, mutated, read, run, structure  # noqa: E402

CASES = ["two-markers", "three-markers-first", "three-markers-second", "five-markers"]


def original(points, axis, wrong, result, end, start, scale):
    """The original's fault in one of the points or up vectors, as mutated's arguments."""
    line = f"{points}[{result}].{axis} = ({points}[{end}].{axis} - {points}[{start}].{axis}) * {scale}f + {points}[{start}]."
    return line + axis + ";", line + wrong + ";"


# each point and up vector the original got wrong, and the case that must catch it
PLACES = {
    "two-markers-1": ((1, 3, 0, "0.25"), "two-markers"),
    "two-markers-2": ((2, 3, 0, "0.75"), "two-markers"),
    "three-markers-first": ((2, 3, 1, "0.5"), "three-markers-first"),
    "three-markers-second": ((1, 2, 0, "0.5"), "three-markers-second"),
}
NEGATIVE_CONTROLS = {
    f"{name}-{points}": (original(points, axis, wrong, *place), case)
    for name, (place, case) in PLACES.items()
    for points, axis, wrong in (("traversal_points", "z", "y"), ("ups", "k", "j"))
}


def generated(fault=None):
    glow = read("source/objects/widgets/glow.c")
    config = f"#define MAXIMUM_GLOW_MARKERS {constant(glow, 'MAXIMUM_GLOW_MARKERS')}\n"
    config += structure(read("source/objects/objects.h"), "object_marker") + "\n"
    config += structure(glow, "glow_particle") + "\n"
    config += structure(glow, "glow_datum") + "\n"
    code = function(glow, "get_particle_world_position")
    if fault:
        code = mutated(code, *fault)
    code = "\n".join((inline(read("source/math/real_math.h"), "cross_product3d"),
                      function(glow, "nonuniform_cubic_spline"),
                      function(glow, "nonuniform_cubic_spline_vector3d"), code))
    return (("config.inc", config), ("under_test.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("glow_marker_line", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("glow_marker_line", generated(fault)), case)
    assert status == CHECK_FAILED, f"glow.c with a fault ({control}) passed '{case}': the test cannot see it"
