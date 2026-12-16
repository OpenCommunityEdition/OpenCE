"""Map-authored slots, custom loadouts and all multiplayer weapon sets."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run  # noqa: E402


def generated(fault=None):
    engine = read("source/game/game_engine.c")
    remap = function(engine, "game_engine_remap_weapon")
    if fault:
        remap = mutated(remap, *fault)
    code = "\n".join((
        enum_with(read("source/game/game_engine.h"), "_loadout_custom,"),
        enum_with(engine, "_weapon_list_flamethrower,"),
        enum_with(engine, "_game_engine_weapons_pistols,"),
        function(engine, "game_globals_get_weapon"),
        function(engine, "list_index_to_weapon_definition_index"),
        function(engine, "weapon_definition_index_to_list_index"),
        remap,
    ))
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", ["xbox", "ce", "mcc"])
def test_remap(case):
    status, output = run(build("ce_weapon_list_slots", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("case, fault", [
    ("ce", ("custom_edition_cache_tags_loaded()", "FALSE")),
    ("mcc", ("mcc_cache_tags_loaded()", "FALSE")),
    ("ce", ("(weapon_set ==", "(weapon_set == _game_engine_weapons_classic || weapon_set ==")),
    ("mcc", ("(weapon_set ==", "(weapon_set == _game_engine_weapons_covenant || weapon_set ==")),
])
def test_negative_control(case, fault):
    status, output = run(build("ce_weapon_list_slots", generated(fault)), case)
    assert status == CHECK_FAILED, output
