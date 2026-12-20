"""Check the vertices passed to compression, including the untouched shared input."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, inline, read, run, structure  # noqa: E402


@pytest.mark.parametrize("case", ["strip", "strip-tail", "bad-strip", "material", "collapsed", "bad-index", "zero-normal",
                                  "nonfinite", "out-of-memory", "valid"])
def test_custom_edition_tangents(case):
    geometry = read("port/linux/game/custom_edition_geometry.c")
    maths = read("source/math/real_math.h")
    model = read("source/rasterizer/rasterizer_model_types.h")
    definitions = [
        enum_with(read("source/rasterizer/rasterizer_geometry.h"), "_rasterizer_vertex_type_environment_uncompressed"),
        structure(geometry, "environment_vertex_uncompressed"),
        structure(geometry, "custom_edition_model_part"),
        read("port/linux/game/model_strip.h"),
        function(geometry, "custom_edition_strip_triangle_count"),
        structure(read("port/linux/game/model_geometry_types.h"), "model_geometry_part"),
        structure(model, "model_vertex_uncompressed"),
        structure(model, "model_vertex_compressed"),
        structure(read("source/structures/structure_bsp_definitions.h"), "structure_surface"),
        *[inline(maths, name) for name in ("vector_from_points3d", "scale_vector3d", "dot_product3d",
                                           "subtract_vectors3d", "cross_product3d")],
        function(read("source/math/real_math.c"), "perpendicular3d"),
        next(line for line in geometry.splitlines() if line.startswith("#define MAXIMUM_COMPRESSIBLE_COMPONENT")),
        *[function(geometry, name) for name in ("vector_compressible", "tangent_frame_valid", "invalid_tangent_count",
                                               "tangent_frame_make", "reconstruct_tangents",
                                               "custom_edition_model_part_convert", "structure_material_convert")],
    ]
    status, output = run(build("custom_edition_tangents", (("under_test.inc", "\n".join(definitions)),)), case)
    assert status == 0, output
