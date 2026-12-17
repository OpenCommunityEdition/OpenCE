"""The text chat through a network co-op game's cinematics: in network co-op only a menu hides the chat (not a
cinematic, nor the HUD a level's scripts hide), the votes' keys still do nothing in a cinematic, a multiplayer or
local game hides it as before, the lines and the on-screen keyboard are drawn clear of the letterbox's bars, and
the one view a cinematic draws in split screen shows the line another local player types. Between a network game's
rounds (its carnage report, its lobby's menus) the chat shows over the screen: a menu over the carnage report hides
it, and in the lobby a menu's text field typing. network_chat.c, with network_coop.c's network_coop_active and
game_time.c's game_time_menu_scene."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run  # noqa: E402

CASES = ["coop-cinematic", "coop-hud-hidden", "coop-menu", "coop-playing", "multiplayer-cinematic",
         "local-cinematic", "split-screen-typing", "letterbox-bottom", "letterbox-top", "carnage-report", "lobby",
         "round"]
CHAT = ("chat_network_game", "chat_in_lobby", "chat_at_carnage_report", "chat_between_rounds", "chat_view_hidden",
        "chat_between_rounds_hidden", "chat_hidden", "chat_letterbox_height", "chat_edge_clear_of_letterbox",
        "chat_typing_view")

# a fault in the code, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    # the chat as it was: hidden in every cinematic
    "hidden-in-coop-cinematics": (("\tif (network_coop_active())\n\t\treturn ui_widgets_active();\n", ""),
                                  "chat_hidden", "coop-cinematic"),
    "shown-over-menus": (("return ui_widgets_active();\n\treturn", "return FALSE;\n\treturn"), "chat_hidden",
                         "coop-menu"),
    "coop-everywhere": (("if (network_coop_active())", "if (TRUE)"), "chat_hidden", "multiplayer-cinematic"),
    "votes-in-cinematics": (("ui_widgets_active() || cinematic_in_progress() ||", "ui_widgets_active() ||"),
                            "chat_view_hidden", "coop-cinematic"),
    "under-the-bottom-bar": (("return (short)MIN(edge, view_height - bar);", "return edge;"),
                             "chat_edge_clear_of_letterbox", "letterbox-bottom"),
    "under-the-top-bar": (("return (short)MAX(edge, bar);", "return edge;"), "chat_edge_clear_of_letterbox",
                          "letterbox-top"),
    "typed-line-only-in-own-view": (("return cinematic_in_progress() && local_player_index", "return FALSE && local_player_index"),
                                    "chat_typing_view", "split-screen-typing"),
    "bar-past-its-height": (("if (amount > 1.0f)", "if (amount > 2.0f)"), "chat_letterbox_height",
                            "letterbox-bottom"),
    # between rounds as in a round: the lobby's menus, or a cinematic's flag at the carnage report, hide it
    "lobby-as-a-round": (("if (chat_between_rounds())", "if (FALSE)"), "chat_hidden", "lobby"),
    "report-as-a-round": (("if (chat_between_rounds())", "if (chat_in_lobby())"), "chat_hidden", "carnage-report"),
    "text-field-ignored": (("return halo_menu_text_typing() != 0;", "return FALSE;"), "chat_between_rounds_hidden",
                           "lobby"),
    "menu-over-report-ignored": (("return ui_widgets_active();", "return FALSE;"), "chat_between_rounds_hidden",
                                 "carnage-report"),
    "round-in-the-lobby": (("(!game_in_progress() || game_time_menu_scene())", "TRUE"), "chat_in_lobby", "round"),
    "report-in-a-local-game": (("return chat_network_game() && game_in_progress()", "return game_in_progress()"),
                               "chat_at_carnage_report", "carnage-report"),
}


def scenario_types(source):
    """The scenario types (scenario_definitions.h), without the enum's tag constant."""
    names = re.findall(r"^\t(_scenario_type_\w+)", source, re.M)
    return "enum\n{\n" + "".join(f"\t{name} = {index},\n" for index, name in enumerate(names)) + "};\n"


def generated(fault=None, faulty_function=None):
    chat = read("port/linux/game/network_chat.c")
    coop = read("port/linux/game/network_coop.c")
    config = enum_with(read("source/game/game.h"), "_game_connection_network_server") + "\n"
    config += scenario_types(read("source/scenario/scenario_definitions.h"))
    config += f"enum {{ CHAT_TEXT_SIZE = {constant(chat, 'CHAT_TEXT_SIZE')} }};\n"
    config += re.search(r"^static struct\n\{[^{}]*\} chat_input;", chat, re.M).group(0) + "\n"
    text = function(read("source/game/game_time.c"), "game_time_menu_scene") + "\n"
    for source, names in ((coop, ("network_coop_active",)), (chat, CHAT)):
        for name in names:
            code = function(source, name)
            if fault and name == faulty_function:
                code = mutated(code, *fault)
            text += code + "\n"
    return (("config.inc", config), ("under_test.inc", text.replace("\r\n", "\n")))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("chat_coop_cinematic", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("chat_coop_cinematic", generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f"the code with a fault ({control}) passed '{case}': the test cannot see it"


def test_the_chat_and_its_lines_use_them():
    # the line's keys and the drawing ask chat_hidden, the votes' keys chat_view_hidden, and the drawing moves the
    # lines' edge clear of the letterbox
    chat = read("port/linux/game/network_chat.c")
    update = function(chat, "network_chat_update")
    draw = function(chat, "network_chat_draw") + function(chat, "chat_draw_lines")
    assert "chat_vote_input();" in update
    assert "chat_view_hidden() || chat_input.active" in function(chat, "chat_vote_input")
    assert "chat_speaker(TRUE) == NONE || !chat_shown() || chat_hidden()" in update
    assert "!chat_shown() || chat_hidden()" in draw
    assert "edge = chat_edge_clear_of_letterbox(edge, touch, view_height);" in draw
    assert "keyboard_window.y1 = chat_edge_clear_of_letterbox(window.y1, FALSE, view_height);" in draw
    assert "chat_keyboard_draw(font_index, &keyboard_window, line_height);" in draw
    assert "chat_input.active ? chat_typing_view(local_player_index) :" in draw
    # between rounds the HUD's drawing leaves the lines to the screen's, which asks chat_hidden too
    assert "chat_between_rounds() || !chat_shown() || chat_hidden()" in function(chat, "network_chat_draw")
    screen = function(chat, "network_chat_draw_screen")
    assert "!chat_between_rounds() || !chat_shown() || chat_hidden()" in screen
    assert "chat_draw_lines(" in screen
