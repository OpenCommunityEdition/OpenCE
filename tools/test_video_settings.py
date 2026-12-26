"""Check the settings players can reach on each platform, including shared row positions."""
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import port_settings  # noqa: E402


@pytest.mark.parametrize("platform", ["desktop", "android", "web"])
def test_video_mouse_and_network_pages(platform):
    menus = ROOT / "port/assets/menus"
    files = json.loads((menus / "menus.json").read_text())["files"]
    screens = port_settings.settings_files()
    locations = {}

    def visit(folder):
        base = f"{port_settings.PE}/{folder}"
        filename = base.replace("/", ".") + ".xml"
        assert f"ce/{filename}" in files
        xml = (menus / "ce" / filename).read_text(encoding="utf-8")
        assert xml == "\n".join(screens[filename])
        widgets = {w.get("name"): w for w in ET.fromstring(xml).iter("widget")}
        if folder == "video_settings/extra_effects":
            looks = [w for w in widgets.values() if w.get("setting") == "display.shield_look"]
            assert [(w.get("strings"), w.get("values")) for w in looks] == [
                ("CLASSIC|ENHANCED", "classic|classic_with_sprinkles")]
        if folder == "video_settings/user_interface":
            spinners = [widget for widget in widgets.values() if widget.get("type") == "spinner"]
            assert [(w.get("setting"), w.get("strings"), w.get("values")) for w in spinners[:3]] == [
                ("display.menus", "PC|XBOX", "pc|xbox"),
                ("display.map_selection_layout", "DEFAULT|MODERN|XBOX", "original|filmstrip|xbox"),
                ("display.map_thumbnail_style", "DEFAULT|ORIGINAL", "default|original"),
            ]
        positions = {}
        for child in widgets[base + "/options_menu"].findall("child"):
            if platform not in child.get("platform", platform).split():
                continue
            name = child.get("widget")
            if name.endswith("/button_bar"):
                continue
            y = int(child.get("y"))
            height = int(widgets[name].get("height"))
            assert y + height <= int(widgets[base + "/help"].get("top"))
            if folder in ("video_settings/display", "video_settings/multiplayer_hud"):
                assert all(abs(y - other) >= height for other in positions if other != y)
            positions.setdefault(y, []).append(name.split("/")[-1])
            row = widgets[name]
            target = row.find("on[@event='a']")
            if target is not None:
                assert row.find("on[@event='start']").get("open") == target.get("open")
                path = target.get("open").removeprefix(port_settings.PE + "/")
                page = path.rsplit("/", 1)[0]
                # The download list and Steam Workshop have no settings rows.
                if page not in ("network_setup/mcc_downloads", "network_setup/steam_workshop"):
                    visit(page)
            for item in row.findall("child"):
                key = widgets[item.get("widget")].get("setting")
                if key:
                    locations.setdefault(key, []).append(folder)
        for rows in positions.values():
            assert len(rows) == 1 or rows == ["op_resolution", "op_window_size"]

    visit("video_settings")
    visit("mouse_settings")
    visit("network_setup")
    visit("network_setup/in_game")
    assert locations.get("display.direct_camera", []) == ([] if platform == "android" else ["mouse_settings"])
    for key in ("menus", "map_selection_layout", "map_thumbnail_style", "high_res_hud", "high_res_text", "widescreen_loading"):
        assert locations["display." + key] == ["video_settings/user_interface"]
    for key in ("resolution_scaling", "vsync", "max_fps", "interpolation"):
        assert locations["display." + key] == ["video_settings/display"]
    for key in ("hdr", "hdr_tone_mapping"):
        assert locations["display." + key] == ["video_settings/hdr"]
    for key in ("hdr_output", "hdr_paper_white", "hdr_peak_brightness"):
        expected = ["video_settings/hdr"] if platform == "desktop" else []
        if platform == "desktop" and key != "hdr_output":
            expected.append("video_settings/hdr_calibration")
        assert locations.get("display." + key, []) == expected
    for key in ("mode", "resolution", "window_size", "color_depth"):
        expected = ["video_settings/display"] if platform == "desktop" else []
        assert locations.get("display." + key, []) == expected
    assert locations.get("display.dithering", []) == (["video_settings/screen_effects"] if platform == "desktop" else [])
    for key in ("display.player_names", "display.player_name_scale", "display.scoreboard_team_layout",
                "display.scoreboard_stats", "display.scoreboard_background", "display.kill_feed", "display.text_chat",
                "display.chat_style", "display.match_timer", "display.time_remaining", "audio.talking_timer",
                "audio.timer_volume"):
        assert locations[key] == ["video_settings/multiplayer_hud"]
    for key in ("viewmodel_shield", "first_person_legs", "shield_look"):
        assert locations["display." + key] == ["video_settings/extra_effects"]


def test_hdr_page():
    """HDR has a page of its own, whose last row, the calibration, the game hides without an HDR display"""
    menus = ROOT / "port/assets/menus"
    base = port_settings.PE + "/video_settings/hdr"
    name = (base + ".xml").replace("/", ".")
    assert "ce/" + name in json.loads((menus / "menus.json").read_text())["files"]
    widgets = {w.get("name"): w for w in ET.parse(menus / "ce" / name).iter("widget")}
    assert widgets[base + "/hdr_settings_screen"] is not None
    rows = port_settings.SCREENS["video_settings/hdr"]["rows"]
    calibration = port_settings.SCREENS["video_settings/hdr"]["categories"]
    assert [entry[1] for entry in calibration] == ["video_settings/hdr_calibration"]
    # (a Custom Edition map's own Video Setup has the same settings, choices and order)
    ce = (ROOT / "port/linux/game/custom_edition_menu_settings.inl").read_text(encoding="utf-8")
    assert re.findall(r'\{ "(display\.\w+)", L"[^"]*",\s*L"[^"]*", VIDEO_HDR \}', ce) == [row[1] for row in rows]
    tone = next(row for row in rows if row[1] == "display.hdr_tone_mapping")
    assert ";".join(f"{shown}:{value}" for shown, value in tone[2]) in ce
    # (the first choice is the default)
    assert '"display.hdr_tone_mapping", _config_string, "\\"%s\\""' % tone[2][0][1] in (
        ROOT / "port/linux/src/port_config.c").read_text(encoding="utf-8")


def test_xbox_profile_selection_opens_settings():
    menus = ROOT / "port/assets/menus"
    name = "main_menu.settings_select.player_setup.xml"
    assert "ce/" + name in json.loads((menus / "menus.json").read_text())["files"]
    xml = (menus / "ce" / name).read_text(encoding="utf-8")
    assert xml == "\n".join(port_settings.settings_files()[name])
    select = ET.fromstring(xml).find(".//on[@event='custom_activation']")
    assert select.get("run") == "profile manager select"
    assert select.get("open") == port_settings.PE + "/player_profile_edit_screen"
    assert select.get("back") is None


def test_host_shield_look():
    base = port_settings.PLAYER_EDIT
    filename = base.replace("/", ".") + ".port.xml"
    path = ROOT / "port/assets/menus/ce" / filename
    assert path.read_text() == "\n".join(port_settings.multiplayer_files()[filename])
    page = ET.parse(path)
    widgets = {w.get("name"): w for w in page.iter("widget")}
    entry = widgets[base + "/op_shield_effects"]
    assert entry.get("text") == "SHIELD EFFECTS:"
    screen = base + "/shield"
    assert entry.find("on[@event='a']").get("open") == screen + "/shield_screen"
    assert widgets[screen + "/header_shield"].get("text") == "SHIELD EFFECTS"
    rows = widgets[screen + "/shield_menu"].findall("child")
    assert [row.get("widget") for row in rows[:2]] == [screen + "/op_shield_look", screen + "/op_shield_effects"]
    choices = widgets[screen + "/shield_look_spinner"].get("string_list")
    words = page.find(f"strings[@name='{choices}']")
    assert [word.get("text") for word in words] == ["FORCED OFF", "PLAYER'S CHOICE"]
    config = (ROOT / "port/linux/src/port_config.c").read_text()
    assert '"network.allow_shield_look", _config_boolean, "false"' in config
    assert '"display.shield_look", _config_string, "\\"classic\\""' in config
