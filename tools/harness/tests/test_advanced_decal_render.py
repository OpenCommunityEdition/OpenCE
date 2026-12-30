"""Exercise the real mesh decal submission and console-only diagnostic state."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run


def code():
    header = read("port/linux/game/advanced_biped_decals.h")
    # Only the style/draw vertex structures are used by the isolated renderer.
    header = header[header.index("struct advanced_biped_decal_style"):header.index("typedef void (*advanced_biped_draw_proc)")]
    source = read("source/rasterizer/xbox/rasterizer_xbox_decals.c")
    return (("advanced_biped_decals.h", header),
            ("under_test.inc", function(source, "rasterizer_draw_advanced_biped")))


@pytest.mark.parametrize("case", ["0", "1", "2", "3", "99"])
def test_advanced_decal_render(case):
    status, output = run(build("advanced_decal_render", code()), case)
    assert status == 0, output
