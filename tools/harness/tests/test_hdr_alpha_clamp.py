"""display.hdr's back buffer: a blend that leaves alpha past one is drawn again to stop it there."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run

CASES = ["decals", "state", "which"]
CONTROLS = {
    "never": (("if (alpha_clamp_uniform < 0)", "if (TRUE)"), "decals"),
    "color-too": (("glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE)", "glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE)"),
                  "decals"),
    "depth-too": (("glDepthMask(GL_FALSE)", "(void)0"), "decals"),
    "stencil-too": (("glStencilMask(0)", "(void)0"), "decals"),
    "equation-left": (("glBlendEquation(gl_state.blend_equation)", "(void)0"), "state"),
    "pass-left": (("glUniform1i(alpha_clamp_uniform, 0)", "(void)0"), "state"),
    "depth-left": (("glDepthMask(GL_TRUE)", "(void)0"), "state"),
    "stencil-left": (("glStencilMask(gl_state.stencil_write_mask)", "(void)0"), "state"),
    "every-blend": (("> 1.0f + 1.0e-4f", "> 0.5f"), "which"),
    "no-blend": (("> 1.0f + 1.0e-4f", "> 4.0f"), "which"),
    "next-draw-too": (("\talpha_clamp_uniform = -1;", ""), "which"),
    "any-buffer": (("target_unclamped && ", "(target_unclamped || TRUE) && "), "which"),
    "any-program": (("!key.source_blend && ", ""), "which"),
    "counted": ((" && !device.visibility_test_active", ""), "which"),
}


def generated(control=None):
    device = read("port/linux/src/d3d8_gl.c")
    states = read("port/include/xdk/xdk_pdb.h")
    start = device.index("\tkey.hdr_alpha_clamp = ")
    end = "\talpha_clamp_uniform = -1;\n"
    code = {
        "states.inc": "\n".join(
            [enum_with(states, name) for name in ("D3DBLEND_ZERO", "D3DBLENDOP_ADD", "D3DRS_SRCBLEND")] +
            ["#define D3DCOLORWRITEENABLE_ALPHA (1L << 24)", "#define D3DCOLORWRITEENABLE_ALL 0x01010101L"]),
        "clamp.inc": "\n".join(["static GLint alpha_clamp_uniform = -1;"] + [function(device, name) for name in (
            "blend_factor_alpha", "blend_alpha_past_one", "alpha_clamp_begin", "alpha_clamp_end",
            "draw_arrays", "draw_elements", "draw_elements_base_vertex")]),
        "key.inc": device[start:device.index(end, start) + len(end)],
    }
    if control:
        before, after = CONTROLS[control][0]
        name = "key.inc" if before in code["key.inc"] else "clamp.inc"
        code[name] = mutated(code[name], before, after)
    return tuple(code.items())


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("hdr_alpha_clamp", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("hdr_alpha_clamp", generated(control)), CONTROLS[control][1])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_every_draw_goes_through_it():
    """no draw of the game's is given to OpenGL past the functions that draw it again"""
    device = read("port/linux/src/d3d8_gl.c")
    for name, count in (("glDrawElementsBaseVertex(", 2), ("glDrawElements(", 2)):
        assert device.count(name) == count, name
    for name in ("draw_arrays", "draw_elements", "draw_elements_base_vertex"):
        assert device.count(f"\t{name}(") >= 1, name


def test_the_pass_in_the_shader():
    """the program writes one in the pass, and has it only with the key's hdr_alpha_clamp"""
    shader = function(read("port/linux/src/nv2a_psh.c"), "nv2a_pixel_shader_to_glsl")
    guard = "if (key->hdr_alpha_clamp)\n\t\txgpu_text_append(&text, "
    assert shader.count("alpha_clamp_pass") == 2
    assert guard + '"uniform bool alpha_clamp_pass;\\n");' in shader
    assert guard + '"\\tif (alpha_clamp_pass)\\n\\t\\tfragment_color = vec4(1.0);\\n");' in shader
