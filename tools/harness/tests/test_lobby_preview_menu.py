"""The pre-join roster pager and party controls against delayed preview replies."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402


def preview(fault=None):
    menu = read("port/linux/game/menu_functions.c")
    rows = constant(read("port/linux/game/menu_lobby.h"), "LOBBY_ROWS")
    profiles = constant(read("source/game/players.h"), "MAXIMUM_LOCAL_PLAYERS")
    names = ("descendant", "named", "screen_of", "visible_set", "focus_row", "focus_off_hidden",
             "preview_reset", "preview_page", "lobby_page", "pc_menu_lobby_scroll",
             "preview_has_room", "preview_update")
    code = "\n".join(function(menu, name) for name in names)
    if fault:
        code = mutated(code, *fault)
    limits = f"#define LOBBY_ROWS {rows}\n#define MAXIMUM_LOCAL_PLAYERS {profiles}\n"
    return build("lobby_preview_menu", (("preview.inc", limits + code),))


@pytest.mark.parametrize("case", ["pages", "expired", "party"])
def test_preview_menu(case):
    status, output = run(preview(), case)
    assert status == 0, output


@pytest.mark.parametrize("case, original, broken", [
    ("pages", "preview_first + direction * LOBBY_ROWS", "preview_first + direction"),
    ("expired", "focus_off_hidden(list);", "if (list->visible) focus_off_hidden(list);"),
    ("party", "players <= MAXIMUM_LOCAL_PLAYERS", "TRUE"),
])
def test_preview_control(case, original, broken):
    status, output = run(preview((original, broken)), case)
    assert status == CHECK_FAILED, output
