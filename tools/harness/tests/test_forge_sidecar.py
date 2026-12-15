"""Sidecar `.txt` map summary parsing and gametype detection (custom_edition_maps.c)."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure


def generated(fault=None):
    src = read("port/linux/game/custom_edition_maps.c")
    code = function(src, "custom_edition_map_format_forge_summary")

    fhb = read("port/linux/game/forge_cache_builder.h")
    types = "\n".join([
        "#define FORGE_SIDECAR_PHYSICS_COUNT 3",
        f"#define FORGE_TAG_PATH_MAX 256",
        f"#define FORGE_MAX_DEFAULT_OBJECT_EDITS 256",
        enum_with(fhb, "FORGE_SCEN_CAT_NONE"),
        structure(fhb, "forge_default_object_edit"),
    ])

    fs = read("port/linux/game/forge_sidecar.c")
    types += "\n" + structure(fs, "forge_sidecar_tag_instance") + "\n" + structure(fs, "forge_sidecar_spawn") + "\n" + structure(fs, "forge_sidecar_netgame_flag") + "\n"

    fn_names = [
        "forge_validate_map_leaf",
        "forge_crc32_skip_cr",
        "parse_hex_u32_exact8",
        "forge_sidecar_verify_checksum",
        "forge_is_finite_float",
        "forge_valid_coord",
        "forge_valid_angle",
        "forge_clamp_int",
        "forge_sidecar_parse_object_line",
        "forge_sidecar_parse_default_edit_line",
        "forge_sidecar_parse_spawn_line",
        "forge_sidecar_parse_flag_line",
        "forge_sidecar_parse_prespawn_data",
        "read_entire_text_file",
        "load_verified_sidecar_for_leaf",
    ]
    sidecar_code = "\n".join(function(fs, name) for name in fn_names)

    functions = ("is_object_group_tag", "resolve_active_map_object_tag", "forge_edit_matches_tag", "leaf_from_path",
                 "sidecar_read_base_map", "find_mp_level_index", "forge_edit_is_equipment", "equipment_edit_index",
                 "forge_sidecar_local", "forge_sidecar_clear_selection", "forge_sidecar_choose_multiplayer_map",
                 "apply_scenario_spawns", "apply_scenario_netgame_flags", "forge_sidecar_uses_team_starts",
                 "forge_sidecar_prepare_map", "forge_sidecar_dispose_map",
                 "forge_sidecar_should_skip_netgame_equipment_spawn")
    round_code = "\n".join(function(fs, name) for name in functions)
    round_code += "\n" + enum_with(read("port/linux/src/master_list.h"), "_master_listings_both")
    round_code += "\n" + function(read("port/linux/game/menu_functions.c"), "lobby_browser_valid_games")

    round_code += "\n" + function(read("source/effects/particle_systems.c"), "particle_system_orphan")

    if fault:
        if fault[0] in code:
            code = mutated(code, *fault)
        else:
            sidecar_code = mutated(sidecar_code, *fault)
    return (
        ("under_test.inc", code),
        ("round.inc", round_code),
        ("sidecar_types.inc", types),
        ("sidecar_under_test.inc", sidecar_code),
    )


@pytest.mark.parametrize("case", [
    "basic", "modes", "sp_default", "invalid",
    "leaf_validation", "finite_and_clamp", "checksum_and_prev", "prespawn_index_and_clear", "local_round",
    "tag_identity", "orphan_particles", "installed_sidecar",
])
def test_case(case):
    status, output = run(build("forge_sidecar", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("fault,case", [
    (('if (placed_obj_cnt == 0 && header_obj_cnt > 0', 'if (0 && header_obj_cnt > 0'), 'basic'),
    (('has_koth = 1;', 'has_koth = 0;'), 'modes'),
    (('is_sp_base = 1;', 'is_sp_base = 0;'), 'sp_default'),
    (('strstr(buf, "[OpenCE Forge Map]") == NULL && strstr(buf, "[ForgeState]") == NULL', '0'), 'invalid'),
    (('if (_stricmp(stem, reserved_names[i]) == 0)', 'if (0)'), 'leaf_validation'),
    (('return forge_is_finite_float(v) && v >= -50000.0f && v <= 50000.0f;', 'return 1;'), 'finite_and_clamp'),
    (('return forge_crc32_skip_cr(state_start, (size_t)(end - state_start)) == expected_crc;', 'return 1;'), 'checksum_and_prev'),
    (('if (strcmp(line, "ClearStockObjects=1") == 0)', 'if (0)'), 'prespawn_index_and_clear'),
])
def test_negative_control(fault, case):
    status, output = run(build("forge_sidecar", generated(fault)), case)
    assert status == CHECK_FAILED, output
