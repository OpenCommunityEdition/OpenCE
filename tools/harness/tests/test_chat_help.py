"""The real "!help" of network_chat.c: the chat's commands a player is told of (an OP's to an OP alone, "!op" to no
one), and that the host answers it, from a client in a round or in the lobby and from its own player."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402

CASES = ["player", "op", "player-hosted", "settings-off", "fits"]

# a fault in chat_help_lines and the case that must catch it
NEGATIVE_CONTROLS = {
    "op-commands-to-everyone": (("if (halo_server_mode() && op)", "if (halo_server_mode())"), "player"),
    "op-commands-off-a-server": (("if (halo_server_mode() && op)", "if (op)"), "player-hosted"),
    "switch-off-a-server": (('if (halo_server_mode() && config_boolean("server.team_switch"))',
                             'if (config_boolean("server.team_switch"))'), "player-hosted"),
    "switch-turned-off-told": (('if (halo_server_mode() && config_boolean("server.team_switch"))',
                                "if (halo_server_mode())"), "settings-off"),
    "mute-to-clients": (("if (host_player)", "if (TRUE)"), "player"),
    "end-game-vote-off-told": (('if (config_boolean("network.vote_end_game"))\n\t\tlines[count++] = "!endgame',
                                'if (TRUE)\n\t\tlines[count++] = "!endgame'), "settings-off"),
    "votes-off-told": (('if (config_boolean("network.votekick") || config_boolean("network.vote_end_game"))',
                        "if (TRUE)"), "settings-off"),
    "empty-answer": (("if (!count)", "if (0)"), "settings-off"),
}


def generated(fault=None):
    source = read("port/linux/game/network_chat.c")
    config = "".join(f"#define {name} {constant(source, name)}\n" for name in ("CHAT_TEXT_SIZE", "CHAT_HELP_LINES"))
    code = function(source, "chat_help_lines")
    if fault:
        code = mutated(code, *fault)
    return (("config.inc", config), ("under_test.inc", code + "\n"))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("chat_help", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("chat_help", generated(fault)), case)
    assert status == CHECK_FAILED, f"network_chat.c with a fault ({control}) passed '{case}': the test cannot see it"


@pytest.mark.parametrize("handler", ["network_chat_handle_up", "chat_lobby_handle_up"])
def test_the_host_answers_a_clients_help_muted_or_not(handler):
    code = function(read("port/linux/game/network_chat.c"), handler)
    assert 'chat_command_word(text, "!help")' in code, f"{handler} does not answer !help"
    help_at = code.index('chat_command_word(text, "!help")')
    assert help_at < code.index("chat_mute_find("), f"{handler}: a muted player is not answered"
    assert "chat_host_help(machine_index, server_commands_player_is_op(machine_index," in " ".join(code.split()), \
        f"{handler}: the answer is not the asking machine's alone, by whether that player is an OP"


def test_the_host_answers_its_own_help_here():
    code = function(read("port/linux/game/network_chat.c"), "chat_send")
    assert 'if (chat_host() && chat_command_word(text, "!help"))' in code
    assert "chat_host_help(NONE, FALSE);" in code
    answer = function(read("port/linux/game/network_chat.c"), "chat_host_help")
    assert "chat_add_notice(lines[index]);" in answer and "chat_host_notice(machine_index, lines[index]);" in answer
