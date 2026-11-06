"""The real OP list and chat words of server_commands.c, and that the votes, the chat and the director use them."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run  # noqa: E402

CASES = ["parse", "find", "chat-words", "chat-not-words", "chat-long"]
FUNCTIONS = ("op_find", "op_parse_line", "op_chat_line")

# a fault in server_commands.c, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    "any-length-id": (("length != OP_HARDWARE_ID_SIZE - 1 || ", ""), "op_parse_line", "parse"),
    "no-tab-needed": ((" || (line[length] && line[length] != '\\t')", ""), "op_parse_line", "parse"),
    "empty-id-matches": (("if (!hardware_id || !hardware_id[0])", "if (!hardware_id)"), "op_find", "find"),
    "start-of-an-id-matches": (("!strcmp(ops[index].hardware_id, hardware_id)",
                                "!strncmp(ops[index].hardware_id, hardware_id, strlen(hardware_id))"), "op_find", "find"),
    "word-needs-no-end": (("(!text[length] || text[length] == ' ')", "1"), "op_chat_line", "chat-not-words"),
    "capitals-refused": (("tolower((unsigned char)text[length])", "text[length]"), "op_chat_line", "chat-words"),
    "next-ends-with-scores": (('"sv_map_next"', '"sv_end_game"'), "op_chat_line", "chat-words"),
}


def generated(fault=None, faulty_function=None):
    source = read("port/linux/game/server_commands.c")
    config = f"#define P2P_HARDWARE_ID_BYTES {constant(read('port/linux/src/p2p.h'), 'P2P_HARDWARE_ID_BYTES')}\n"
    size = re.search(r"\bOP_HARDWARE_ID_SIZE = ([^,]+),", source)
    assert size, "OP_HARDWARE_ID_SIZE not found in server_commands.c"
    config += f"#define OP_HARDWARE_ID_SIZE ({size.group(1)})\n"
    match = re.search(r"^struct server_op\n\{.*?^\};\n", source, re.M | re.S)
    assert match, "struct server_op not found in server_commands.c"
    config += match.group(0)
    text = ""
    for name in FUNCTIONS:
        code = function(source, name)
        if fault and name == faulty_function:
            code = mutated(code, *fault)
        text += code + "\n"
    return (("config.inc", config), ("under_test.inc", text))


def test_a_vote_against_an_op_is_refused_and_ended():
    source = read("port/linux/game/network_votekick.c")
    request = function(source, "votekick_host_request")
    assert request.index("if (server_commands_machine_is_op(target_machine))") < \
        request.index("csmemset(&votekick, 0, sizeof(votekick));"), "a vote starts before the OP check"
    tick = function(source, "network_votekick_host_tick")
    assert tick.index("server_commands_hardware_id_is_op(votekick.target_hardware_id)") < \
        tick.index("votekick_pass(TRUE)"), "an OP who leaves is kept out before the check"
    kept_out = function(source, "network_votekick_kept_out")
    assert kept_out.index("server_commands_hardware_id_is_op(hardware_id)") < kept_out.index("votekick.active"), \
        "an OP is kept out"


def test_the_chat_commands_are_a_moderators_and_wait_for_a_frame():
    source = read("port/linux/game/server_commands.c")
    chat = function(source, "server_commands_op_chat")
    assert "server_commands_machine_is_op(machine_index)" in chat, "anyone's chat line is a command"
    assert "server_commands_run(" not in chat, "a command runs while the machines' messages are being read"
    assert "_server_role_moderator" in function(source, "server_commands_op_update")
    assert "server_commands_op_update();" in read("port/linux/game/server_director.c"), "the commands never run"
    hears = function(read("port/linux/game/network_chat.c"), "network_chat_handle_up")
    assert hears.index("distributed_machine_has_player(") < hears.index("server_commands_op_chat("), \
        "a command is heard before its machine's player is checked"
    assert hears.index("server_commands_op_chat(") < hears.index("chat_host_send("), "a command is said"


def test_an_ops_line_is_the_hosts_notice_and_a_false_tag_is_refused():
    source = read("port/linux/game/network_chat.c")
    send = function(source, "chat_host_send")
    assert "server_commands_machine_is_op(" in send and "_chat_line_notice_bit" in send, "an OP's line is no notice"
    hears = function(source, "network_chat_handle_up")
    assert "chat_name_claims_op(name) && !server_commands_machine_is_op(machine_index)" in hears, "anyone may claim [OP]"
    assert hears.index("chat_name_claims_op(") < hears.index("chat_host_send("), "a false tag is said"


def test_ops_file_is_kept_with_the_logs():
    assert '"ops.txt"' in read("port/linux/src/xbox_files.c"), "ops.txt is written to a read-only data root"


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("server_ops", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("server_ops", generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f"server_commands.c with a fault ({control}) passed '{case}': the test cannot see it"
