"""Network co-op's kills and deaths, for the scoreboard."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["enemy", "not-counted", "elsewhere", "revert"])
def test_coop_statistics(case):
    coop = read("port/linux/game/network_coop.c")
    end = "} reverting_statistics[HALO_PORT_MAXIMUM_NETWORK_PLAYERS];"
    start = coop.rindex("static struct\n", 0, coop.index(end))
    code = "\n".join((function(read("source/game/game_statistics.c"), "game_statistics_record_campaign_kill"),
                      coop[start:coop.index(end) + len(end)],
                      function(coop, "network_coop_reverting"), function(coop, "coop_restore_statistics")))
    status, output = run(build("coop_statistics", (("under_test.inc", code),)), case)
    assert status == 0, output


def test_revert_is_bracketed():
    revert = function(read("source/main/main.c"), "main_coop_host_revert")
    assert revert.index("network_coop_reverting();") < revert.index("game_state_revert();")
    assert "coop_restore_statistics();" in function(read("port/linux/game/network_coop.c"), "network_coop_reverted")
