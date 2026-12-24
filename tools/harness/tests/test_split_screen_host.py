"""The PC menu can host locally with no network interfaces, alongside LAN and Internet."""

import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, constant, enum_with, function, read, run, structure  # noqa: E402


def generated():
    menus = read("port/linux/game/menu_functions.c")
    events = read("source/interface/ui_widget_event_handler_functions.c")
    globals_c = read("source/networking/network_game_globals.c")
    engine = read("source/game/game_engine.c")
    code = "\n".join((
        structure(engine, "game_engine_stage"),
        "static struct game_engine_stage global_stage;",
        function(engine, "game_engine_playlist_next"),
        function(engine, "game_engine_playlist_initialize"),
        function(globals_c, "network_game_accept_remote_connections"),
        function(globals_c, "network_game_is_splitscreen_local"),
        function(events, "network_game_cancel"),
        function(events, "multiplayer_type_menu_initialize"),
        function(events, "split_screen_game_initialize"),
        function(events, "network_game_start_new_server"),
        function(events, "ui_widget_port_host"),
        function(menus, "map_list_back"),
        function(menus, "multiplayer_mode_set"),
        function(menus, "multiplayer_host"),
        function(read("source/networking/network_client_manager.c"), "check_networking_and_generate_error"),
    ))
    modes = enum_with(menus, "_multiplayer_mode_host_lan")
    maximum = constant(read("source/game/players.h"), "MAXIMUM_LOCAL_PLAYERS")
    return (("modes.inc", f"{modes}\n#define MAXIMUM_LOCAL_PLAYERS {maximum}\n"), ("under_test.inc", code))


@pytest.fixture
def widgets():
    folder = "port/assets/menus/ce/main_menu.multiplayer_type_select"
    return {w.get("name"): w for suffix in (".xml", ".coop.xml")
            for w in ET.fromstring(read(folder + suffix)).findall("widget")}


def test_selection_bounds(widgets):
    base = "main_menu/multiplayer_type_select/"
    menu = widgets[base + "multiplayer_type_select_list"]
    panel = widgets[menu.get("description")]
    # A highlight joins the panel along its straight edge, above the rounded corner.
    bottom = int(panel.get("top")) + int(panel.get("height")) - 8
    rows = {}
    previous = int(panel.get("top"))
    for child in menu.findall("child"):
        name = child.get("widget")
        item = widgets[name]
        if name.endswith("_button_bar"):
            continue
        top = int(child.get("y"))
        if item.find("on[@event='a']") is not None:
            assert item.find("on[@event='left_mouse']") is not None
        assert previous <= top
        previous = top + int(item.get("height"))
        assert previous <= bottom
        rows[name] = (top, previous)
    screen = widgets[base + "multiplayer_type_select_screen"]
    line = int(screen.find("child[@widget='main_menu/blueline']").get("y"))
    assert rows[base + "multiplayer_type_coop_item"][1] < line < rows[base + "multiplayer_type_gametypes_item"][0]


@pytest.mark.parametrize("mode", ["split", "lan", "internet"])
def test_host(widgets, mode):
    base = "main_menu/multiplayer_type_select/"
    menu = widgets[base + "multiplayer_type_select_list"]
    name = "multiplayer_type_create_" + mode + "_item"
    assert base + name in [row.get("widget") for row in menu.findall("child")]
    item = widgets[base + name]
    assert item.find("on[@event='a']").get("run") == "join controller to mp game"
    assert item.find("on[@event='a'][@open]").get("open") == base + "connected/connected_map_select_wrapper"
    status, output = run(build("split_screen_host", generated()), mode)
    assert status == 0, output
