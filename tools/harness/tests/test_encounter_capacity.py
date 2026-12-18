"""The largest encounter set the scenario schema accepts fits the map's pools."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402


def generated(fault=None):
    encounters_h = read("source/ai/encounters.h")
    encounters_c = read("source/ai/encounters.c")
    schema = read("port/linux/game/tag_schema_scenario.c")
    values = {
        "MAXIMUM_SQUADS_PER_ENCOUNTER": constant(encounters_h, "MAXIMUM_SQUADS_PER_ENCOUNTER"),
        "MAXIMUM_SQUADS_PER_MAP": constant(encounters_h, "MAXIMUM_SQUADS_PER_MAP"),
        "MAXIMUM_PLATOONS_PER_ENCOUNTER": constant(encounters_h, "MAXIMUM_PLATOONS_PER_ENCOUNTER"),
        "MAXIMUM_PLATOONS_PER_MAP": constant(encounters_h, "MAXIMUM_PLATOONS_PER_MAP"),
        "MAXIMUM_ENCOUNTERS_PER_SCENARIO": constant(schema, "MAXIMUM_ENCOUNTERS_PER_SCENARIO"),
        "MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER": constant(schema, "MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER"),
    }
    code = "\n".join(f"#define {name} {value}" for name, value in values.items()) + "\n"
    if fault:
        code = mutated(code, *fault)
    return (
        ("constants.inc", code),
        ("fit.inc", function(encounters_c, "encounter_definition_fit")),
    )


def test_encounter_capacity():
    status, output = run(build("encounter_capacity", generated()), "schema-maximum")
    assert status == 0, output


def test_negative_control_squads():
    fault = ("#define MAXIMUM_SQUADS_PER_MAP 8192", "#define MAXIMUM_SQUADS_PER_MAP 1024")
    status, output = run(build("encounter_capacity", generated(fault)), "schema-maximum")
    assert status == CHECK_FAILED, output


def test_negative_control_platoons():
    fault = ("#define MAXIMUM_PLATOONS_PER_MAP 4096", "#define MAXIMUM_PLATOONS_PER_MAP 256")
    status, output = run(build("encounter_capacity", generated(fault)), "schema-maximum")
    assert status == CHECK_FAILED, output
