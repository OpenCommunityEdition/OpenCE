"""The last level returns through the main loop without opening a movie."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["xbox", "ce", "mcc", "advance"])
def test_campaign_credits(case):
    code = "\n".join((
        function(read("port/linux/game/mcc_main.c"), "mcc_main_map_completed"),
        function(read("source/main/main.c"), "main_roll_credits"),
        function(read("source/interface/ui_widget.c"), "ui_set_next_level"),
    ))
    status, output = run(build("campaign_credits", (("under_test.inc", code),)), case)
    assert status == 0, output
