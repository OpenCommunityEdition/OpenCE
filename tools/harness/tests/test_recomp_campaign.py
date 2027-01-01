"""Exercise the campaign observer from a validated map through a local script win."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["gates", "story", "difficulty", "pair", "throws", "restore", "skip",
                                  "death", "identity", "timing", "ineligible", "riding", "cheats", "session"])
def test_campaign(case):
    check_case(case)


def check_case(case, change=None):
    source = read("port/linux/game/recomp_achievements.c")
    if change:
        name, before, after = change
        original = function(source, name)
        source = source.replace(original, mutated(original, before, after))
    body = source[source.index("/* ---------- campaign maps */"):source.rindex("#endif")]
    headers = [(name, read("port/linux/src/" + name)) for name in ("recomp_events.h", "sha256.h", "sha256.c")]
    code = (("observer.inc", body), ("recomp_achievements.h", read("port/linux/game/recomp_achievements.h")),
            ("cheats.h", read("source/game/cheats.h")))
    status, output = run(build("recomp_campaign", code + tuple(headers), ("sha256.c",)), case)
    if change:
        assert status == CHECK_FAILED and "check failed" in output, output
    else:
        assert status == 0, output


@pytest.mark.parametrize("case,change", [
    ("story", ("recomp_begin", "game_time_get() != 0", "game_time_get() != 0 || local_player_count() != player_spawn_count")),
    ("skip", ("recomp_loaded", " || attempt.skipping", "")),
    ("timing", ("recomp_tick", " || attempt.finished", "")),
    ("pair", ("pair_win", "attempt.thrown[0] && attempt.thrown[1] &&", "")),
    ("restore", ("solo_win", "attempt.resumed || ", "")),
    ("ineligible", ("recomp_game_won", "hs_runtime_port_executing_script_type() == NONE", "hs_runtime_port_executing_script_type() == 1000")),
])
def test_detects_wrong_awards(case, change):
    check_case(case, change)
