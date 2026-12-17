"""A mod's HUD pictures from file selection through the end of a frame."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["owner", "reload", "fit", "budget"])
def test_mod_hud_pictures(case):
    files = read("port/linux/src/port_mods.c")
    bitmaps = read("port/linux/game/mod_bitmaps.c")
    hud = read("port/linux/src/hud_hires.c")
    code = function(files, "key_hash") + function(files, "port_mods_file_sibling")
    code += function(bitmaps, "hires_files_find") + function(bitmaps, "mod_bitmaps_hires_file_at")
    code += "\n" + hud[hud.index("#define MOD_TEXTURE_BUDGET"):hud.index("unsigned int hud_hires_override_texture(")]
    status, output = run(build("mod_hud_pictures", (("under_test.inc", code),)), case)
    assert status == 0, output
