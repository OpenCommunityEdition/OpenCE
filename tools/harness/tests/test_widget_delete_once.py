"""A menu screen whose 'deleted' handler opens the next screen (the PC version's new profile screens): the real
ui_widget_delete, ui_widget_load_by_name_or_tag and ui_widget_launch_widget (ui_widget.c) delete it once."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402

CASES = ["new-profile-screens", "child-opens-a-screen", "child-replaces-parent", "plain-screen",
         "hover-after-row-deletion", "deleted-button-label"]
FUNCTIONS = ("ui_mouse_forget_widget", "ui_mouse_target_at", "widget_instance_get_topmost_parent",
             "widget_instance_get_child_index_from_parent", "ui_widget_delete", "ui_widget_delete_children_recursive",
             "ui_widget_launch_widget", "ui_widget_load_by_name_or_tag")
# ui_widget_delete without its check for a deletion under way
FAULT = ("if (widget->delete_recursion_lock)\n\t\treturn;\n", "")


def generated(fault=False):
    source = read("source/interface/ui_widget.c")
    enums = "\n".join(enum_with(source, member) for member in (
        "_ui_widget_type_column_list,", "_widget_controller_any,", "_widget_dont_push_history_data_bit = 14",
        "_event_handler_open_widget_bit,", "_ui_mouse_target_item,"))
    code = ""
    for name in FUNCTIONS:
        text = function(source, name)
        if fault and name == "ui_widget_delete":
            text = mutated(text, *FAULT)
        code += text + "\n"
    return (("enums.inc", enums), ("widget_instance.inc", structure(source, "widget_instance")),
            ("mouse_target.inc", structure(source, "ui_mouse_target")),
            ("under_test.inc", code))


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run(build("widget_delete_once", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("case", ["new-profile-screens", "child-opens-a-screen"])
def test_negative_control(case):
    status, output = run(build("widget_delete_once", generated(True)), case)
    assert status == CHECK_FAILED, f"ui_widget_delete without its check passed '{case}': the test cannot see it"
