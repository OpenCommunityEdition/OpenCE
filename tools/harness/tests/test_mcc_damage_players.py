import pytest
from tools.harness import build, enum_with, function, mutated, read, run

CASES = ["kicker", "other-player", "enemy", "object", "multiplayer", "other-map", "unflagged", "owner"]


def area_checks(damage_c=None):
    """area_of_effect_cause_damage_to_object's owner, friends and MCC player checks, as a function."""
    code = function(damage_c or read("source/objects/damage.c"), "area_of_effect_cause_damage_to_object")
    start = code.index("\tif (TEST_FLAG(damage_effect->damage.flags, _damage_does_not_hurt_owner_bit)")
    end = code.index("\tif (can_damage &&\n\t\tTEST_FLAG(damage_effect->damage.flags, _damage_infection_form_pop_bit))")
    body = code[start:end].replace("can_damage = FALSE", "*can_damage = FALSE")
    return ("static void area_checks(struct damage_effect_definition *damage_effect, struct damage_data *damage,\n"
            "\tstruct object_datum *object, long object_index, boolean *can_damage)\n{\n" + body + "}\n")


def executable(checks=None, predicate=None):
    mcc = read("port/linux/game/mcc_damage.c")
    enums = (enum_with(read("source/objects/damage.c"), "_damage_does_not_hurt_owner_bit") + "\n" +
             enum_with(mcc, "_mcc_damage_does_not_hurt_players_bit") + "\n")
    code = (predicate or function(mcc, "mcc_damage_spares_player")) + "\n" + (checks or area_checks())
    return build("mcc_damage_players", (("enums.inc", enums), ("under_test.inc", code)))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(executable(), case)
    assert status == 0, output


def test_unwired_regression():
    """Without the call in the area damage, the kick hurts its kicker."""
    damage_c = mutated(read("source/objects/damage.c"),
                       "if (mcc_damage_spares_player(&damage_effect->damage, object_index))", "if (FALSE)")
    status, output = run(executable(checks=area_checks(damage_c)), "kicker")
    assert status == 1, output


def test_engine_gate_regression():
    """MCC leaves the flag alone in a multiplayer game."""
    predicate = mutated(function(read("port/linux/game/mcc_damage.c"), "mcc_damage_spares_player"),
                        "if (game_engine_running()) return FALSE;", "")
    status, output = run(executable(predicate=predicate), "multiplayer")
    assert status == 1, output
