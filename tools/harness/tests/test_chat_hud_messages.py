"""The text chat with the touch controls: its lines go under the HUD's messages (the kill feed, a race's laps), which
share the top left, not over them."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402

CASES = ["no-messages", "under-them", "never-none", "typing", "custom-hud"]
NEGATIVE_CONTROLS = {
    "over-the-messages": (("column->y0 = messages->y1;", ""), "under-them"),
    "moved-up": (("messages->y1 <= column->y0 || ", ""), "no-messages"),
    "rows-kept": (("if (!typing)", "if (FALSE)"), "under-them"),
    "no-row-left": (("CHAT_LINES_SHOWN_ANDROID_LEAST);", "0);"), "never-none"),
    "rows-lost-typing": (("if (!typing)", "if (TRUE)"), "typing"),
}


def generated(fault=None):
    chat = read("port/linux/game/network_chat.c")
    code = function(chat, "chat_clear_of_hud_messages")
    if fault:
        code = mutated(code, *fault)
    config = "".join(f"#define {name} {constant(chat, name)}\n"
                     for name in ("CHAT_LINES_SHOWN_ANDROID", "CHAT_LINES_SHOWN_ANDROID_LEAST"))
    return (("config.inc", config), ("under_test.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("chat_hud_messages", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("chat_hud_messages", generated(fault)), case)
    assert status == CHECK_FAILED, f"the code with a fault ({control}) passed '{case}': the test cannot see it"


def test_the_messages_are_drawn_first_and_noted():
    draw = function(read("port/linux/game/network_chat.c"), "network_chat_draw")
    assert draw.index("if (touch)") < draw.index("chat_clear_of_hud_messages(&column, &rows, line_height, typing);")
    hud = read("source/interface/hud.c")
    assert hud.index("hud_messaging_update(render.local_player_index);") < \
        hud.index("network_chat_draw(render.local_player_index);")
    # forgotten at the start of every view's drawing, so that no line gone, nor another view's, moves the chat
    update = function(read("source/interface/hud_messaging.c"), "hud_messaging_update")
    assert update.index("hud_messaging_bounds.y0 = hud_messaging_bounds.y1 = 0;") < update.index("cinematic_in_progress()")
    assert "hud_messaging_bounds.y1 = (short)(line_cursor.y0 + line_height);" in update
    assert "hud_messaging_bounds.y1 = MAX(hud_messaging_bounds.y1, message_bounds.y1);" in update
