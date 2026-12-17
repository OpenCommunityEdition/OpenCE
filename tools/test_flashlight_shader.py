"""Exercise the desktop shadow receivers on a real GL driver (requires ModernGL)."""
import ast
from pathlib import Path
import re
import struct
import subprocess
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
    shader = shader_source("modern_sun_shader.inl", "shadow_filter") + shader_source("modern_spots_gl.inl", "spot_shader") % ""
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


@pytest.fixture(scope="module")
def point_shader():
    from harness import build
    from harness.tests.test_plasma_model_shader import shader_source as translator

    program = build("plasma_model_shader", (("under_test.inc", translator("desktop")),))

    def emit(receiver, mode):
        return subprocess.check_output([program, "receiver", str(receiver), str(mode)], text=True)

    return emit


FULLSCREEN_VERTEX = """#version 450 core
    void main() {
        gl_Position = vec4(gl_VertexID == 1 ? 3 : -1, gl_VertexID == 2 ? 3 : -1, 0, 1);
    }
    """


def test_specular_alpha_bound():
    """No visible highlight can be discarded, even at a rounded alpha boundary."""
    source = (Path(__file__).resolve().parents[1] / "port/linux/src/nv2a_psh.c").read_text()
    block = re.search(r'("\\tfloat highlight = .*?discard;\\n")', source, re.S)
    lookup = ast.literal_eval("(" + block[1] + ")")
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    fragment = """#version 450 core
    out float passed;
    uniform float visibility;
    const int modern_depth[1] = int[1](0);
    const float modern_light = 0., modern_extent = 1.;
    const vec4 xT1 = vec4(0.);
    float modern_visibility_map(int slot, float light, vec3 d, bool enabled) {
        return enabled ? visibility : 1.;
    }
    void main() {
        float alpha_reference = floor(gl_FragCoord.x);
        int row = int(gl_FragCoord.y);
        vec4 t1 = vec4(.05, .125, .325, 1.);
        vec4 r0 = vec4(float(1 + row / 5) * .25);
        float unlit = min(1., dot(vec3(r0.a), t1.rgb) * SCALE);
        float edge = sqrt((alpha_reference + .5) / (255. * 3. * unlit));
        vec4 r1 = vec4(edge * (1. + float(row % 5 - 2) * .0001));
        LOOKUP
        float value = min(1., dot(vec3(r0.a), t1.rgb) * SCALE);
        float alpha = min(1., dot(vec3(value), vec3(r1.a * r1.a)));
        if (!(floor(alpha * 255. + .5) > alpha_reference)) discard;
        passed = 1.;
    }
    """
    with ctx:
        target = ctx.simple_framebuffer((256, 20), components=1)
        target.use()
        for scale in (2, 4):
            results = []
            for code in ("t1 *= visibility;", lookup % scale):
                shader = fragment.replace("SCALE", f"{scale}.").replace("LOOKUP", code)
                program = ctx.program(vertex_shader=FULLSCREEN_VERTEX, fragment_shader=shader)
                vao = ctx.vertex_array(program, [])
                for visibility in (1., .5, 0.):
                    target.clear()
                    program["visibility"].value = visibility
                    vao.render(vertices=3)
                    results.append(target.read(components=1))
            assert min(results[0]) == 0 and max(results[0]) == 255
            assert results[:3] == results[3:]


@pytest.mark.parametrize("blocker", [0.00005, 0.0005], ids=["variable-radius", "capped-radius"])
def test_point_blocker_search(point_shader, blocker):
    """World and model probes must match the uniform loop across cube faces."""
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    fragment = """
    uniform int face;
    out float visibility;
    void main() {
        vec3 d = vec3((gl_FragCoord.xy - 32.) / 64., .375);
        if ((face & 1) != 0) d.z = -d.z;
        if (face >= 4) d = d.yzx;
        else if (face >= 2) d = d.zxy;
        visibility = modern_visibility_map(modern_depth[0], modern_light, d, true);
    }
    """
    with ctx:
        target = ctx.simple_framebuffer((64, 64), components=1, dtype="f4")
        target.use()
        depths = [blocker if (i % 64 < 32) != bool(i // 4096 % 2) else 0. for i in range(64 * 64 * 6)]
        cube = ctx.texture_cube((64, 64), 1, struct.pack(f"{len(depths)}f", *depths), dtype="f4")
        cube.filter = (moderngl.NEAREST, moderngl.NEAREST)
        cube.use(0)
        for mode in (1, 2):
            reference = {}
            # With no fixed tap count or Hard define the translator emits
            # the original loop, driven by modern_soft at draw time.
            for receiver, count in ((3, 0), (1, mode), (2, mode), (3, mode), (5, mode)):
                prefix = "#version 450 core\n"
                if receiver in (1, 2):
                    prefix += f"#define WORLD_SHADOW_FILTER {mode}\n"
                elif count:
                    prefix += f"#define SUN_FILTER {mode}\n"
                shader = prefix + point_shader(receiver, count) + fragment
                program = ctx.program(vertex_shader=FULLSCREEN_VERTEX, fragment_shader=shader)
                program["modern_light"].value = (0, 0, 0, 1)
                program["modern_soft"].value = mode
                vao = ctx.vertex_array(program, [])
                # Exercise the interior and the seam fallback on every face.
                for face in range(6):
                    program["face"].value = face
                    vao.render(vertices=3)
                    pixels = target.read(components=1, dtype="f4")
                    if receiver == 3 and not count:
                        values = struct.unpack("4096f", pixels)
                        assert min(values) == 0 and max(values) == 1 and any(0 < v < 1 for v in values)
                        reference[face] = pixels
                    else:
                        assert pixels == reference[face], (mode, receiver, face)


def test_model_shadow_slots(point_shader):
    """Each active light must sample its own map, even with slot zero disabled."""
    fragment = """
    uniform vec2 strength, cone;
    out vec4 color;
    void main() {
        vec3 p = vec3((gl_FragCoord.xy - .5) * .01, .25);
        color = vec4(modern_model(p, strength, cone), modern_environment_visibility(0,p), modern_environment_visibility(1,p));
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
            program = ctx.program(vertex_shader=FULLSCREEN_VERTEX, fragment_shader=prefix + point_shader(3, mode) + fragment)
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
                    distant = bytes(0 if slot == blocked and mask & (1 << slot) else 255 for slot in (0, 1))
                    for strength, cone in (((1, 1), (1, 1)), ((0, 1), (1, 1)), ((1, 1), (1, 0)), ((1, 0), (0, 1))):
                        program["strength"].value = strength
                        program["cone"].value = cone
                        vao.render(vertices=3)
                        local = bytes(distant[i] if strength[i] and cone[i] else 255 for i in (0, 1))
                        assert target.read(components=4) == local + distant


def test_fixture_layers_and_cropped_casters():
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    shader = shader_source("modern_sun_shader.inl", "shadow_filter") + shader_source("modern_spots_gl.inl", "spot_shader") % ""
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


def test_sun_blockers_at_atlas_corners(point_shader):
    """An off-tile ray must neither sample a neighbour nor count the edge twice."""
    ctx = moderngl.create_standalone_context(**({"backend": "egl"} if sys.platform == "linux" else {}))
    fragment = """
    #if defined(shadow_radii) || defined(shadow_ortho_radius)
    #error The sun search must not override other shadow filters
    #endif
    uniform sampler2D ground, objects;
    out vec2 radii;
    void main() {
        vec2 corner = mix(vec2(.5), vec2(63.5), floor(gl_FragCoord.xy));
        radii = model_sun_radii(ground, objects, true, ivec2(64), ivec2(64), corner/64.,
                                .5, vec2(0), vec2(.0001), .04, SUN_FILTER);
    }"""
    with ctx:
        target = ctx.simple_framebuffer((2, 2), components=2, dtype="f4")
        target.use()
        maps = []
        for corner, interior in ((.625, .75), (.75, .625)):
            data = [1.] * (192 * 192)
            for y in range(64, 128):
                for x in range(64, 128):
                    data[192 * y + x] = corner if x in (64, 127) and y in (64, 127) else interior
            maps.append(ctx.texture((192, 192), 1, struct.pack(f"{len(data)}f", *data), dtype="f4"))
        for unit, texture in enumerate(maps):
            texture.use(unit)
        # Only the centre and one ray per ring lie inside each corner.
        for mode, expected in ((1, (.0075, .0075)), (2, (.00875, .00625))):
            shader = f"#version 450 core\n#define SUN_FILTER {mode}\n" + point_shader(3, mode) + fragment
            program = ctx.program(vertex_shader=FULLSCREEN_VERTEX, fragment_shader=shader)
            program["ground"].value, program["objects"].value = 0, 1
            ctx.vertex_array(program, []).render(vertices=3)
            radii = struct.unpack("8f", target.read(components=2, dtype="f4"))
            assert radii == pytest.approx(expected * 4, abs=1.e-8)
