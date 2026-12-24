"""The real segment search of glow.c's get_particle_world_position: a particle at its trail's end (a time of exactly the
total, which the boundary effects give) is on the last segment, where the debug build halted on the assert."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run, structure  # noqa: E402

CASES = ["inside", "end-two-markers", "end-three-markers", "end-five-markers", "past-end", "outside-five-markers"]

# a fault in get_particle_world_position and the case that must catch it
NEGATIVE_CONTROLS = {
    "outside": (("PIN(particle->t, 0.0f, glow->total_time)", "particle->t"), "outside-five-markers"),
    # the original's search, whose last segment ends before the trail's end
    "end-excluded": (("(glow->marker_time_index[marker_index + 1] > t ||\n"
                      "\t\t\tmarker_index == glow->number_of_markers - 2))",
                      "glow->marker_time_index[marker_index + 1] > t)"), "end-two-markers"),
    "end-excluded-three": (("(glow->marker_time_index[marker_index + 1] > t ||\n"
                            "\t\t\tmarker_index == glow->number_of_markers - 2))",
                            "glow->marker_time_index[marker_index + 1] > t)"), "end-three-markers"),
    "start-excluded": (("if (glow->marker_time_index[marker_index] <= t &&\n\t\t\t(",
                        "if (glow->marker_time_index[marker_index] < t &&\n\t\t\t("), "inside"),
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
    return (("config.inc", config), ("under_test.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("glow_segments", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("glow_segments", generated(fault)), case)
    assert status == CHECK_FAILED, f"glow.c with a fault ({control}) passed '{case}': the test cannot see it"
