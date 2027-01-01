"""The text chat in a network game's lobby: its kinds of message are taken only in the lobby, one entry of their size,
a line up from a client's machine and the rest down from the host, over the sender's stream; the host sends a line on
only from a player of the network game's list on the machine that sent it, to the machines that hear it (in a game
with teams, a team's line to those with a player of the team); a client shows the host's lines and takes its settings;
a dedicated server answers "!switch" there with a notice. network_chat.c, with network_distributed.h's kinds."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ["stream", "hears", "hears-team", "up", "switch", "help", "down", "config"]
CHAT = ("chat_lower", "chat_command_word", "chat_names_equal", "chat_team_switch_command",
        "chat_hears", "chat_channel_from_flags", "chat_lobby_player", "chat_lobby_machine_hears", "chat_lobby_handle_up",
        "chat_lobby_handle_down", "chat_lobby_handle_config", "network_chat_handles_lobby_message",
        "network_chat_handle_lobby_message", "network_chat_is_client_line", "chat_host_machine",
        "network_chat_lobby_host_machine")

# a fault in the code, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    "no-lobby-stream": (("_distributed_message_lobby_chat_up :", "_distributed_message_chat_up :"),
                        "network_chat_is_client_line", "stream"),
    "no-report-stream": ((": _distributed_message_chat_up);", ": _distributed_message_lobby_chat_up);"),
                         "network_chat_is_client_line", "stream"),
    "any-machines-player": (("|| sender->machine_index != machine_index ||", "||"), "chat_lobby_handle_up", "up"),
    "up-off-the-stream": (("|| !from_stream)\n\t\treturn;\n\tcsmemcpy(&line, entries, sizeof(line));\n\tif ((sender",
                           ")\n\t\treturn;\n\tcsmemcpy(&line, entries, sizeof(line));\n\tif ((sender"),
                          "chat_lobby_handle_up", "up"),
    "taken-in-a-round": (("if (!chat_in_lobby() || header.count != 1)", "if (header.count != 1)"),
                         "network_chat_handle_lobby_message", "up"),
    "any-size-up": (("if (machine_index != NONE && length == (long)sizeof(struct distributed_chat_line))\n"
                     "\t\t\tchat_lobby_handle_up", "if (machine_index != NONE)\n\t\t\tchat_lobby_handle_up"),
                    "network_chat_handle_lobby_message", "up"),
    "down-from-a-client": (("if (machine_index == NONE && length == (long)sizeof(struct distributed_chat_line))\n"
                            "\t\t\tchat_lobby_handle_down",
                            "if (length == (long)sizeof(struct distributed_chat_line))\n\t\t\tchat_lobby_handle_down"),
                           "network_chat_handle_lobby_message", "down"),
    "down-off-the-stream": (("|| !from_stream)", ")"), "chat_lobby_handle_down", "down"),
    "config-off-the-stream": (("|| !from_stream)", ")"), "chat_lobby_handle_config", "config"),
    "team-line-to-everyone": (("chat_hears(channel, has_teams,", "chat_hears(_chat_channel_everyone, has_teams,"),
                              "chat_lobby_machine_hears", "hears-team"),
    "not-back-to-the-sender": (("if (sender->machine_index == machine_index)\n\t\treturn TRUE;", ""),
                               "chat_lobby_machine_hears", "hears"),
    "switch-sent-on": (("if (halo_server_mode() && chat_team_switch_command(text))", "if (FALSE)"),
                       "chat_lobby_handle_up", "switch"),
    "help-with-words": (('chat_names_equal(text, "!help")', 'chat_command_word(text, "!help")'),
                        "chat_lobby_handle_up", "help"),
    "help-sent-on": (('if (chat_names_equal(text, "!help"))', "if (FALSE)"), "chat_lobby_handle_up", "help"),
}


def generated(fault=None, faulty_function=None):
    chat = read("port/linux/game/network_chat.c")
    distributed = read("port/linux/game/network_distributed.h")
    limits = read("port/linux/include/halo_port_limits.h")
    config = enum_with(read("source/game/game.h"), "_game_connection_network_server") + "\n"
    config += enum_with(read("port/linux/game/network_chat.h"), "_chat_channel_everyone,") + "\n"
    config += enum_with(chat, "_chat_line_team_bit,") + "\n"
    config += enum_with(chat, "_chat_config_allowed_bit,") + "\n"
    config += enum_with(chat, "_chat_filter_off,") + "\n"
    config += enum_with(distributed, "_distributed_message_lobby_chat_up") + "\n"
    for name in ("HALO_PORT_MAXIMUM_NETWORK_PLAYERS", "HALO_PORT_MAXIMUM_NETWORK_MACHINES"):
        config += f"#define {name} {constant(limits, name)}\n"
    config += "#define MAXIMUM_CHAT_MACHINES HALO_PORT_MAXIMUM_NETWORK_MACHINES\n"
    for name in ("CHAT_TEXT_SIZE", "CHAT_NAME_SIZE"):
        config += f"#define {name} {constant(chat, name)}\n"
    config += "typedef word message_header;\n"
    config += structure(distributed, "distributed_message_header") + "\n"
    server = read("source/networking/network_server_message_handler.c")
    config += enum_with(server, "_network_game_server_state_pregame = 0") + "\n"
    config += structure(chat, "distributed_chat_line") + "\n"
    config += structure(chat, "chat_message") + "\n"
    config += structure(chat, "distributed_chat_config") + "\n"
    config += re.search(r"^static struct\n\{[^{}]*\} chat_config;", chat, re.M).group(0) + "\n"
    text = ""
    for name in CHAT:
        code = function(chat, name)
        if fault and name == faulty_function:
            code = mutated(code, *fault)
        text += code + "\n"
    text += function(read("port/linux/game/network_lobby.c"), "network_lobby_handles_message") + "\n"
    text += function(server, "network_game_server_handle_distributed_stream") + "\n"
    return (("config.inc", config), ("under_test.inc", text.replace("\r\n", "\n")))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("chat_lobby", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("chat_lobby", generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f"the code with a fault ({control}) passed '{case}': the test cannot see it"


def test_the_netcode_and_the_screen_use_them():
    # the lobby's kinds are dispatched before the general path drops every message between games, and the HUD's
    # drawing and render.c leave the lines between rounds to the screen's
    distributed = function(read("port/linux/game/network_distributed.c"), "network_distributed_handle_message")
    assert distributed.index("network_chat_handles_lobby_message(message, size)") < \
        distributed.index("if (size < sizeof(header) || !game_in_progress())")
    server = function(read("source/networking/network_server_message_handler.c"), "network_game_server_handle_client_message")
    assert "network_game_server_handle_distributed_stream(" in server.split("case _message_type_data:")[1].split(
        "case _message_type_error:")[0]
    render = read("source/render/render.c")
    assert function(render, "render_nonplayer_frame").count("network_chat_draw_screen();") == 1
    assert function(render, "render_frame_pregame").count("network_chat_draw_screen();") == 1
    # Lobby chat followed vehicle riding. Later messages can be unrelated to the lobby.
    kinds = {name: int(value) for name, value in
             re.findall(r"(_distributed_message_\w+) = (\d+)", read("port/linux/game/network_distributed.h"))}
    lobby = [kinds[name] for name in ("_distributed_message_lobby_chat_up", "_distributed_message_lobby_chat_down",
                                      "_distributed_message_lobby_chat_config")]
    assert lobby == [108, 109, 110]
    assert kinds["_distributed_message_vehicle_riding_map"] == min(lobby) - 1
    assert len(set(kinds.values())) == len(kinds)
