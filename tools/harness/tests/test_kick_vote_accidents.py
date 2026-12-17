"""Scoreboard confirmations and the vote keys and D-pad across menus and the opening delay."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402

CASES = ["adjacent-click", "vote-picked-twice", "running-vote-picked-twice", "switch-confirmation",
         "keys-wait", "held-input"]
ENGINE_FUNCTIONS = ("scoreboard_menu_open", "scoreboard_menu_items", "scoreboard_menu_layout",
                    "scoreboard_menu_pick")

# a fault, the file and function it is in ("" for the declarations), and the case that must catch it
NEGATIVE_CONTROLS = {
    "mute-under-name": (("if (below)\n\t\titems[row++] = _scoreboard_item_cancel;",
                         "if (below)\n\t\titems[row++] = _scoreboard_item_mute;"),
                        "engine", "scoreboard_menu_layout", "adjacent-click"),
    "vote-picked-once": (("scoreboard_menu.pending_item != item", "FALSE"), "engine", "scoreboard_menu_pick",
                         "vote-picked-twice"),
    "no-pick-again-label": (("L\"Kick vote: pick again\"", "L\"Start a vote to kick\""), "engine",
                            "scoreboard_menu_items", "vote-picked-twice"),
    "no-reset": (("scoreboard_menu.pending_item = NONE;", ";"), "engine", "scoreboard_menu_open",
                 "vote-picked-twice"),
    "keys-at-once": (("if (network_vote_wait_seconds(status.seconds_left))", "if (FALSE)"), "votekick",
                     "network_vote_choose", "keys-wait"),
    "held-direction": (("pad_held = pad;", "pad_held = 0;"), "chat", "chat_vote_input", "held-input"),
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
    for file, source, names in (("engine", engine, ENGINE_FUNCTIONS),
                                ("votekick", votekick, ("network_vote_wait_seconds", "network_vote_choose")),
                                ("chat", read("port/linux/game/network_chat.c"), ("chat_vote_input",))):
        for name in names:
            code = function(source, name)
            if fault and file == faulty_file and name == faulty_function:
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
