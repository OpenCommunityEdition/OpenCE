"""The rules of network_chat.c's text chat: a line's text (another machine's is untrusted), the lines the host takes
from a machine, who hears a team's line and a vehicle's, how long a line shows, and the host's /mute: what it reads from a typed line, the player a name means, and how long a
mute lasts."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ["text-printable", "text-control-characters", "text-pipe", "text-bounds", "text-empty", "append",
         "text-utf8", "ascii-fallback", "op-utf8", "text-utf8-bounds", "text-utf8-filter", "rate-burst",
         "rate-refill", "rate-wrap", "quick-chat", "hears", "hears-vehicle", "flags", "alpha", "command-mute", "command-unmute",
         "command-not", "command-usage", "name-match", "name-bounds", "mute-time", "mute-wrap", "mute-again",
         "mute-full", "link-found", "link-written-out", "link-spaced", "link-word-domains", "link-not", "join-settings", "refused", "filter", "keyboard-character",
         "keyboard-move", "keyboard-tap", "op-line", "op-line-long", "op-text-claim", "op-name-claim"]
FUNCTIONS = ("chat_utf8_character", "chat_ascii_line", "chat_text_character_allowed", "chat_text_clean", "chat_text_append",
             "chat_rate_take", "chat_quick_send", "chat_hears", "chat_channel_from_flags",
             "chat_channel_flags", "chat_line_alpha", "chat_lower", "chat_command_word", "chat_command_parse",
             "chat_name_match", "chat_names_equal", "chat_mute_minutes_left", "chat_mute_find", "chat_mute_set", "chat_minutes_plural",
             "chat_alphanumeric", "chat_link_domain", "chat_text_has_link", "chat_refused", "chat_config_flags", "network_chat_handle_config",
             "chat_filter_mode", "chat_filter_level", "chat_filter_star",
             "chat_keyboard_character",
             "chat_keyboard_move", "chat_keyboard_key_at", "chat_name_claims_op", "chat_text_claims_op", "chat_op_line")

# a fault in network_chat.c, the function it is in, and the case that must catch it
NEGATIVE_CONTROLS = {
    "op-tag-dropped": (('"[OP] "', '""'), "chat_op_line", "op-line"),
    "op-long-line-overruns": (("long room = size - 1 - used;", "long room = size - 1;"), "chat_op_line", "op-line-long"),
    "op-claim-case": (("chat_lower(name[index + matched]) == claim[matched]", "name[index + matched] == claim[matched]"),
                      "chat_name_claims_op", "op-name-claim"),
    "op-claim-at-start-only": (("for (index = 0; name[index]; index++)", "for (index = 0; index < 1 && name[index]; index++)"),
                               "chat_name_claims_op", "op-name-claim"),
    "op-text-claim-case": (("chat_lower(text[matched]) == claim[matched]", "text[matched] == claim[matched]"),
                           "chat_text_claims_op", "op-text-claim"),
    "op-text-claim-spaces": (("\twhile (*text == ' ')\n\t\ttext++;\n", ""), "chat_text_claims_op", "op-text-claim"),
    "control-characters-kept": (("return code >= ' ' &&", "return"), "chat_text_character_allowed",
                                "text-control-characters"),
    "pipe-kept": (("code != '|' && ", ""), "chat_text_character_allowed", "text-pipe"),
    "read-past-size": (("index < source_size && source[index]", "source[index]"), "chat_text_clean", "text-bounds"),
    "split-character": (("if (size > CHAT_TEXT_SIZE - 1 - length)", "if (0)"),
                        "chat_text_clean", "text-utf8-bounds"),
    "surrogate-kept": ((" || (value >= 0xD800 && value <= 0xDFFF)", ""), "chat_utf8_character", "text-utf8"),
    "trailing-spaces-kept": (("while (length > 0 && destination[length - 1] == ' ')", "while (0)"),
                             "chat_text_clean", "text-printable"),
    "append-unchecked": (("if (size && chat_text_character_allowed(code))", "if (size)"),
                         "chat_text_append", "append"),
    "append-split-character": (("if (size > CHAT_TEXT_SIZE - 1 - length)", "if (0)"),
                               "chat_text_append", "text-utf8-bounds"),
    "no-burst-limit": (("if (rate->tokens <= 0)\n\t\treturn FALSE;", ""), "chat_rate_take", "rate-burst"),
    "refill-unbounded": (("MIN((unsigned long)CHAT_BURST, rate->tokens + gained)", "(rate->tokens + gained)"),
                         "chat_rate_take", "rate-refill"),
    "team-line-to-all": (("|| sender_team == listener_team", "|| TRUE"), "chat_hears", "hears"),
    "vehicle-line-to-all": (("return sender_vehicle != NONE && sender_vehicle == listener_vehicle;", "return TRUE;"),
                            "chat_hears", "hears-vehicle"),
    "vehicle-line-on-foot": (("return sender_vehicle != NONE && sender_vehicle", "return sender_vehicle"),
                             "chat_hears", "hears-vehicle"),
    "vehicle-flag-dropped": (("if (channel == _chat_channel_vehicle)", "if (0)"), "chat_channel_flags", "flags"),
    "never-fades": (("if (typing || age < CHAT_LINE_MILLISECONDS)", "if (TRUE)"), "chat_line_alpha", "alpha"),
    "command-word-prefix": (("if (text[index] && text[index] != ' ')\n\t\treturn NULL;", ""), "chat_command_word",
                            "command-not"),
    "command-case": (("if (chat_lower(text[index]) != word[index])", "if (text[index] != word[index])"),
                     "chat_command_word", "command-mute"),
    "minutes-unbounded": (("MIN(typed_minutes * 10 + (rest[index] - '0'), (long)CHAT_MUTE_MAXIMUM_MINUTES)",
                           "typed_minutes * 10 + (rest[index] - '0')"), "chat_command_parse", "command-mute"),
    "minutes-zero": (("if (typed_minutes == 0)\n\t\t\t\treturn _chat_command_usage;", ""), "chat_command_parse",
                     "command-usage"),
    "name-unbounded": (("index < length && index < name_size - 1", "index < length"), "chat_command_parse",
                       "command-mute"),
    "ambiguous-taken": (("if (exact_count > 1 || begins_count > 1)", "if (exact_count > 1 || begins_count > 99)"),
                        "chat_name_match", "name-match"),
    "exact-not-first": (("if (exact_count == 1)\n\t\treturn exact_index;", "if (0)\n\t\treturn exact_index;"),
                        "chat_name_match", "name-match"),
    "mute-never-ends": (("if (elapsed >= mute->milliseconds)", "if (0)"), "chat_mute_minutes_left", "mute-time"),
    "mute-wrap-broken": (("unsigned long elapsed = now - mute->started;",
                          "unsigned long elapsed = now > mute->started ? now - mute->started : 0;"),
                         "chat_mute_minutes_left", "mute-wrap"),
    "mute-doubled": (("struct chat_mute *mute = chat_mute_find(mutes, count, name, now);",
                      "struct chat_mute *mute = NULL;"), "chat_mute_set", "mute-again"),
    "mute-overwrites": (("if (!chat_mute_minutes_left(&mutes[index], now))", "if (TRUE)"), "chat_mute_set",
                        "mute-full"),
    "scheme-missed": (('if (!strncmp(line + index, "://", 3) ||', "if ("), "chat_text_has_link", "link-found"),
    "address-missed": (("if (part == 4 && !(line[at] == '.' && line[at + 1] >= '0' && line[at + 1] <= '9'))\n"
                        "\t\t\t\treturn TRUE;", ""), "chat_text_has_link", "link-found"),
    "dots-not-read": (("if (!dots[dot][at])\n\t\t\t\tbreak;", "if (0)\n\t\t\t\tbreak;"), "chat_text_has_link",
                      "link-written-out"),
    "spaces-about-dot-kept": (("while (length > 0 && line[length - 1] == ' ')\n\t\t\tlength--;", ""),
                              "chat_text_has_link", "link-spaced"),
    "word-domain-always": (("\t\t\treturn 1;", "\t\t\treturn 2;"), "chat_link_domain", "link-word-domains"),
    "word-domain-never": (("domain == 2 || (domain == 1 &&", "domain == 2 || (0 &&"), "chat_text_has_link",
                          "link-word-domains"),
    "mute-case-sensitive": (("for (index = 0; chat_lower(a[index]) == chat_lower(b[index]); index++)",
                             "for (index = 0; a[index] == b[index]; index++)"), "chat_names_equal", "mute-time"),
    "domain-not-ended": (("if (end - index - 1 < 2 || chat_alphanumeric(line[end]))",
                          "if (end - index - 1 < 2)"), "chat_text_has_link", "link-not"),
    "links-always-allowed": (("if (!TEST_FLAG(flags, _chat_config_links_bit) && chat_text_has_link(text))", "if (0)"),
                             "chat_refused", "refused"),
    "unknown-is-off": (("chat_config.known ? chat_config.flags : NONE", "chat_config.known ? chat_config.flags : 0"),
                       "chat_config_flags", "join-settings"),
    "chat-always-allowed": (("if (!TEST_FLAG(flags, _chat_config_allowed_bit))", "if (0)"), "chat_refused",
                            "refused"),
    "filter-blocks-for-censor": (('chat_names_equal(setting, "censor"))\n\t\treturn _chat_filter_censor;',
                                  'chat_names_equal(setting, "censor"))\n\t\treturn _chat_filter_block;'),
                                 "chat_filter_mode", "filter"),
    "filter-level-mild-off": (('chat_names_equal(setting, "mild"))\n\t\treturn _text_filter_mild;',
                               'chat_names_equal(setting, "mild"))\n\t\treturn _text_filter_off;'),
                              "chat_filter_level", "filter"),
    "star-past-marks": (("marked[index++] && text[read] != ' '", "marked[index++] || text[read] != ' '"),
                        "chat_filter_star", "filter"),
    "shift-not-letters": (("if (shift && character >= 'a' && character <= 'z')", "if (shift)"),
                          "chat_keyboard_character", "keyboard-character"),
    "last-row-read": (("row >= CHAT_KEYBOARD_ROWS - 1 ||", "row >= CHAT_KEYBOARD_ROWS ||"),
                      "chat_keyboard_character", "keyboard-character"),
    "move-no-wrap": (("% CHAT_KEYBOARD_ROWS + CHAT_KEYBOARD_ROWS) % CHAT_KEYBOARD_ROWS", "% CHAT_KEYBOARD_ROWS)"),
                     "chat_keyboard_move", "keyboard-move"),
    "wide-not-snapped": (("*column = (short)(*column - *column % width);", ""), "chat_keyboard_move",
                         "keyboard-move"),
    "tap-outside-taken": (("if (x < 0.0f || x >= 1.0f || y < 0.0f || y >= 1.0f)", "if (0)"),
                          "chat_keyboard_key_at", "keyboard-tap"),
    "tap-wide-not-snapped": (("*column = (short)(*column - *column % CHAT_KEYBOARD_WIDE_COLUMNS);", ";"),
                             "chat_keyboard_key_at", "keyboard-tap"),
}


def generated(fault=None, faulty_function=None):
    source = read("port/linux/game/network_chat.c")
    config = ""
    for name in ("CHAT_TEXT_SIZE", "CHAT_BURST", "CHAT_REFILL_MILLISECONDS", "CHAT_LINE_MILLISECONDS",
                 "CHAT_FADE_MILLISECONDS", "CHAT_NAME_SIZE", "CHAT_MUTE_DEFAULT_MINUTES", "CHAT_MUTE_MAXIMUM_MINUTES",
                 "CHAT_MILLISECONDS_PER_MINUTE", "CHAT_KEYBOARD_COLUMNS", "CHAT_KEYBOARD_ROWS",
                 "CHAT_KEYBOARD_WIDE_COLUMNS", "QUICK_CHAT_LIMIT", "QUICK_CHAT_WINDOW_MILLISECONDS"):
        config += f"#define {name} {constant(source, name)}\n"
    config += f"#define CHAT_NAME_AMBIGUOUS ({re.search(r'CHAT_NAME_AMBIGUOUS = (-?[0-9]+)', source).group(1)})\n"
    config += structure(source, "distributed_chat_config") + "\n"
    config += re.search(r"^static struct\n\{[^{}]*\} chat_config;", source, re.M).group(0) + "\n"
    config += re.search(r"^static struct\n\{[^{}]*\} quick_chat;", source, re.M).group(0) + "\n"
    config += enum_with(read("port/linux/include/halo_keyboard.h"), "HALO_KEYBOARD_QUICK_CHAT_1,") + "\n"
    config += structure(source, "chat_rate") + "\n"
    config += structure(source, "chat_mute") + "\n"
    config += enum_with(source, "_chat_line_team_bit,") + "\n"
    config += enum_with(source, "_chat_command_none,") + "\n"
    config += enum_with(source, "_chat_config_allowed_bit,") + "\n"
    config += enum_with(source, "_chat_filter_off,") + "\n"
    config += enum_with(read("port/linux/game/text_filter.h"), "_text_filter_off,") + "\n"
    config += enum_with(read("port/linux/game/network_chat.h"), "_chat_channel_everyone,") + "\n"
    text = ""
    for name in FUNCTIONS:
        code = function(source, name)
        if fault and name == faulty_function:
            code = mutated(code, *fault)
        text += code + "\n"
    return (("config.inc", config), ("under_test.inc", text))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("chat_logic", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run(build("chat_logic", generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f"network_chat.c with a fault ({control}) passed '{case}': the test cannot see it"
