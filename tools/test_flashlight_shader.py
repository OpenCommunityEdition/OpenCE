"""Exercise the desktop flashlight receiver on a real GL driver (requires ModernGL)."""
import ast
from pathlib import Path
import re
import struct
import sys

import pytest

moderngl = pytest.importorskip("moderngl")


def test_flashlight_depth_layer():
    # A flashlight alone uses one layer. With fixtures it occupies the fifth.
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    path = Path(__file__).resolve().parents[1] / "port/linux/src/modern_spots_gl.inl"
    declaration = re.search(r"static const char spot_shader\[\] =\s*(.*?);$", path.read_text(), re.M | re.S)
    shader = ast.literal_eval("(" + declaration[1] + ")")
    vertex = """#version 330 core
    out vec2 position;
    void main() {
        position = vec2((gl_VertexID == 1) ? 3 : -1, (gl_VertexID == 2) ? 3 : -1);
        gl_Position = vec4(position, 0, 1);
    }
    """
    fragment = "#version 330 core\nin vec2 position; out vec4 color;\n" + shader + """
    void main() {
        color = vec4(vec3(beam_visibility(vec3(position * .5, .5))), 1);
    }
    """
    with ctx:
        program = ctx.program(vertex_shader=vertex, fragment_shader=fragment)
        identity = struct.pack("16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        program["spot_frames"].write(identity * program["spot_frames"].array_length)
        vao = ctx.vertex_array(program, [])
        target = ctx.simple_framebuffer((2, 1))
        target.use()
        for layers in (1, 5):
            # Reverse depth: only the left pixel has a nearer caster in the flashlight layer.
            data = bytes([0, 255] * (layers - 1) + [255, 0])
            atlas = ctx.texture_array((2, 1, layers), 1, data)
            atlas.use(0)
            for soft in (0, 1):
                program["spot_soft"].value = soft
                vao.render(vertices=3)
                left, right = target.read(components=1, alignment=1)
                if soft:
                    assert 0 < left < right < 255
                else:
                    assert (left, right) == (0, 255)
            atlas.release()
