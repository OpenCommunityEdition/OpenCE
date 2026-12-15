"""Host notices at roster changes, using the real add, load and removal paths."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, read, run, structure


def generated():
    server = read("source/networking/network_server_manager.c")
    game = read("source/networking/network_game_manager.c")
    chat = read("port/linux/game/network_chat.c")
    functions = [
        (chat, "chat_text_clean"), (chat, "chat_message_new"),
        (chat, "network_chat_player_notice"), (chat, "network_chat_handle_down"),
        (chat, "network_chat_host_notice"),
        (game, "network_player_is_valid"), (game, "network_game_player_is_valid"),
        (game, "network_game_invalidate_player"),
        (server, "network_game_server_client_machine_is_loaded"),
        (server, "network_game_server_player_name_text"), (server, "network_game_server_player_presence"),
        (server, "network_game_server_add_player_to_game"), (game, "network_game_remove_player"),
        (game, "network_game_remove_machine"), (server, "network_game_server_late_joiner_loaded"),
        (server, "network_game_server_all_machines_have_loaded"),
        (chat, "network_chat_shows_player_leave"),
        (read("source/networking/network_client_manager.c"), "network_game_client_advertised_game_dedicated"),
        (read("source/networking/network_client_manager.c"), "network_game_client_joined_dedicated"),
        (read("source/networking/network_client_manager.c"), "network_game_client_initiate_join_game"),
    ]
    if "static short chat_utf8_character(" in chat:
        functions[:0] = [(chat, "chat_utf8_character"), (chat, "chat_text_character_allowed")]
    packet = "\n".join([structure(chat, "distributed_chat_line"), structure(chat, "chat_message"),
                        enum_with(chat, "_chat_line_notice_bit,")])
    return (("packet.inc", packet), ("under_test.inc", "\n".join(function(source, name) for source, name in functions)))


@pytest.mark.parametrize("case", ["late-join", "extra-player", "cancelled-load", "disconnect", "map-change",
                                  "hud-quit", "hidden-notices", "link-retry"])
def test_player_presence(case):
    status, output = run(build("player_presence", generated()), case)
    assert status == 0, output
