"""Exercise the actual Advanced attachment and pose code on a two-node synthetic model."""
import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, read, run


def code():
    files = [
        "port/linux/game/object_mesh.h", "port/linux/game/advanced_decals.h",
        "port/linux/include/halo_decal_projection.h", "port/linux/game/advanced_biped_decals.h",
        "port/linux/game/advanced_decal_geometry.h", "port/linux/game/advanced_decals.c",
        "port/linux/game/advanced_biped_decals.c", "port/linux/game/advanced_decal_geometry.c",
    ]
    generated = [("object_types.inc", enum_with(read("source/objects/object_types.h"), "_object_type_biped"))]
    for path in files:
        name = path.rsplit('/', 1)[-1]
        text = read(path)
        if name.endswith('.c'):
            name = name[:-2] + '.inc'
            text = re.sub(r'^#include .*\n', '', text, flags=re.M)
        elif name in ('advanced_biped_decals.h', 'advanced_decal_geometry.h'):
            text = text.replace('#include "math/real_math.h"', '')
        generated.append((name, text))
    mesh = read("port/linux/game/object_mesh.c")
    generated.append(("mesh_lod.inc", "\n".join(function(mesh, n) for n in ("object_mesh_geometry_index", "object_mesh_lod_differs"))))
    mesh_globals = mesh[mesh.index("static struct object_mesh object_mesh_kept"):mesh.index("/* the same palettes")]
    generated.append(("mesh_cache.inc", mesh_globals + "\n".join(function(mesh, n) for n in (
        "object_mesh_key", "object_mesh_get", "object_mesh_release_strict",
        "object_mesh_release_decal_mesh", "object_mesh_get_strict",
    ))))
    matrix = read("source/math/matrix_math.c")
    generated.append(("matrix.inc", "\n".join(function(matrix.replace("real_vector3d *\n", "real_vector3d *"), n) for n in (
        "matrix4x3_transform_point", "matrix4x3_inverse_transform_point", "matrix4x3_transform_normal", "matrix4x3_inverse_transform_normal",
    ))))
    return tuple(generated)


@pytest.mark.parametrize("case", ["deform", "visibility", "lifecycle", "impact", "ray_clip", "render_pose", "seams", "pose_allocation_failure", "split_seam", "impact_side", "lod_backface", "lod", "lod_miss", "lod_capacity", "lod_selection", "object_receivers", "object_motion", "rigid_object", "object_effect", "object_lod_visibility", "large_object_reach", "mesh_startup", "mesh_allocation_failure", "mesh_cache_reset"])
def test_advanced_biped_decals(case):
    status, output = run(build("advanced_biped_decals", code()), case)
    assert status == 0, output
