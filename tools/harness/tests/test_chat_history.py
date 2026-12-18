"""Lobby and ballot chat. Record each rendered row while scrolling, typing and receiving more lines."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure  # noqa: E402


def generated(fault=None):
    chat = read("port/linux/game/network_chat.c")
    config = enum_with(read("port/linux/game/network_chat.h"), "_chat_channel_everyone,") + "\n"
    config += enum_with(chat, "_chat_color_red,") + "\n"
    for name in ("CHAT_LINES_SHOWN_ANDROID", "CHAT_LINES_SHOWN_ANDROID_LEAST",
                 "CHAT_MAXIMUM_LINES", "CHAT_LINE_ROWS", "CHAT_NAME_SIZE", "CHAT_TEXT_SIZE", "CHAT_LOBBY_LEFT",
                 "CHAT_LOBBY_TOP", "CHAT_LOBBY_BOTTOM", "CHAT_SCREEN_HEIGHT", "CHAT_CARET_MILLISECONDS", "CHAT_LINE_MILLISECONDS",
                 "CHAT_FADE_MILLISECONDS", "CHAT_LINES_SHOWN_SCREEN", "CHAT_LOBBY_ROW_HEIGHT", "CHAT_SCREEN_BOTTOM"):
        config += f"#define {name} {constant(chat, name)}\n"
    for name in ("chat_line", "chat_layout"):
        config += structure(chat, name) + "\n"
    for name in ("chat_input", "chat_keyboard", "chat_history"):
        config += re.search(r"^static struct\n\{[^{}]*\} " + name + ";", chat, re.M).group(0) + "\n"
    widgets = read("source/interface/ui_widget.c")
    menu = read("port/linux/game/menu_functions.c")
    lobby = read("port/linux/game/menu_lobby.h")
    config += f"#define LOBBY_ROWS {constant(lobby, 'LOBBY_ROWS')}\n"
    config += f"#define BROWSER_ROWS {constant(lobby, 'BROWSER_ROWS')}\n"
    config += structure(lobby, "lobby_pages") + "\n"
    code = function(widgets, "ui_mouse_menu") + "\n" + function(widgets, "ui_widget_lobby_chat_right") + "\n"
    code += function(widgets, "widget_instance_is_lobby_bar") + "\n" + function(widgets, "ui_mouse_widget_is_item") + "\n"
    code += function(menu, "browser_choose") + "\n"
    code += function(menu, "lobby_scroll") + "\n" + function(menu, "pc_menu_lobby_scroll") + "\n"
    for name in ("chat_new_line", "chat_history_scroll", "network_chat_lobby_scroll", "chat_line_alpha",
                 "chat_wrap_row", "chat_line_layout", "chat_draw_layout", "chat_utf8_character", "chat_line_text", "chat_line_name",
                 "chat_message_layout", "chat_history_position", "chat_history_update", "chat_history_draw_scrollbar",
                 "chat_clear_of_hud_messages", "chat_draw_lines"):
        code += function(chat, name) + "\n"
    return (("config.inc", config), ("under_test.inc", mutated(code, *fault) if fault else code))


@pytest.mark.parametrize("case", ["touch-wrapped", "follow", "wrapped", "oldest", "wheel", "nested", "roster", "browser"])
def test_history(case):
    status, output = run(build("chat_history", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize(("case", "fault"), [
    ("follow", ("chat_history.messages++;", "chat_history.messages = 0;")),
    ("wrapped", ("skipped += chat_history.shown - shown;", "skipped += 0;")),
    ("nested", ("if (widget_instance_is_lobby_bar(widget))", "if (0)")),
])
def test_history_negative_control(case, fault):
    status, output = run(build("chat_history", generated(fault)), case)
    assert status == CHECK_FAILED, output
