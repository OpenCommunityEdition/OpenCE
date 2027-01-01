"""Split screen's controllers, players and profiles stay together: a gamepad that goes or comes moves nobody else's
(xinput_sdl.c), and a profile's controls go to its own player's controller, whichever hosts (player_ui.c)."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ["dropout", "dropout-of-two", "receiver", "two-back-in-turn", "listed-first", "replacement",
         "keyboard-alone", "lone-gamepad", "player-2-quits", "spare-asleep", "quitter-turns-off",
         "cancel-adding", "keyboard-leave", "second-turned-on", "one-player", "profiles", "campaign", "whole-evening"]

# a fault in the code and the case that must catch it
NEGATIVE_CONTROLS = {
    "held-after-cancel": ("ports.inc", "gamepad_ports[port].waiting && !pc_menu_controller_joined((short)port)",
                          "FALSE", "cancel-adding"),
    "held-for-campaign": ("ports.inc", "!global_network_game_client_get() &&", "", "keyboard-leave"),
    "port-not-kept": ("ports.inc", "gamepad_ports[port].waiting = pc_menu_controller_joined((short)port);", "",
                      "two-back-in-turn"),
    "port-kept-for-nobody": ("ports.inc", "waiting = pc_menu_controller_joined((short)port);", "waiting = TRUE;",
                             "spare-asleep"),
    "closes-up-in-split-screen": ("ports.inc", "if (!split_players)\n\t\tgamepad_ports_close_up();",
                                  "if (TRUE)\n\t\tgamepad_ports_close_up();", "dropout"),
    "last-of-several-moved": ("ports.inc", "if (count == 1 && !several_gamepads)", "if (count == 1)",
                              "quitter-turns-off"),
    "surest-match-not-first": ("ports.inc", "match = _gamepad_match_serial;", "match = _gamepad_match_none;",
                               "receiver"),
    "spare-takes-a-place": ("ports.inc", "id > gamepad_ports[port].newest &&", "", "replacement"),
    "moved-while-held": ("ports.inc", "if (!gamepad_idle(SDL_GetGamepadFromID(gamepad_ports[from].id)))",
                         "if (0)", "lone-gamepad"),
    "player-2-moved": ("ports.inc", "!pc_menu_controller_joined(1) && ", "", "lone-gamepad"),
    "moved-once-player-2-quits": ("ports.inc", "if (lone_gamepad_split && count > 1)",
                                  "if (lone_gamepad_split && count > 1 && !pc_menu_controller_joined(1))",
                                  "player-2-quits"),
    "campaign-controller-in-network-game": ("profiles.inc", "network_game_is_active()\n\t\t? NONE", "FALSE\n\t\t? NONE",
                                            "profiles"),
    "campaign-controller-forgotten": ("profiles.inc", "network_game_is_active()\n\t\t? NONE", "TRUE\n\t\t? NONE",
                                      "campaign"),
    "player-1-vibration": ("rumble.inc", "network_game_is_active()", "FALSE", "profiles"),
}


def generated(fault=None):
    xinput = read("port/linux/src/xinput_sdl.c")
    ports = xinput[xinput.index("/* what is known of a gamepad once it has gone"):xinput.index("static SHORT stick(")]
    ports = re.search(r"static int keyboard_alone_port;", xinput).group(0) + "\n" + ports + \
        function(xinput, "connected_gamepads") + "\n#define pad_on(port) port_gamepad(port)\n"
    profile = read("source/saved games/player_profile.h")
    config = "\n".join([
        enum_with(read("source/input/input.h"), "_gamepad_analog_button_a"),
        enum_with(profile, "NUMBER_OF_LOOK_SENSITIVITY_SETTINGS"),
        enum_with(profile, "_button_preset_standard"),
        enum_with(profile, "_joystick_preset_standard"),
        structure(profile, "player_profile_controller_settings"),
        structure(read("source/input/input_abstraction.h"), "game_input_preferences"),
    ]) + "\n"
    player_ui = read("source/interface/player_ui.c")
    menus = read("port/linux/game/menu_functions.c")
    ports = enum_with(menus, "_join4_away,") + "\n" + function(menus, "pc_menu_controller_joined") + "\n" + ports
    ports += function(menus, "lobby_join_reset") + "\n" + function(menus, "join4_back") + "\n"
    # (the name check's message to the player is the menus')
    join = function(read("source/interface/ui_widget_event_handler_functions.c"), "ui_widget_port_multiplayer_player")
    join = re.sub(r"\tif \(!player_name_valid.*?\n\t\}\n", "", join, flags=re.S)
    profiles = "\n".join([function(player_ui, name) for name in (
        "player_ui_get_active_player_profile_index", "player_ui_get_single_player_local_player_from_controller",
        "player_ui_set_single_player_local_player_controller", "player_ui_rumble_disabled",
        "set_local_player_controls_from_player_profile", "player_ui_set_active_player_profile")] + [
        function(menus, "campaign_profile"), join, function(menus, "multiplayer_player")]) + "\n"
    code = {"config.inc": config, "ports.inc": ports, "profiles.inc": profiles,
            "rumble.inc": function(read("source/game/player_rumble.c"), "rumble_update") + "\n"}
    if fault:
        name, before, after, _ = NEGATIVE_CONTROLS[fault]
        code[name] = mutated(code[name], before, after)
    return tuple(code.items())


@pytest.mark.parametrize("case", CASES)
def test_split_screen_controllers(case):
    status, output = run(build("split_screen_controllers", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("fault", NEGATIVE_CONTROLS)
def test_fault_detected(fault):
    status, output = run(build("split_screen_controllers", generated(fault)), NEGATIVE_CONTROLS[fault][3])
    assert status == CHECK_FAILED, output
