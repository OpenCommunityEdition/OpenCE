"""Automatic scenery keeps its first model choices across multiplayer BSP switches."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run


def compiled(fault=None):
    source = read("port/linux/game/network_objects.c")
    placements = constant(read("source/scenario/scenario.h"), "MAXIMUM_SCENERY_DATUMS_PER_SCENARIO")
    regions = constant(read("source/objects/object_definitions.h"), "MAXIMUM_REGIONS_PER_OBJECT")
    preserve = function(source, "network_objects_preserve_scenery_permutations")
    code = source[source.index("struct scenery_permutation\n"):source.index(preserve)] + preserve
    code += "\n" + function(source, "network_objects_new_game")
    if fault:
        code = mutated(code, *fault)
    config = (f"#define MAXIMUM_SCENERY_DATUMS_PER_SCENARIO {placements}\n"
              f"#define MAXIMUM_REGIONS_PER_OBJECT {regions}\n")
    return build("scenery_permutations", (("config.inc", config), ("under_test.inc", code)))


@pytest.mark.parametrize("case", ["reconnect", "new-game", "definition", "excluded", "bounds"])
def test_scenery(case):
    status, output = run(compiled(), case)
    assert status == 0, output


@pytest.mark.parametrize("case, fault", [
    ("reconnect", ("choice->definition_index != object->definition_index", "TRUE")),
    ("new-game", ("scenery_permutations_new_game();", "")),
    ("excluded", ("scenario->structure_bsp_references.count > 1 &&", "")),
])
def test_negative_control(case, fault):
    status, output = run(compiled(fault), case)
    assert status == CHECK_FAILED, output
