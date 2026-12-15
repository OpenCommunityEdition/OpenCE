"""Exercise actual lobby messages over simulated reliable connections."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, read, run, structure  # noqa: E402


def generated():
    common = read("port/linux/game/network_distributed.h")
    vote = read("port/linux/game/network_map_vote.c")
    lobby = read("port/linux/game/network_lobby.c")
    code = "\n".join((enum_with(common, "_distributed_message_player_prediction = 1"),
                      structure(common, "distributed_message_header"),
                      vote[vote.index("/* ---------- constants"):], lobby[lobby.index("enum\n{"):]))
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", ["choices", "pictures", "revote", "replacement", "deadline",
                                  "legacy", "older-host", "latency", "client"])
def test_lobby_network(case):
    status, output = run(build("lobby_network", generated()), case)
    assert status == 0, output
