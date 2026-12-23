"""The public index format, without a network connection or game files."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run


def tool():
    return build("map_catalog", tuple((name, read("port/linux/src/" + name))
                                     for name in ("map_catalog.h", "map_catalog.c", "map_metadata.c")),
                 ("map_catalog.c", "map_metadata.c"))


@pytest.mark.parametrize("case", ["metadata", "hints", "valid", "invalid", "versions", "limits"])
def test_map_catalog(case):
    status, output = run(tool(), case)
    assert status == 0, output


def test_preview_jpeg():
    files = tuple((name, read("port/linux/src/" + name)) for name in ("map_jpeg.c", "map_jpeg.h"))
    status, output = run(build("map_jpeg", files, ("map_jpeg.c",)), "decode")
    assert status == 0, output
