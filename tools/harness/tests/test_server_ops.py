"""The real OP list, codes and chat words of server_commands.c, and that the votes, the chat and the director use them."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

CASES = ["parse", "find", "code-make", "code-hash", "login-line", "chat-words", "chat-not-words", "chat-long"]
FUNCTIONS = ("op_find", "op_find_name", "op_parse_line", "op_code_make", "op_code_hash", "op_login_line", "op_chat_line")

# a fault in server_commands.c, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    "any-length-hash": (("length != OP_CODE_HASH_SIZE - 1 || ", ""), "op_parse_line", "parse"),
    "no-tab-needed": ((" || (line[length] && line[length] != '\\t')", ""), "op_parse_line", "parse"),
    "empty-hash-matches": (("if (!code_hash || !code_hash[0])", "if (!code_hash)"), "op_find", "find"),
    "start-of-a-hash-matches": (("!strcmp(ops[index].code_hash, code_hash)",
                                 "!strncmp(ops[index].code_hash, code_hash, strlen(code_hash))"), "op_find", "find"),
    "empty-name-matches": (("name && name[0] && index < count", "name && index < count"), "op_find_name", "find"),
    "biased-letters": (("while (byte >= limit);", "while (0);"), "op_code_make", "code-make"),
    "short-code": (("index < OP_CODE_LENGTH;", "index < OP_CODE_LENGTH - 1;"), "op_code_make", "code-make"),
    "capitals-hashed-apart": (("(char)tolower((unsigned char)code[length])", "code[length]"), "op_code_hash", "code-hash"),
    "any-length-code": (("if (length != OP_CODE_LENGTH || (code[length] && code[length] != ' '))", "if (0)"),
                        "op_code_hash", "code-hash"),
    "more-after-the-code": (("\tif (code[index])\n", "\tif (0)\n"), "op_code_hash", "code-hash"),
    "login-word-needs-no-end": (("(text[3] && text[3] != ' ')", "0"), "op_login_line", "login-line"),
    "word-needs-no-end": (("(!text[length] || text[length] == ' ')", "1"), "op_chat_line", "chat-not-words"),
    "capitals-refused": (("tolower((unsigned char)text[length])", "text[length]"), "op_chat_line", "chat-words"),
    "next-ends-with-scores": (('"sv_map_next"', '"sv_end_game"'), "op_chat_line", "chat-words"),
}


def generated(fault=None, faulty_function=None):
    source = read("port/linux/game/server_commands.c")
    config = ""
    for name in ("OP_CODE_HASH_SIZE", "OP_CODE_LENGTH"):
        value = re.search(rf"\b{name} = ([^,]+),", source)
        assert value, f"{name} not found in server_commands.c"
        config += f"#define {name} ({value.group(1)})\n"
    letters = re.search(r'^#define OP_CODE_LETTERS ".*"$', source, re.M)
    assert letters, "OP_CODE_LETTERS not found in server_commands.c"
    config += letters.group(0) + "\n"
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


def test_an_op_is_one_who_said_the_code_since_joining():
    source = read("port/linux/game/server_commands.c")
    is_op = function(source, "server_ops_machine_op")
    assert "server_ops_login_current(machine_index)" in is_op, "anyone is an OP"
    assert "server_ops_login_player_here(machine_index)" in is_op, "an OP who left stays one"
    assert "op_find(server_ops.list, server_ops.count, server_ops.logins[machine_index].code_hash)" in is_op, \
        "an OP taken out of ops.txt stays one"
    here = function(source, "server_ops_login_player_here")
    assert "datum->identifier == (short)DATUM_INDEX_TO_IDENTIFIER(player)" in here, \
        "another player in the OP's place is the OP"
    assert "!datum->quit_out_of_game" in here and "distributed_player_machine(absolute_index) == machine_index" in here
    player = function(source, "server_commands_player_is_op")
    assert "server_ops.logins[machine_index].player == player" in player, \
        "every player of an OP's machine (split-screen) is the OP"
    current = function(source, "server_ops_login_current")
    assert "network_game_server_machine_address(machine_index)" in current, "another machine in the slot is an OP"
    assert "hardware_id" not in source[source.index("/* ---------- OPs"):source.index("static boolean command_map(")], \
        "a hardware id, which a machine tells, makes an OP"
    joined = function(read("port/linux/game/network_votekick.c"), "network_votekick_machine_joined")
    assert "server_commands_machine_joined(machine_index);" in joined, "a machine that joins is an OP before its code"
    login = function(source, "server_commands_op_login")
    assert login.index("OP_REFUSED_SECONDS") < login.index("op_code_hash(code, hash);"), "codes may be guessed at speed"
    logged = re.findall(r"server_log\((.*?)\);", login, re.S)
    assert logged, "a code said is not logged"
    for call in logged:
        arguments = call[call.rindex('"') + 1:]
        assert not re.search(r"\b(code|hash|text)\b", arguments), f"the code is logged: server_log({call})"


def test_the_op_list_is_written_whole_and_private_before_it_takes_the_old_ones_place():
    save = function(read("port/linux/game/server_commands.c"), "server_ops_save")
    assert "fopen(" not in save and "posix_server_write_file(" not in save, \
        "ops.txt is emptied before the list is written, or put in place readable by others"
    assert save.index("posix_server_remove(temporary);") < save.index("posix_server_write_private_file(temporary, text, size)") \
        < save.index("posix_server_rename(temporary, path)"), "the list is put in place before it is written, or kept private"
    written = save[save.index("posix_server_write_private_file("):]
    assert written.index("return FALSE;") < written.index("posix_server_rename("), "a list that failed is put in place"


def test_the_code_goes_to_the_admins_answer_alone():
    source = read("port/linux/game/server_commands.c")
    op = function(source, "command_op")
    assert op.index("server_commands.origin != _server_origin_web") < op.index("op_code_make("), \
        "a code is said to the server's own console, whose lines are logged"
    for call in re.findall(r"send_notice\((.*?)\);", op, re.S):
        assert "code" not in call, f"the code goes to the player's game, which logs notices: send_notice({call})"
    for call in re.findall(r"server_log\((.*?)\);", op, re.S):
        assert not re.search(r"\bcode\b", call[call.rindex('"') + 1:]), f"the code is logged: server_log({call})"
    assert "is an OP already" not in op, "an OP's code cannot be replaced"
    assert op.index("server_ops_save()") < op.index("server_ops_login(machine_index, player, op.code_hash);"), \
        "the new code is taken before it is saved"


def test_a_vote_against_an_op_is_refused_and_ended():
    source = read("port/linux/game/network_votekick.c")
    request = function(source, "votekick_host_request")
    assert request.index("if (server_commands_machine_is_op(target_machine))") < \
        request.index("csmemset(&votekick, 0, sizeof(votekick));"), "a vote starts before the OP check"
    tick = function(source, "network_votekick_host_tick")
    assert tick.index("votekick_target_is_op()") < tick.index("votekick_pass(TRUE)"), "a vote runs on against an OP"
    passed = function(source, "votekick_pass")
    assert passed.index("votekick_target_is_op()") < passed.index("network_game_server_kick_machine("), \
        "the deciding vote kicks an OP made since the last tick"
    assert "server_commands_machine_is_op(votekick.target_machine)" in function(source, "votekick_target_is_op")
    assert "server_commands_" not in function(source, "network_votekick_kept_out"), \
        "an OP's hardware id, which any machine could tell, gets past a vote's keeping out"


def test_the_chat_commands_are_a_moderators_and_wait_for_a_frame():
    source = read("port/linux/game/server_commands.c")
    chat = function(source, "server_commands_op_chat")
    assert "server_commands_player_is_op(player)" in chat, "anyone's chat line, or an OP's machine's, is a command"
    update = function(source, "server_commands_op_update")
    assert "server_commands_machine_is_op(" not in update, "a command runs for an OP's machine, not the OP"
    assert "server_commands_run(" not in chat, "a command runs while the machines' messages are being read"
    assert "_server_role_moderator" in function(source, "server_commands_op_update")
    assert "server_commands_op_update();" in read("port/linux/game/server_director.c"), "the commands never run"
    hears = function(read("port/linux/game/network_chat.c"), "network_chat_handle_up")
    assert hears.index("distributed_machine_has_player(") < hears.index("server_commands_op_login("), \
        "a code is heard before its machine's player is checked"
    assert hears.index("server_commands_op_login(") < hears.index("server_commands_op_chat("), "!op is taken for chat"
    assert hears.index("server_commands_op_chat(") < hears.index("chat_host_send("), "a command is said"


def test_an_ops_line_is_their_own_and_a_false_tag_is_refused():
    source = read("port/linux/game/network_chat.c")
    send = function(source, "chat_host_send")
    assert "server_commands_player_is_op(DATUM_INDEX_NEW(player_index, sender->identifier))" in send and \
        "chat_op_line(" in send, "an OP's line has no tag, or every line of their machine has it"
    assert "_chat_line_notice_bit" not in send, "an OP's line is a notice: no sender, no mute, no channel"
    assert "chat_message_new(&message, player_index, flags, said);" in send, "an OP's line is not theirs"
    hears = function(source, "network_chat_handle_up")
    assert "chat_name_claims_op(name)" in hears and "chat_text_claims_op(text)" in hears, "anyone may claim [OP]"
    refused = hears.index("!server_commands_player_is_op(DATUM_INDEX_NEW(line.player_index, sender->identifier))")
    assert refused < hears.index("chat_name_claims_op(") < hears.index("chat_host_send(")
    assert refused < hears.index("chat_text_claims_op(") < hears.index("chat_host_send(")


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
