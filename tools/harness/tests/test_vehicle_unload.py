"""Attached units without seats are not vehicle riders."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


def test_unload_with_attachment():
    code = function(read("source/units/units.c"), "vehicle_scripting_unload")
    executable = build("vehicle_unload", (("under_test.inc", code),))
    status, output = run(executable, "attachment")
    assert status == 0, output
