"""The full-screen scoreboard's columns, page boundaries and clickable rows."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["stock", "campaign", "wide", "narrow", "translated", "overflow", "scroll"])
def test_scoreboard(case):
    source = read("source/game/game_engine.c")
    code = enum_with(source, "SCOREBOARD_PLACE_WIDTH") + "\n"
    code += source[source.index("#define SCOREBOARD_SCALE"):source.index("} scoreboard_layout;") + len("} scoreboard_layout;")]
    for name in ("scoreboard_heading_width", "scoreboard_column_width", "scoreboard_fit_columns",
                 "scoreboard_scroll_position", "scoreboard_row_count", "scoreboard_rectangle", "scoreboard_point_in"):
        code += "\n" + function(source, name)
    status, output = run(build("scoreboard", (("under_test.inc", code),)), case)
    assert status == 0, output
