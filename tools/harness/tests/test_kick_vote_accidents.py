"""The real scoreboard menu (game_engine.c) and vote keys (network_votekick.c) keep a vote to kick from being started
or voted by accident: the vote is not the item under the name and is picked twice, and F1 and F2 wait out a vote's
first seconds."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402

CASES = ["vote-not-under-name", "vote-picked-twice", "running-vote-picked-twice", "keys-wait"]
ENGINE_FUNCTIONS = ("scoreboard_menu_items", "scoreboard_menu_pick")

# a fault, the file and function it is in ("" for the declarations), and the case that must catch it
NEGATIVE_CONTROLS = {
    "vote-first": (("{\n\t_scoreboard_item_mute,\n\t_scoreboard_item_host_mute,\n\t_scoreboard_item_vote,",
                    "{\n\t_scoreboard_item_vote,\n\t_scoreboard_item_mute,\n\t_scoreboard_item_host_mute,"),
                   "engine", "", "vote-not-under-name"),
    "vote-picked-once": (("if (!scoreboard_menu.vote_picked)", "if (0)"), "engine", "scoreboard_menu_pick",
                         "vote-picked-twice"),
    "no-pick-again-label": (("L\"Start a vote to kick: pick again\"", "L\"Start a vote to kick\""), "engine",
                            "scoreboard_menu_items", "vote-picked-twice"),
    "keys-at-once": (("if (status.seconds_left > VOTE_SECONDS - VOTE_CHOOSE_DELAY_SECONDS)", "if (0)"), "votekick",
                     "network_vote_choose", "keys-wait"),
    "keys-wait-too-long": (("status.seconds_left > VOTE_SECONDS - VOTE_CHOOSE_DELAY_SECONDS",
                            "status.seconds_left >= VOTE_SECONDS - VOTE_CHOOSE_DELAY_SECONDS"), "votekick",
                           "network_vote_choose", "keys-wait"),
}


def generated(control=None):
    engine = read("source/game/game_engine.c")
    votekick = read("port/linux/game/network_votekick.c")
    fault = faulty_file = faulty_function = None
    if control:
        fault, faulty_file, faulty_function, _ = NEGATIVE_CONTROLS[control]
    if fault and not faulty_function:
        engine = mutated(engine, *fault)
    config = ""
    for name in ("VOTE_SECONDS", "VOTE_CHOOSE_DELAY_SECONDS"):
        config += f"#define {name} {constant(votekick, name)}\n"
    match = re.search(r"^enum\n\{\n\t_scoreboard_item_\w+,.*?^\};\n", engine, re.M | re.S)
    assert match, "the scoreboard menu's items not found in game_engine.c"
    config += match.group(0)
    match = re.search(r"^static struct\n\{\n\tlong player_index;.*?^\} scoreboard_menu = .*?;\n", engine, re.M | re.S)
    assert match, "the scoreboard menu's structure not found in game_engine.c"
    config += match.group(0)
    text = ""
    for name in ENGINE_FUNCTIONS:
        code = function(engine, name)
        if fault and faulty_file == "engine" and name == faulty_function:
            code = mutated(code, *fault)
        text += code + "\n"
    code = function(votekick, "network_vote_choose")
    if fault and faulty_file == "votekick":
        code = mutated(code, *fault)
    text += code + "\n"
    return (("config.inc", config), ("under_test.inc", text))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("kick_vote_accidents", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    case = NEGATIVE_CONTROLS[control][3]
    status, output = run(build("kick_vote_accidents", generated(control)), case)
    assert status == CHECK_FAILED, f"a fault ({control}) passed '{case}': the test cannot see it"
