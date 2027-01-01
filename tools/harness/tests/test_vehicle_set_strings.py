"""The vehicle options' strings (port/assets/menus/ce/strings.xml) and the code that indexes them (menu_functions.c)."""
import re
import sys
import xml.etree.ElementTree as ElementTree
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import port_settings
from harness import read

VEHICLE_EDIT = "main_menu/settings_select/multiplayer_setup/vehicle_options_edit"


def strings(name):
    """a list's strings: (text, its index in the PC version's list or None)"""
    menus = ElementTree.fromstring(read("port/assets/menus/ce/strings.xml").encode("latin-1"))
    for strings in menus.iter("strings"):
        if strings.get("name") == name:
            return [(string.get("text"), string.get("map")) for string in strings.iter("string")]
    raise LookupError(name)


def preset(name):
    return int(re.search(rf"^#define {name} (\d+)$", read("port/linux/game/menu_functions.c"), re.M).group(1))


def test_vehicle_sets_are_the_codes():
    sets = [text for text, _ in strings(f"{VEHICLE_EDIT}/var_vehicle_set")]
    assert len(sets) == preset("VEHICLE_PRESET_CUSTOM") + 1
    assert sets[preset("VEHICLE_PRESET_PC")] == "PC"
    assert sets[preset("VEHICLE_PRESET_CUSTOM")] == "CUSTOM"


def test_each_value_has_its_help():
    """gametype_option_help: the help entries follow the rows and their values."""
    name = VEHICLE_EDIT.replace('/', '.') + '.port.xml'
    generated = "\n".join(port_settings.multiplayer_files()[name])
    assert read(f"port/assets/menus/ce/{name}") == generated
    extra = ElementTree.fromstring(generated)
    dimensions = [len(strings(f"{VEHICLE_EDIT}/var_vehicles_respawn"))]
    for key in ("vehicle_riding", "enemy_vehicle_entry"):
        values = extra.find(f"strings[@name='{VEHICLE_EDIT}/var_{key}']")
        assert [item.get('text') for item in values] == ["ON", "OFF"]
        dimensions.append(len(values))
    dimensions.append(len(strings(f"{VEHICLE_EDIT}/var_team")))
    preset_start = sum(dimensions)
    entries = strings(f"{VEHICLE_EDIT}/cap_vehicle_options")
    helps = [text for text, _ in entries]
    assert len(helps) == preset_start + len(strings(f"{VEHICLE_EDIT}/var_vehicle_set")) + \
        6 * len(strings(f"{VEHICLE_EDIT}/var_vehicle_options"))
    assert "Custom Edition scripts" in helps[preset_start + 1]
    assert entries[preset_start + 1][1] is None
    assert "default" in helps[preset_start + preset("VEHICLE_PRESET_PC")]
    assert helps[preset_start + preset("VEHICLE_PRESET_CUSTOM")].startswith("Customize")
    assert helps[7:9] == ["Players standing on a vehicle are carried by it.\\nOff: as the original game, riders slide off."] * 2
    assert helps[9:11] == port_settings.ENEMY_VEHICLE_ENTRY_HELP


def test_strings_xml_has_port_settings_inserts():
    """what tools/ce_menus.py writes from port_settings.STRING_INSERTS, so
    that making strings.xml again keeps them"""
    for name in (f"{VEHICLE_EDIT}/var_vehicle_set", f"{VEHICLE_EDIT}/cap_vehicle_options",
                 f"{VEHICLE_EDIT}/vehicle_options_labels"):
        shown = strings(name)
        made = [text for text, original in shown if original is not None]
        for at, text in port_settings.STRING_REPLACEMENTS.get(name, {}).items():
            made.insert(at, text)
        for at, texts in port_settings.STRING_INSERTS[name]:
            made = made[:at] + texts + made[at:]
        assert made == [text for text, _ in shown], name


def test_vehicle_rule_positions():
    """The committed PC-derived child list agrees with the generator's patch."""
    root = ElementTree.fromstring(read('port/assets/menus/ce/' + VEHICLE_EDIT.replace('/', '.') + '.xml'))
    children = root.find(f"widget[@name='{VEHICLE_EDIT}/vehicle_options_menu']").findall('child')
    names = [child.get('widget') for child in children]
    respawn = names.index(VEHICLE_EDIT + '/op_vehicles_respawn')
    assert names[respawn + 1:respawn + 4] == [
        f"{VEHICLE_EDIT}/op_{row}" for row in ("vehicle_riding", "enemy_vehicle_entry", "team")]
    patch = port_settings.WIDGET_PATCHES[VEHICLE_EDIT + '/vehicle_options_menu']['insert_before']
    added = [ElementTree.fromstring(line).attrib for line in patch[VEHICLE_EDIT + '/op_team']]
    assert added == [child.attrib for child in children[respawn + 1:respawn + 3]]
    assert strings(VEHICLE_EDIT + '/vehicle_options_labels')[9] == ('VEHICLE RIDING:', None)
    assert strings(VEHICLE_EDIT + '/vehicle_options_labels')[10] == ('ENEMY VEHICLE ENTRY:', None)
