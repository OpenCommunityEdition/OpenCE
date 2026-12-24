"""The lobby draws each name, highlight and badge in the row the menu can click."""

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
    assert len(bounds) == 2 * constant(header, "LOBBY_ROWS")
    entries = ", ".join("{%d,%d,%d,%d}" % row for row in bounds)
    preview = read("port/linux/game/network_preview.h")
    code = [f"#define PREVIEW_ROWS {constant(preview, 'PREVIEW_ROWS')}", structure(preview, "network_preview"),
            structure(header, "lobby_summary"), structure(header, "lobby_view"),
            function(read("port/linux/game/menu_functions.c"), "lobby_page_counts"),
            f"static rectangle2d const rows[] = {{ {entries} }};",
            function(read("port/linux/game/menu_functions.c"), "lobby_refresh_players"),
            lobby[lobby.index("#define LOBBY_BLUE "):lobby.index("static rectangle2d lobby_box")]]
    code += [function(lobby, name) for name in ("lobby_box", "lobby_row_bounds", "lobby_cell",
                                               "lobby_ping", "lobby_row", "lobby_setting", "lobby_campaign_title",
                                               "lobby_map", "lobby_start_status")]
    source = "\n".join(code)
    return build("lobby_layout", (("layout.h", mutated(source, *fault) if fault else source),
                                  ("pages.h", structure(header, "lobby_pages"))))


@pytest.mark.parametrize("case", ["roster", "team", "campaign", "ffa", "order", "status",
                                  "preview", "summary", "page"])
def test_lobby_layout(case):
    status, output = run(layout(), case)
    assert status == 0, output


@pytest.mark.parametrize(("case", "fault"), [
    ("roster", ("short right, x = 10;", "short right, x = 22;")),
    ("order", ("(player->team_index != 0) != team", "(player->team_index == 0) != team")),
    ("team", ("402, 85, 618, 261", "440, 96, 580, 210")),
    ("status", ("view->seconds > 0", "view->seconds > 10")),
    ("page", ("preview->game.players[index]", "preview->game.players[row]")),
    ("summary", ("title = 229;", "title = 145;")),
])
def test_lobby_layout_negative_control(case, fault):
    status, output = run(layout(fault), case)
    assert status == CHECK_FAILED, output


def test_ballot_widgets():
    xml = ET.fromstring(read("port/assets/menus/ce/main_menu.multiplayer_type_select.lobby.xml"))
    widgets = {widget.get("name").split("/")[-1]: widget for widget in xml.findall("widget")}
    assert widgets["map_vote_screen"].find("on[@event='deleted']").get("run") == "port map vote dispose"
    for screen in ("preview_screen", "lobby_screen"):
        assert widgets[screen].find("on[@event='deleted']").get("run") == "port lobby dispose"
    children = widgets["map_vote_list"].findall("child")
    choices = [f"list_item_{i}" for i in range(8)]
    assert [item.get("widget").split("/")[-1] for item in children] == choices + ["map_vote_button_lobby"]
    for name in choices:
        assert widgets[name].find("on[@event='a']").get("run") == "port map vote choose"


def test_preview_button_order():
    xml = ET.fromstring(read("port/assets/menus/ce/main_menu.multiplayer_type_select.lobby.xml"))
    widgets = {widget.get("name").split("/")[-1]: widget for widget in xml.findall("widget")}
    buttons = widgets["preview_button_bar"].findall("child")
    assert [(item.get("widget").split("/")[-1], int(item.get("x"))) for item in buttons] == [
        ("preview_button_add", 250), ("preview_button_join", 380), ("preview_button_back", 510)]


def test_lobby_client_controls():
    xml = ET.fromstring(read("port/assets/menus/ce/main_menu.multiplayer_type_select.lobby.xml"))
    widgets = {widget.get("name").split("/")[-1]: widget for widget in xml.findall("widget")}
    for name in ("lobby_button_add", "lobby_button_setup", "lobby_button_start", "lobby_button_leave",
                 "map_vote_button_lobby"):
        button = widgets[name]
        assert (button.get("width"), button.get("height")) == ("128", "24")
        assert "nifty_fx" in button.get("flags", "").split()
    names = ["lobby_button_add", "lobby_button_start", "lobby_button_leave"]
    bar = widgets["lobby_client_bar"]
    children = bar.findall("child")
    assert [item.get("widget").split("/")[-1] for item in children] == names
    assert [int(item.get("x")) for item in children] == [0, 134, 268]
    start = widgets["lobby_button_start"]
    host_start = widgets["lobby_button_host_start"]
    assert host_start.get("text") == "START GAME" and start.get("text") == "START NOW"
    for event in ("a", "start"):
        for button in (start, host_start):
            assert button.find(f"on[@event='{event}']").get("run") == "net game speed start"
