"""Exercise the desktop shadow receivers on a real GL driver (requires ModernGL)."""
import ast
from pathlib import Path
import re
import struct
import sys

import pytest

moderngl = pytest.importorskip("moderngl")


def shader_source(filename, name):
    path = Path(__file__).resolve().parents[1] / "port/linux/src" / filename
    declaration = re.search(r"static const char " + name + r"\[\] =\s*(.*?);$", path.read_text(), re.M | re.S)
    return ast.literal_eval("(" + re.sub(r"/\*.*?\*/", "", declaration[1], flags=re.S) + ")")


def test_flashlight_depth_layer():
    # A flashlight alone uses one layer. With fixtures it occupies the fifth.
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    shader = shader_source("modern_sun_shader.inl", "shadow_filter") + shader_source("modern_spots_gl.inl", "spot_shader")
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
            for soft in (0, 1, 2):
                program["spot_soft"].value = soft
                vao.render(vertices=3)
                left, right = target.read(components=1, alignment=1)
                # With no projected radius, all modes use the four closest comparisons.
                assert (left, right) == (64, 191)
            atlas.release()

        # Give the beam a range and a nonzero projected radius. A blocker
        # further from the receiver must spread the same straight edge.
        program["spot_colors"].write(struct.pack("4f", 1, 1, 1, 8) * program["spot_colors"].array_length)
        target = ctx.simple_framebuffer((1024, 1))
        target.use()
        for depth in (.5005, .55):
            atlas = ctx.texture_array((128, 1, 1), 1, struct.pack("128f", *([depth] * 64 + [0.] * 64)), dtype="f4")
            atlas.use(0)
            widths = []
            for soft in (0, 1, 2):
                program["spot_soft"].value = soft
                vao.render(vertices=3)
                pixels = target.read(components=1, alignment=1)
                assert pixels[0] == 0 and pixels[-1] == 255
                widths.append(sum(25 < x < 230 for x in pixels))
            if depth < .51:
                assert max(widths) - min(widths) <= 2
            else:
                assert widths[0] < widths[1] < widths[2]
            atlas.release()


def test_model_shadow_slots():
    """Each active light must sample its own map, even with slot zero disabled."""
    source = (Path(__file__).resolve().parents[1] / "port/linux/src/modern_shadows_gl.c").read_text()
    emit = source.split("void modern_shadow_emit(", 1)[1].split("void modern_shadow_uniforms_initialize(", 1)[0]
    emit = re.sub(r"/\*.*?\*/", "", emit, flags=re.S)
    model = "".join(ast.literal_eval("(" + text + ")") for text in
                    re.findall(r'xgpu_text_append\(text,\s*("uniform .*?")\s*\);', emit, re.S))
    vertex = """#version 450 core
    void main() {
        gl_Position = vec4(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1, 0, 1);
    }
    """
    fragment = shader_source("modern_sun_shader.inl", "shadow_filter") + model + """
    out vec4 color;
    void main() {
        vec3 p = vec3((gl_FragCoord.xy - .5) * .01, .25);
        color = vec4(modern_model(p), modern_environment_visibility(0,p), modern_environment_visibility(1,p));
    }
    """
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    with ctx:
        target = ctx.simple_framebuffer((1, 1))
        target.use()
        # Constant depths give the same answer at every tap.
        maps = [ctx.texture_cube((16, 16), 1, bytes([v]) * (16 * 16 * 6)) for v in (0, 255)]
        maps += [ctx.texture((16, 16), 1, bytes([v]) * (16 * 16)) for v in (0, 255)]
        identity = struct.pack("16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        for mode in (0, 1, 2):
            prefix = "#version 450 core\n" + ("" if mode else "#define HARD_MODEL_SHADOWS\n")
            program = ctx.program(vertex_shader=vertex, fragment_shader=prefix + fragment)
            vao = ctx.vertex_array(program, [])
            program["modern_depth"].value = (0, 1)
            program["modern_environment_depth"].value = (2, 3)
            program["modern_light"].value = program["modern_light_other"].value = (0, 0, 0, 1)
            program["modern_environment_radius"].value = 1
            program["modern_environment_frames"].write(identity * 2)
            if mode:
                program["modern_soft"].value = program["modern_environment_soft"].value = mode
            for blocked in (0, 1):
                for i, texture in enumerate(maps):
                    texture.use(i ^ (1 - blocked))
                for mask in range(4):
                    program["modern_slots"].value = (mask & 1, (mask >> 1) & 1)
                    program["modern_environment_mask"].value = mask
                    vao.render(vertices=3)
                    expected = bytes(0 if slot == blocked and mask & (1 << slot) else 255 for slot in (0, 1))
                    assert target.read(components=4) == expected * 2


def test_fixture_layers_and_cropped_casters():
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    shader = shader_source("modern_sun_shader.inl", "shadow_filter") + shader_source("modern_spots_gl.inl", "spot_shader")
    vertex = """#version 330 core
    void main() {
        gl_Position = vec4(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1, 0, 1);
    }
    """
    fragment = "#version 330 core\nout vec4 color;\n" + shader + """
    uniform int slot;
    uniform vec4 crop;
    void main() {
        float weight;
        vec3 p = vec3((gl_FragCoord.x - 1.5) * .75, 0., .5);
        float model = spot_blocked(slot, crop, p, vec3(0), false, weight);
        float baked = spot_blocked(slot, crop, p, vec3(0), true, weight);
        color = vec4(model, baked, 0, 1);
    }
    """
    with ctx:
        program = ctx.program(vertex_shader=vertex, fragment_shader=fragment)
        identity = struct.pack("16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        program["spot_frames"].write(identity * program["spot_frames"].array_length)
        program["spot_colors"].write(struct.pack("4f", 1, 1, 1, 8) * program["spot_colors"].array_length)
        vao = ctx.vertex_array(program, [])
        target = ctx.simple_framebuffer((3, 1))
        target.use()
        # The second fixture has a moving caster. The first has a static
        # blocker, already included in baked lighting.
        atlas = ctx.texture_array((8, 8, 5), 1, b"".join(bytes([v]) * 64 for v in (0, 255, 255, 0, 0)))
        atlas.use(0)
        for soft in (0, 1, 2):
            program["spot_soft"].value = soft
            for cropped in (False, True):
                program["crop"].value = (.5, .5, 2, 2) if cropped else (0, 0, 1, 1)
                for slot in (0, 1):
                    program["slot"].value = slot
                    vao.render(vertices=3)
                    pixels = target.read(components=2, alignment=1)
                    if slot == 0:
                        assert pixels == bytes([255, 0] * 3)
                    else:
                        assert pixels == bytes([0, 0, 255, 255, 0, 0] if cropped else [255] * 6)


def test_sun_contact_and_tile_edges():
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    code = "".join(shader_source("modern_sun_shader.inl", part)
                   for part in ("shadow_filter", "sun_coverage", "sun_lighting"))
    vertex = """#version 330 core
    void main() {
        vec2 p=vec2((gl_VertexID<<1)&2, gl_VertexID&2);
        gl_Position=vec4(p*2.-1.,0,1);
    }"""
    fragment = "#version 330 core\n" + code + """
    uniform float receiver;
    out vec4 color;
    void main() {
        // Keep the four centre texels inside the tile, as in sun_detail_visibility.
        // Only the wider Soft footprint can reach the adjacent tiles.
        vec2 uv=vec2(.5+(gl_FragCoord.x-512.)/1040.,.5);
        color=vec4(sun_tile_visibility(sun_objects,uv,1.,1,receiver,vec2(0),ivec2(64),false));
    }"""
    with ctx:
        program = ctx.program(vertex_shader=vertex, fragment_shader=fragment)
        vao = ctx.vertex_array(program, [])
        target = ctx.simple_framebuffer((1024, 1))
        target.use()
        # The middle tile has a single straight edge. Both neighbours are solid.
        row = [1.] * 64 + [.75] * 32 + [0.] * 32 + [1.] * 64
        atlas = ctx.texture((192, 64), 1, struct.pack("192f", *row) * 64, dtype="f4")
        atlas.use(0)
        program["sun_frame"].write(struct.pack("16f", 1,0,0,0, 0,1,0,0, 0,0,.125,0, 0,0,0,1))

        def edge(mode, receiver):
            program["sun_soft"].value = mode
            program["receiver"].value = receiver
            vao.render(vertices=3)
            pixels = target.read(components=1, alignment=1)
            assert pixels[:64] == bytes(64) and pixels[-64:] == bytes([255]) * 64
            assert list(pixels) == sorted(pixels)
            return pixels

        hard = edge(0, .749)
        assert edge(0, .25) == hard
        for mode in (1, 2):
            contact = edge(mode, .749)
            distant = edge(mode, .25)
            assert max(abs(a - b) for a, b in zip(contact, hard)) <= 3
            assert sum(25 < x < 230 for x in distant) > 2 * sum(25 < x < 230 for x in hard)
            assert edge(mode, .25) == distant


def test_sun_blocker_depths():
    """Static and moving casters have independent biases and blocker counts."""
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    vertex = """#version 330 core
    void main() {
        vec2 p=vec2((gl_VertexID<<1)&2, gl_VertexID&2);
        gl_Position=vec4(p*2.-1.,0,1);
    }"""
    fragment = "#version 330 core\n" + shader_source("modern_sun_shader.inl", "shadow_filter") + """
    uniform sampler2D ground, objects;
    uniform int mode;
    out vec2 radii;
    void main() {
        radii=shadow_radii(ground,objects,true,ivec2(0),ivec2(64),vec2(.5),.5,
                           vec2(0),vec2(.0001,2.e-7),.04,mode);
    }"""
    with ctx:
        program = ctx.program(vertex_shader=vertex, fragment_shader=fragment)
        vao = ctx.vertex_array(program, [])
        target = ctx.simple_framebuffer((1, 1), components=2, dtype="f4")
        target.use()
        # Only PCSS reaches the two outer columns. The left depth passes
        # the moving caster bias alone. Negative ground depths still block.
        for unit, (name, centre, right) in enumerate((("ground", .625, -.875), ("objects", .75, 0.))):
            row = [0.] * 64
            row[25], row[32], row[38] = .50005, centre, right
            atlas = ctx.texture((64, 64), 1, struct.pack("64f", *row) * 64, dtype="f4")
            atlas.use(unit)
            program[name].value = unit
        for mode, expected in enumerate(((0., 0.), (.005, .01), (.01, .005001))):
            program["mode"].value = mode
            vao.render(vertices=3)
            radii = struct.unpack("2f", target.read(components=2, dtype="f4"))
            assert radii == pytest.approx(expected, abs=1.e-8)
