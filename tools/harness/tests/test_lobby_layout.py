"""The lobby draws each name, chevron and badge in the row the menu can click."""

import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run, structure  # noqa: E402


def layout(fault=None):
    header = read("port/linux/game/menu_lobby.h")
    lobby = read("port/linux/game/menu_lobby.c")
    xml = ET.fromstring(read("port/assets/menus/ce/main_menu.multiplayer_type_select.lobby.xml"))
    widgets = {w.get("name"): w for w in xml.findall("widget")}
    roster = widgets["main_menu/multiplayer_type_select/lobby/lobby_list"]
    bounds = []
    for item in roster.findall("child"):
        name = item.get("widget")
        if "/list_item_" in name:
            x, y = int(item.get("x")), int(item.get("y"))
            bounds.append((x, y, x + int(widgets[name].get("width")), y + int(widgets[name].get("height"))))
    assert len(bounds) == constant(header, "LOBBY_ROWS")
    entries = ", ".join("{%d,%d,%d,%d}" % row for row in bounds)
    code = [structure(header, "lobby_view"), f"static rectangle2d const rows[] = {{ {entries} }};",
            function(read("port/linux/game/menu_functions.c"), "lobby_refresh_players"),
            lobby[lobby.index("#define LOBBY_BLUE "):lobby.index("static rectangle2d lobby_box")]]
    code += [function(lobby, name) for name in ("lobby_box", "lobby_row_bounds", "lobby_cell",
                                               "lobby_ping", "lobby_row", "lobby_campaign_title", "lobby_map")]
    source = "\n".join(code)
    return build("lobby_layout", (("layout.h", mutated(source, *fault) if fault else source),))


@pytest.mark.parametrize("case", ["roster", "team", "campaign", "ffa", "order"])
def test_lobby_layout(case):
    status, output = run(layout(), case)
    assert status == 0, output


@pytest.mark.parametrize(("case", "fault"), [
    ("roster", ("height - 10", "height - 12")),
    ("order", ("(player->team_index != 0) != team", "(player->team_index == 0) != team")),
    ("team", ("title = 210;", "title = 190;")),
])
def test_lobby_layout_negative_control(case, fault):
    status, output = run(layout(fault), case)
    assert status == CHECK_FAILED, output
