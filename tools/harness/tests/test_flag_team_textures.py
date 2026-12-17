"""Draw two CTF objects sharing a model through the game's actual texture bindings."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run


def generated(fault=None):
    models = read("source/models/models.c")
    mods = read("port/linux/game/mod_bitmaps.c")
    raster = "source/rasterizer/xbox/rasterizer_xbox_"
    camo = read(raster + "active_camouflage.c")
    draw = read(raster + "models.c")
    shadows = read(raster + "shadows.c")
    first = function(read("source/interface/first_person_weapons.c"), "first_person_weapon_draw")
    weapon, hands = re.findall(r"render_model\([^;]*?first_person_weapon->weapon_index,\s*0,\s*([^;]*?)\);", first)
    transfer = re.search(r"model_parameters.geometry_flags \|= flags [^;]+;", models)[0]
    partial = re.search(r"parameters.geometry_flags = group->geometry_flags[^;]+;", camo)[0]

    def bindings(source, field):
        return "\n".join(re.findall(r"rasterizer_set_texture\([^;]*?" + re.escape(field) + r"[^;]*?;", source))

    code = "\n".join([
        enum_with(read("source/game/game_engine.h"), "game_engine_ctf,"),
        re.search(r"#define RASTERIZER_FLAG_TEAM_MASK .*", read("source/rasterizer/rasterizer.h"))[0],
        enum_with(read("source/rasterizer/rasterizer.h"), "_rasterizer_geometry_red_flag_bit"),
        function(models, "model_flag_team_flags"),
        function(read("port/linux/src/port_mods.c"), "port_mods_file_flag_team_permutations"),
        *(function(mods, name) for name in ("bitmap_has_flag_team_layout", "override_get", "mod_bitmaps_have_flag_teams")),
        function(read("source/rasterizer/rasterizer_model_types.h"), "model_base_map_permutation"),
    ])
    if fault:
        code = mutated(code, *fault)
    return (("under_test.inc", code), ("weapon.inc", weapon), ("hands.inc", hands),
            ("transfer.inc", transfer), ("partial.inc", partial),
            ("model.inc", bindings(draw, "shader_model->model.")),
            ("shadow.inc", bindings(shadows, "model->base_map.index")),
            ("camo.inc", bindings(camo, "model->model.base_map.index")))


@pytest.mark.parametrize("case", ["flags", "objects", "priority", "layout", "bindings"])
def test_flag_team_textures(case):
    status, output = run(build("flag_team_textures", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("case, fault", [
    ("objects", ("game_engine_get_variant()->game_engine_index != game_engine_ctf", "FALSE")),
    ("priority", ("!port_mods_file_flag_team_permutations(made->file)", "FALSE")),
    ("bindings", ("permutation || !(flags", "!(flags")),
])
def test_negative_control(case, fault):
    status, output = run(build("flag_team_textures", generated(fault)), case)
    assert status == CHECK_FAILED, output
