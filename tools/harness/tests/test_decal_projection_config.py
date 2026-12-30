"""Check the decal setting, its startup migration, and the generated graphics spinner."""
import re
import sys
from pathlib import Path
from xml.etree import ElementTree

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, enum_with, function, mutated, read, run, structure
import port_settings


def code():
    source = read("port/linux/src/port_config.c")
    types = [
        enum_with(read("port/linux/include/halo_decal_projection.h"), "_decal_projection_classic"),
        enum_with(source, "_config_boolean,"),
        enum_with(source, "_environment_set_is_true,"),
        enum_with(source, "_platform_desktop = 1"),
        *(structure(source, name) for name in ("config_setting", "config_value", "config_text")),
    ]
    setting = re.search(r'^\s*\{ "display\.decal_projection",.*? \},', source, re.M | re.S).group()
    functions = [
        function(source, name) for name in (
            "config_append", "config_copy", "config_append_setting",
            "config_legacy_decal_projection_enabled", "config_add_missing",
            "config_set_from_file", "config_text_is_false", "config_environment",
            "config_word_is", "halo_decal_projection_mode", "halo_decals_verbose", "halo_advanced_decal_debug_mode",
        )
    ]
    return (
        ("types.inc", "\n".join(types)),
        ("setting.inc", "static const struct config_setting config_settings[] = {\n" + setting + "\n};"),
        ("under_test.inc", "\n".join(functions)),
    )


@pytest.mark.parametrize("case", ["legacy", "environment", "live", "diagnostics"])
def test_decal_projection_config(case):
    status, output = run(build("decal_projection_config", code()), case)
    assert status == 0, output


def test_decal_diagnostics_preserve_saved_script_slots():
    # Map variable i lives at external_count + i in existing checkpoints.
    globals_c = read("source/hs/hs_globals_external.c")
    count = int(re.search(r"hs_external_global_count\s*=\s*(\d+)", globals_c)[1])
    assert count == 443
    assert re.search(r"hs_external_globals\[443\]", globals_c)
    assert "debug_decals_verbose" not in globals_c and "debug_advanced_decals" not in globals_c


def test_migration_is_persisted():
    types, setting, (name, functions) = code()
    broken = mutated(functions, 'upgrade.default_value = "\\"basic\\"";',
                     'upgrade.default_value = "\\"classic\\"";')
    status, output = run(build("decal_projection_config", (types, setting, (name, broken))), "legacy")
    assert status == 1 and "legacy true not persisted as Basic" in output


def test_decal_projection_menu():
    name = next(name for name in port_settings.settings_files()
                if name.endswith("video_settings.graphics.xml"))
    source = read("port/assets/menus/ce/" + name)
    assert source == "\n".join(port_settings.settings_files()[name])
    root = ElementTree.fromstring(source)
    spinner = root.find(".//widget[@setting='display.decal_projection']")
    assert spinner is not None
    assert spinner.get("values") == "classic|basic|advanced"
    assert spinner.get("strings") == "CLASSIC|BASIC|ADVANCED"
    row = spinner.get("name").rsplit("/", 1)[0] + "/op_decal_projection"
    assert root.find(f".//child[@widget='{row}']") is not None


def test_show_frames_display_menu():
    screens = port_settings.settings_files()
    for category in ("display", "graphics"):
        name = next(name for name in screens if name.endswith(f"video_settings.{category}.xml"))
        source = read("port/assets/menus/ce/" + name)
        assert source == "\n".join(screens[name])
        root = ElementTree.fromstring(source)
        spinners = root.findall(".//widget[@setting='display.show_fps']")
        if category == "display":
            assert len(spinners) == 1
            spinner = spinners[0]
            assert spinner.get("values") == "true|false"
            assert spinner.get("strings") == "ON|OFF"
            row = spinner.get("name").rsplit("/", 1)[0] + "/op_show_fps"
            assert root.find(f".//child[@widget='{row}']") is not None
        else:
            assert not spinners
