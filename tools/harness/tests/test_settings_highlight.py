"""Only the label of the focused option row uses the menu selection glow."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run


def test_settings_highlight():
    code = function(read("port/linux/game/menu_functions.c"), "menu_option_label")
    status, output = run(build("settings_highlight", (("under_test.inc", code),)), "highlight")
    assert status == 0, output
