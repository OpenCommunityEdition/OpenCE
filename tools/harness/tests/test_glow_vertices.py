"""The glow pool can fill a view alongside the ordinary particle pool."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


def test_glow_vertices():
    header = read("source/rasterizer/rasterizer.h")
    capacity = read("port/linux/include/halo_port_capacity.h")
    for name in ("RASTERIZER_MAXIMUM_DYNAMIC_UNLIT_VERTICES", "RASTERIZER_MAXIMUM_DYNAMIC_VERTEX_BUFFERS"):
        start = header.index(name + " =")
        capacity += "\nenum { " + header[start:header.index(",", start)] + " };\n"
    draw = read("source/rasterizer/xbox/rasterizer_xbox_draw_primitives.c")
    code = function(draw, "_rasterizer_dynamic_vertices_new")
    status, output = run(build("glow_vertices", (("capacity.inc", capacity), ("allocate.inc", code))), "full")
    assert status == 0, output
