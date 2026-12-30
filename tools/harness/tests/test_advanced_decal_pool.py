"""The pool uses its actual allocator, lifecycle and eviction list, without game assets."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run


def code():
    return tuple((path.rsplit('/', 1)[-1], read(path)) for path in (
        "port/linux/include/halo_decal_projection.h",
        "port/linux/game/advanced_decals.h",
        "port/linux/game/advanced_decals.c",
    ))


@pytest.mark.parametrize("case", ["inactive", "count", "bytes", "mode", "remove"])
def test_advanced_decal_pool(case):
    status, output = run(build("advanced_decal_pool", code()), case)
    assert status == 0, output
