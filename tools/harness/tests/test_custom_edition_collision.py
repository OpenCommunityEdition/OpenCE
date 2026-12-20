"""Exercise the collision model's CE preparation and the ordinary edge walk."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, inline, read, run, structure


@pytest.mark.parametrize("case", [
    "unchanged", "swapped-owners", "swapped-starts", "xbox", "wrong-plane", "wrong-reference",
    "missing-reference", "broken-link", "stray-edge", "bad-vertex", "disconnected", "flat", "reversed",
    "bad-plane", "bad-start", "conflicting-reference", "conflicting-plane", "indirect", "one-way", "ambiguous", "nan",
])
def test_collision(case):
    schema = read("port/linux/game/tag_schema_collision.c")
    header = read("port/linux/game/tag_schema.h")
    validator = read("port/linux/game/tag_validate.c")
    bsp = read("source/physics/collision_bsp_definitions.h")
    maths = read("source/math/real_math.h")
    source = [structure(bsp, name) for name in ("collision_surface", "collision_vertex", "collision_edge")]
    source += [structure(schema, "bsp2d_reference"), structure(bsp, "collision_bsp")]
    source += [inline(maths, name) for name in (
        "vector_from_points3d", "dot_product3d", "cross_product3d", "triple_product3d", "plane3d_distance_to_point")]
    source += [read("port/linux/game/custom_edition_collision.inl"), function(schema, "collision_surfaces_check")]
    fields = schema.index("static struct tag_schema_field const collision_model_bsp_fields[]")
    source += [header[header.index("enum tag_schema_field_type"):header.index("struct tag_schema_group\n")],
               enum_with(validator, "_pass_extents"), function(validator, "validate_fields"),
               schema[fields:schema.index("};", fields) + 2]]
    status, output = run(build("custom_edition_collision", (("under_test.inc", "\n".join(source)),)), case)
    assert status == 0, output
