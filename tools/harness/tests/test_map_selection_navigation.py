"""Map selection tabs and scroll positions in the PC menus."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, enum_with, function, mutated, read, run, structure  # noqa: E402


def navigation(fault=None):
    menu = read("port/linux/game/menu_functions.c")
    progress = read("port/linux/game/mcc_progress.c")
    drawing = read("port/linux/game/menu_map_selection.c")
    widget = read("source/interface/ui_widget.c")
    maps = read("port/linux/game/custom_edition_maps.c")
    code = "\n".join([
        *(function(maps, name) for name in (
            "browser_folder", "browser_maps", "browser_add_folder", "custom_edition_browser_open",
            "custom_edition_browser_map", "custom_edition_browser_enter", "custom_edition_browser_back",
            "custom_edition_browser_text")),
        function(progress, "mcc_progress_level"), function(progress, "mcc_progress_menu_flags"),
        enum_with(menu, "MAP_KIND_SINGLEPLAYER"), enum_with(menu, "MAP_STEP_MAPS"),
        enum_with(menu, "GAMETYPE_BANK_STANDARD"),
        enum_with(read("source/input/input.h"), "_gamepad_analog_button_white"),
        enum_with(drawing, "FILMSTRIP_ROWS"),
        enum_with(read("port/linux/game/menu_map_selection.h"), "PLAYER_SELECTION_ROWS"),
        enum_with(widget, "_ui_widget_type_column_list"),
        function(read("source/math/integer_math.c"), "set_rectangle2d"),
        function(drawing, "menu_map_selection_rows"), function(drawing, "menu_xbox_selection"),
        function(drawing, "selection_card_bounds"), function(drawing, "menu_selection_arrow_bounds"),
        function(drawing, "menu_map_selection_bounds"),
        function(drawing, "menu_map_selection_tab"), function(drawing, "menu_forge_edit_tab"),
        function(menu, "selection_first_visible"),
        function(drawing, "menu_player_selection_rows"), function(drawing, "menu_player_selection_bounds"),
        *(function(menu, name) for name in (
            "descendant", "named", "focused_row", "gametype_edit_profile", "focus_row", "visible_set", "map_kind_rows_update", "sibling_index", "menu_style_rows_show", "map_kind_tab", "map_kind_scroll", "map_kind_mcc",
            "map_kind_focus", "mcc_browser_focus", "gametype_profile_list", "gametype_selection_screen", "gametype_selection_change",
            "pc_menu_map_selection_active", "map_selection_difficulty",
            "profile_item_count", "player_selection_screen", "xbox_card_screen", "xbox_selection_prompt_bounds", "pc_menu_map_selection_hit_bounds", "map_kind_first",
            "custom_browser", "custom_solo_focus", "map_kind_display_index", "map_selection_list", "map_selection_change", "map_selection_move", "pc_menu_map_selection_scroll",
            "pc_menu_map_selection_click", "pc_menu_map_selection_button")),
        *(function(widget, name) for name in (
            "widget_instance_find_by_tag_index_recursive", "widget_instance_give_focus_directly",
            "widget_instance_set_focused_child_by_index")),
    ])
    if fault:
        code = mutated(code, *fault)
    browser = structure(read("port/linux/game/custom_edition_maps.h"), "custom_edition_map_browser")
    return build("map_selection_navigation", (("browser.inc", browser),
                 ("custom_edition_folders.h", read("port/linux/src/custom_edition_folders.h")), ("under_test.inc", code)))


@pytest.mark.parametrize("case", ["custom-folders", "tabs", "scroll", "folder", "empty", "controller", "back", "pointer", "players", "difficulty", "gametype", "editor", "editor-empty", "styles", "xbox", "progress"])
def test_map_navigation(case):
    status, output = run(navigation(), case)
    assert status == 0, output


def test_last_filmstrip_row_scrolls():
    status, output = run(navigation(("chosen - rows + 1", "chosen - rows")), "scroll")
    assert status == CHECK_FAILED, output
