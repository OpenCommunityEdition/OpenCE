"""The actual Advanced material filter must match the model's depth and alpha-test paths."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, read, run


def code():
    renderer = read("source/rasterizer/xbox/rasterizer_xbox_models.c")
    mesh = read("port/linux/game/object_mesh.c")
    return (("under_test.inc", "\n".join((
        enum_with(renderer, "_shader_model_not_alpha_tested_bit"),
        enum_with(renderer, "_shader_environment_alpha_tested_bit"),
        function(renderer, "rasterizer_model_decal_opaque_bitmap_group"),
        function(renderer, "rasterizer_model_advanced_decal_receiver"),
        function(mesh, "object_mesh_shader_eligible"),
    ))),)


@pytest.mark.parametrize("case", ["overlay", "cutout", "environment", "missing"])
def test_advanced_decal_materials(case):
    status, output = run(build("advanced_decal_materials", code()), case)
    assert status == 0, output
