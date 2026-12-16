"""Regenerate navigation and list preview patches in existing PC widgets without retail tags.

Full generation reads these same WIDGET_PATCHES. This limited pass updates only
the listed widgets' handlers, attributes and child references.
"""
from pathlib import Path
import re
from xml.sax.saxutils import quoteattr

import port_settings

MAP_WIDGETS = (
    "main_menu/solo_level_select/solo_level_select_list",
    "main_menu/solo_level_select/solo_level_select_screen",
    port_settings.MT + "/mp_map_select/mp_map_select_list_2",
    port_settings.MT + "/mp_map_select/mp_map_select_screen",
    port_settings.MT + "/connected/connected_map_select_wrapper",
    "main_menu/new_select/sel_list_desc_bkd",
    *(f"main_menu/new_select/list_item_{index}" for index in range(11)),
    port_settings.MT + "/join_game/join_game_screen",
    *port_settings.PREVIEW_CONTENT_WIDGETS,
)


def regenerate(folder: Path) -> None:
    by_file = {}
    for name in MAP_WIDGETS:
        filename = name.rsplit("/", 1)[0].replace("/", ".") + ".xml"
        by_file.setdefault(filename, []).append(name)
    for filename, names in by_file.items():
        path = folder / filename
        text = path.read_text(encoding="utf-8")
        for name in names:
            patch = port_settings.WIDGET_PATCHES[name]
            pattern = r'(\t<widget name="' + re.escape(name) + r'"[^>]*>\n)(.*?)(\t</widget>)'
            match = re.search(pattern, text, re.S)
            if not match:
                raise ValueError(f"Missing widget {name} in {path}")
            opening, body, closing = match.groups()
            for key, value in patch.get("set", {}).items():
                opening = re.sub(r' ' + re.escape(key) + r'="[^"]*"', '', opening)
                if value is not None:
                    opening = opening[:-2] + ' ' + key + '=' + quoteattr(str(value)) + '>\n'
            for original, replacement in patch.get("swap", {}).items():
                body = body.replace(f'<child widget="{original}"', f'<child widget="{replacement}"')
            if "handlers" in patch:
                body = re.sub(r'\t\t<on\b[^\n]*\n', '', body)
                body = ''.join('\t\t' + line + '\n' for line in patch["handlers"]) + body
            text = text[:match.start()] + opening + body + closing + text[match.end():]
        path.write_text(text, encoding="utf-8", newline="\n")
