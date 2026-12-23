"""Exercise desktop frame changes and the mid-frame stream overflow paths."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, constant, function, read, run


@pytest.mark.parametrize("case", ["rotate", "overflow", "nvidia", "mesa", "unknown"])
def test_desktop_stream_buffers(case):
    renderer = read("port/linux/src/d3d8_gl.c")
    init = function(renderer, "gl_initialize").split("glBindVertexArray(device.vertex_array);", 1)[1]
    present = function(renderer, "D3DDevice_Present").split("xgpu_texture_cache_begin_frame();", 1)[1]
    advance = present.split("device.frame++;", 1)[0].rsplit("}", 1)[0]
    code = "\n".join([
        "static void allocate(void) {", init.split("glGenSamplers(", 1)[0], "}",
        "static void next_frame(void) {", advance, "}",
        function(renderer, "stream_reserve"),
        function(renderer, "stream_upload"),
        function(renderer, "index_upload"),
    ])
    count = constant(renderer, "STREAM_BUFFER_RING")
    status, output = run(build("desktop_stream_buffers", (
        ("ring.inc", f"#define STREAM_BUFFER_RING {count}\n"),
        ("under_test.inc", code),
    )), case)
    assert status == 0, output
