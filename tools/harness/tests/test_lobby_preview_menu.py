"""The pre-join roster pager and party controls against delayed preview replies."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run, structure  # noqa: E402


def preview(fault=None):
    menu = read("port/linux/game/menu_functions.c")
    rows = constant(read("port/linux/game/menu_lobby.h"), "LOBBY_ROWS")
    browser_rows = constant(read("port/linux/game/menu_lobby.h"), "BROWSER_ROWS")
    profiles = constant(read("source/game/players.h"), "MAXIMUM_LOCAL_PLAYERS")
    names = ("descendant", "named", "screen_of", "visible_set", "focus_row", "focus_off_hidden",
             "preview_reset", "lobby_page_counts", "lobby_scroll", "sibling_index", "lobby_page",
             "browser_row_index", "pc_menu_browser_star_click", "lobby_browser_focus_row", "browser_choose", "pc_menu_lobby_scroll", "lobby_page_buttons", "lobby_column",
             "preview_has_room", "preview_update", "focused_leaf", "lobby_focused_row", "lobby_controller_button")
    code = "\n".join(function(menu, name) for name in names)
    if fault:
        code = mutated(code, *fault)
    limits = f"#define LOBBY_ROWS {rows}\n#define MAXIMUM_LOCAL_PLAYERS {profiles}\n"
    limits += f"#define BROWSER_ROWS {browser_rows}\n"
    width = constant(read("port/linux/game/menu_lobby.h"), "BROWSER_STAR_WIDTH")
    limits += f"#define BROWSER_STAR_WIDTH {width}\n"
    pages = structure(read("port/linux/game/menu_lobby.h"), "lobby_pages")
    return build("lobby_preview_menu", (("preview.inc", limits + code), ("pages.h", pages)))


@pytest.mark.parametrize("case", ["pages", "expired", "party", "teams", "browser", "controller", "actions"])
def test_preview_menu(case):
    status, output = run(preview(), case)
    assert status == 0, output


@pytest.mark.parametrize("case, original, broken", [
    ("actions", "if (controller > 0)", "if (controller > 1)"),
    ("controller", "pages->first[!column] = pages->first[column];", "pages->first[!column] = 0;"),
    ("browser", "lobby_browser.chosen - steps", "lobby_browser.chosen + steps"),
    ("pages", "direction * LOBBY_ROWS", "direction"),
    ("expired", "focus_off_hidden(list);", "if (list->visible) focus_off_hidden(list);"),
    ("party", "players <= MAXIMUM_LOCAL_PLAYERS", "TRUE"),
])
def test_preview_control(case, original, broken):
    status, output = run(preview((original, broken)), case)
    assert status == CHECK_FAILED, output
