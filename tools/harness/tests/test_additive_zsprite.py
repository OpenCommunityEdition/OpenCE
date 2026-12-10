"""Translate the particle stages with the draw's effective blend and write masks."""
import pytest
from tools.harness import build, enum_with, function, read, run, structure


@pytest.mark.parametrize("gles", [False, True])
def test_particle_depth_lookup(gles):
    header = read("port/linux/src/xgpu.h")
    shader = read("port/linux/src/nv2a_psh.c")
    states = read("port/include/xdk/xdk_pdb.h")
    parts = [
        "#define HALO_GLES 1" if gles else "",
        enum_with(states, "D3DRS_PSALPHAINPUTS0"), enum_with(states, "D3DTSS_MIPMAPLODBIAS"),
        enum_with(header, "_xgpu_sampler_none"), enum_with(shader, "_mode_none"),
        structure(header, "xgpu_text"), structure(header, "nv2a_pixel_shader_key"),
        function(read("port/linux/src/xgpu_text.c"), "xgpu_text_append"),
        function(read("port/linux/src/d3d8_gl.c"), "additive_zsprite_draw"),
        shader[shader.index("static unsigned long stage_mode("):shader.index("/* ---------- the whole shader")],
    ]
    executable = build("additive_zsprite", (("under_test.inc", "\n".join(parts)),))
    status, output = run(executable, "translate")
    assert status == 0, output
