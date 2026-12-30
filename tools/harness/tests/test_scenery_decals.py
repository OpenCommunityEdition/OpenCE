"""Check the real scenery and device decal helpers without map assets or a renderer."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, constant, enum_with, function, inline, mutated, read, run, structure


def code():
    decals = read("source/effects/decals.c")
    collision = read("source/physics/collision_bsp.c")
    definitions = read("source/physics/collision_bsp_definitions.h")
    objects = read("source/objects/objects.h")
    renderer = read("source/rasterizer/xbox/rasterizer_xbox_decals.c")
    # Import the engine macro rather than a more permissive test substitute.
    # VALID_INDEX historically does not parenthesize its arguments.
    structs = [
        next(line for line in read("source/cseries/cseries.h").splitlines()
             if line.startswith("#define VALID_INDEX(")),
        next(line for line in read("source/effects/decals.h").splitlines()
             if line.startswith("#define DECAL_COLLISION_OBJECT_TYPE_MASK ")),
        enum_with(decals, "_decal_locked_bit"),
        enum_with(decals, "_collision_surface_two_sided_bit"),
        enum_with(read("source/effects/decal_definitions.h"), "_decal_definition_water_effect_bit"),
        enum_with(definitions, "MAXIMUM_EDGES_PER_COLLISION_SURFACE"),
        enum_with(objects, "_object_invisible_bit"),
        enum_with(objects, "_object_dead_bit"),
        enum_with(read("source/objects/object_types.h"), "_object_type_biped"),
        enum_with(read("source/physics/collisions.h"), "_collision_result_media"),
        enum_with(read("source/physics/collisions.h"), "_collision_test_front_facing_surfaces_bit"),
        f"enum {{ MAXIMUM_REGIONS_PER_OBJECT = {constant(read('source/objects/object_definitions.h'), 'MAXIMUM_REGIONS_PER_OBJECT')}, MAXIMUM_CLUSTERS_PER_STRUCTURE = {constant(read('source/structures/structures.h'), 'MAXIMUM_CLUSTERS_PER_STRUCTURE')} }};",
        *(structure(definitions, name) for name in ("collision_surface", "collision_edge", "collision_vertex", "collision_bsp", "collision_node")),
        structure(read("source/physics/collision_models.h"), "collision_model_instance"),
        structure(decals, "object_decal_attachment"),
        structure(decals, "object_decal_effect_impact"),
    ]
    funcs = [
        *(function(collision, name) for name in ("collision_surface_edge_ring_continues", "collision_bsp_valid_surface_index")),
        *(inline(read("source/math/real_math.h"), name) for name in (
            "dot_product3d", "negate_vector3d", "plane3d_negate")),
        inline(read("source/physics/bsp3d.h"), "bsp3d_get_plane_from_designator"),
        *(function(read("source/math/matrix_math.c"), name) for name in (
            "matrix4x3_transform_point", "matrix4x3_inverse_transform_point",
            "matrix4x3_transform_normal", "matrix4x3_transform_plane")),
        *(function(decals, name) for name in (
            "decal_collision_geometry_enabled", "decal_collision_edge_vertices_valid", "decal_object_surface_valid",
            "decal_object_bsp", "decal_object_collision", "decal_object_test_vector",
            "decal_object_record_effect_impact", "decal_object_forget_effect_impact",
            "decal_object_new_from_effect_impact", "decal_projection_bitmap_group",
            "decal_object_render_matrix", "decal_object_find_cluster", "decal_object_update", "decal_object_discard", "decal_new")),
        *(function(renderer, name) for name in ("rasterizer_decal_set_vertex", "rasterizer_object_decal_draw")),
        function(read("source/rasterizer/xbox/rasterizer_xbox_models.c"), "rasterizer_model_record_depth"),
    ]
    return (("definitions.inc", "\n".join(structs)), ("under_test.inc", "\n".join(funcs)))


@pytest.mark.parametrize("case", ["surface", "plane_designators", "flags", "ray", "routing", "projection_failure", "attachment", "movement", "bsp_transition", "render", "impact", "impact_direction", "impact_lifetime", "object_types", "device_movement", "device_lifetime", "vehicle_routing", "advanced_depth_hook", "device_permutation", "biped_exclusion", "missing_bitmap", "mode_routing"])
def test_scenery_decals(case):
    status, output = run(build("scenery_decals", code()), case)
    assert status == 0, output


def test_failed_projection_retries_the_level():
    definitions, (name, functions) = code()
    broken = mutated(functions, "object_decal_created = decal_new_from_collision(",
                     "object_decal_created = TRUE; decal_new_from_collision(")
    status, output = run(build("scenery_decals", (definitions, (name, broken))), "projection_failure")
    assert status == 1 and "failed Basic projection lost the level decal" in output


def test_scenery_decal_rejects_stale_attachment():
    definitions, (name, functions) = code()
    broken = mutated(functions, "attachment->decal_index == decal_index &&", "TRUE &&")
    status, output = run(build("scenery_decals", (definitions, (name, broken))), "attachment")
    assert status == 1 and "reused decal slot drawn" in output


def test_basic_excludes_vehicles():
    (name, definitions), functions = code()
    broken = mutated(definitions, "(_object_mask_scenery | _object_mask_device)", "(_object_mask_scenery | _object_mask_device | _object_mask_vehicle)")
    status, output = run(build("scenery_decals", ((name, broken), functions)), "object_types")
    assert status == 1 and "incorrect object type eligibility" in output


def test_device_decal_survives_wall_pocket():
    definitions, (name, functions) = code()
    broken = mutated(functions, "!TEST_FLAG(_object_mask_device, attachment->object_type)", "TRUE")
    status, output = run(build("scenery_decals", (definitions, (name, broken))), "device_movement")
    assert status == 1 and "door decal was discarded or rendered in solid BSP" in output


def test_advanced_depth_requires_depth_write():
    definitions, (name, functions) = code()
    broken = mutated(functions, "depth_write && triangle_count > 0", "triangle_count > 0")
    status, output = run(build("scenery_decals", (definitions, (name, broken))), "advanced_depth_hook")
    assert status == 1 and "non-depth-writing or empty model marked" in output


def test_device_decal_invalidates_raw_permutation():
    definitions, (name, functions) = code()
    broken = mutated(functions, "permutation != attachment->region_permutation", "FALSE")
    status, output = run(build("scenery_decals", (definitions, (name, broken))), "device_permutation")
    assert status == 1 and "changed region with same BSP retained" in output


def test_collision_decals_do_not_target_bipeds():
    (name, definitions), functions = code()
    broken = mutated(definitions, "(_object_mask_scenery | _object_mask_device)",
                     "(_object_mask_scenery | _object_mask_device | _object_mask_unit)")
    status, output = run(build("scenery_decals", ((name, broken), functions)), "biped_exclusion")
    assert status == 1 and "biped ray accepted" in output


def test_basic_vehicle_ray_filter():
    definitions, (name, functions) = code()
    broken = mutated(functions, "(FLAG(_collision_test_objects_vehicles_bit) | FLAG(_collision_test_objects_bipeds_bit)) : 0)",
                     "(FLAG(_collision_test_objects_vehicles_bit) | FLAG(_collision_test_objects_bipeds_bit)) : FLAG(_collision_test_objects_vehicles_bit))")
    status, output = run(build("scenery_decals", (definitions, (name, broken))), "vehicle_routing")
    assert status == 1 and "Basic ray includes vehicles" in output


def test_debug_decals_restores_stock_visualization():
    # This guard controls the stock debug geometry, not verbose impact logs.
    visualization = function(read("source/effects/decals.c"), "render_debug_decals")
    assert "if (debug_decals)" in visualization
    assert "debug_decals_verbose" not in visualization
