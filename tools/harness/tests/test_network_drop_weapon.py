"""A weapon that a client's unit drops on the host's word does not keep its trigger held."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run  # noqa: E402

CASES = ["in_hand", "holstered"]
CONTROLS = [
    ("in_hand", "weapon_put_away(weapon_index, TRUE);", ""),
    ("holstered", "unit->unit.current_weapon_index == slot)\n\t{", "TRUE)\n\t{"),
]


def generated(fault=None):
    units = read("source/units/units.c")
    weapons = read("source/items/weapons.c")
    weapon_types = read("source/items/weapons.h")
    code = "\n".join([
        function(weapons, "weapon_put_away"),
        function(units, "unit_network_forget_weapon"),
        function(units, "unit_network_drop_weapon"),
    ])
    if fault:
        code = mutated(code, *fault)
    enums = "\n".join([
        enum_with(read("source/units/units.h"), "MAXIMUM_WEAPONS_PER_UNIT ="),
        enum_with(weapon_types, "_weapon_control_integrated_light_bit = 0"),
        enum_with(weapon_types, "_weapon_state_idle"),
        enum_with(weapon_types, "_trigger_idle = 0"),
    ])
    return (("constants.inc", enums + "\n"), ("under_test.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_drop(case):
    status, output = run(build("network_drop_weapon", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("case,before,after", CONTROLS)
def test_negative_control(case, before, after):
    status, output = run(build("network_drop_weapon", generated((before, after))), case)
    assert status == CHECK_FAILED, output
