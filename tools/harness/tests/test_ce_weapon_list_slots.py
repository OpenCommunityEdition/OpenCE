"""The globals' weapon list's second and third places (the Xbox's cut flamethrower and gravity rifle) become rocket
launchers only on the Xbox's maps: a Custom Edition or MCC map's weapons there (Bigass V3's ODST pistol and gauss
sniper) stay."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run  # noqa: E402


FAULTS = {
    "xbox-only": " &&\n\t\t!custom_edition_cache_tags_loaded() && !mcc_cache_tags_loaded()",
    "no-mcc": " && !mcc_cache_tags_loaded()",
}


def generated(fault=None):
    engine = read("source/game/game_engine.c")
    remap = function(engine, "game_engine_remap_weapon")
    if fault:
        remap = mutated(remap, FAULTS[fault], "")
    code = "\n".join((
        enum_with(read("source/game/game_engine.h"), "_loadout_custom,"),
        enum_with(engine, "_weapon_list_flamethrower,"),
        enum_with(engine, "_game_engine_weapons_pistols,"),
        remap,
    ))
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", [
    "xbox", "xbox-custom-loadout", "custom-edition", "mcc", "custom-edition-custom-loadout", "custom-edition-weapon-set"])
def test_remap(case):
    status, output = run(build("ce_weapon_list_slots", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("fault, case", [
    ("xbox-only", "custom-edition"), ("xbox-only", "custom-edition-custom-loadout"), ("no-mcc", "mcc")])
def test_negative_control(fault, case):
    status, output = run(build("ce_weapon_list_slots", generated(fault)), case)
    assert status == CHECK_FAILED, output
