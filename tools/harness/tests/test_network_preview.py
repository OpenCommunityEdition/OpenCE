"""Exchange pre-join datagrams without a map or an established connection."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["legacy", "teams", "campaign", "malformed", "expired", "paging", "columns"])
def test_preview(case):
    source = read("port/linux/game/network_preview.c")
    manager = read("source/networking/network_client_manager.c")
    code = function(manager, "network_game_client_preview_target") + "\n" + source[source.index("enum\n{"):]
    status, output = run(build("network_preview", (("preview.inc", code),)), case)
    assert status == 0, output
