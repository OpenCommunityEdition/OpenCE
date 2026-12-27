"""Installed Mods navigation, artwork, edits and focus across tabs."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure


def mods_menu(fault=None):
    menu = read("port/linux/game/menu_functions.c")
    mods = read("port/linux/src/port_mods.c")
    math = read("source/math/integer_math.c")
    header = read("port/linux/game/menu_mods.h")
    tabs = read("port/linux/game/menu_mods.c")
    browser = read("port/linux/game/menu_community_maps.c")
    joining = read("port/linux/game/map_share_community.c")
    drawing = read("port/linux/game/menu_map_selection.c")
    end = menu.index("} mods_screen;") + len("} mods_screen;")
    ui = read("source/interface/ui_widget.c")
    repeat = ui.index("if (event->type == _event_type_button &&\n\t\tevent->data.button.value > 1", ui.index("/* port: the labels and button glyphs change"))
    miss = ui.index("/* a screen with nothing to pick")
    online = re.search(r'"game.community_maps_online", _config_boolean, "(true|false)"',
                       read("port/linux/src/port_config.c"))[1]
    code = "\n".join([
        f"#define ONLINE_DEFAULT {online.upper()}",
        function(read("tools/harness/tests/map_jpeg.c"), "segment"),
        function(read("tools/harness/tests/map_jpeg.c"), "solid"),
        enum_with(read("source/input/input.h"), "_gamepad_analog_button_white"),
        enum_with(menu, "NUMBER_OF_MOD_TEXT_BOXES"),
        enum_with(read("port/linux/src/port_mods.h"), "_port_mod_unplayable"),
        f"#define MOD_ROWS {constant(header, 'MOD_ROWS')}",
        structure(header, "mods_view"), structure(header, "mod_picture"),
        function(read("port/linux/src/map_catalog.c"), "map_listing_matches"),
        function(read("port/linux/src/map_repository.c"), "map_repository_has_source"),
        function(read("port/linux/src/map_repository.c"), "map_repository_urls"),
        joining[joining.index("static struct\n{"):],
        menu[menu.rindex("static struct\n{", 0, end):end],
        *(function(math, f) for f in ("set_rectangle2d", "offset_rectangle2d", "inset_rectangle2d")),
        *(function(mods, f) for f in ("mod_on", "port_mods_on", "port_mods_count", "port_mods_at",
                                     "port_mods_move", "port_mods_turn", "port_mods_changed",
                                     "preview_bitmap", "preview_file", "port_mods_preview")),
        enum_with(read("port/linux/game/menu_map_selection.h"), "XBOX_SELECTION_CARDS"),
        enum_with(drawing, "FILMSTRIP_ROWS"),
        function(drawing, "selection_card_bounds"), function(drawing, "menu_selection_arrow_bounds"),
        function(drawing, "menu_map_selection_bounds"),
        tabs[tabs.index("static wchar_t const *const categories"):tabs.index("void menu_mods_reset")],
        function(menu, "mods_wide_text"), function(menu, "selection_first_visible"),
        function(tabs, "mods_box"), function(tabs, "menu_mods_hover"),
        function(tabs, "mods_button_focus"), function(tabs, "mods_panel_button"),
        '#define free(pointer) CHECK(FALSE, "Community Maps sent %p to debug_free", (void *)(pointer))',
        browser[browser.index("enum { BROWSE"):browser.index("/* ---------- list")],
        *(function(browser, f) for f in ("find_preview", "preview_for", "has_local_picture", "request_preview", "visible_previews",
                                         "map_description", "row_bounds", "map_list", "action_button", "repository_status", "footer", "no_maps",
                                         "option_row", "filters_dialog", "search_dialog", "map_status", "size_text", "remove_buttons", "map_file_name",
                                         "removal_dialog", "map_dialog", "progress_bar", "download_progress",
                                         "transfer_dialog", "menu_community_join_draw", "menu_community_draw")),
        "#undef free",
        *(function(tabs, f) for f in ("menu_mods_reset", "menu_mods_community", "menu_mods_details",
                                      "menu_mods_rows", "mods_priority_column", "menu_mods_conflict", "menu_mods_button", "menu_mods_stick", "mods_tabs", "mods_back",
                                      "mods_row_bounds", "mods_arrow", "menu_mods_page", "mods_list", "mods_buttons",
                                      "mods_xbox_buttons", "mods_footer", "mods_details_draw", "menu_mods_draw")),
        *(function(menu, f) for f in ("pc_menu_mods_active", "community_download_screen", "pc_menu_mods_buttons",
                                     "pc_menu_map_selection_active", "mod_row",
                                     "mod_row_place", "mod_at_place", "mods_screen_reset", "mods_toggle",
                                     "mods_move", "mods_save", "mods_scroll", "mods_direction")),
        function(read("source/interface/ui_widget.c"), "ui_widget_map_selection_active"),
        function(ui, "ui_widget_community_maps_active"), function(ui, "ui_widget_port_text_wrap"),
        function(ui, "ui_mouse_fit_button_targets"), function(ui, "ui_mouse_target_at"),
        "static void click_miss(void) { long index;",
        ui[miss:ui.index("ui_mouse_press(_gamepad_analog_button_a);", miss) + len("ui_mouse_press(_gamepad_analog_button_a);")],
        "}",
        "static void dispatch(struct widget_instance *widget, struct test_event *event, boolean *return_widget_deleted) {",
        ui[repeat:ui.index("/* port: a controller shortcut", repeat)], "}",
    ])
    if fault:
        code = mutated(code, *fault)
    return build("mods_menu", (("under_test.inc", code),
                               ("bmp_files.h", read("port/linux/game/bmp_files.h")),
                               ("bmp_files.c", read("port/linux/game/bmp_files.c")),
                               ("map_jpeg.h", read("port/linux/src/map_jpeg.h")),
                               ("map_jpeg.c", read("port/linux/src/map_jpeg.c")),
                               ("map_catalog.h", read("port/linux/src/map_catalog.h")),
                               ("map_repository.h", read("port/linux/src/map_repository.h")),
                               ("map_download.h", read("port/linux/src/map_download.h")),
                               ("map_share_community.h", read("port/linux/game/map_share_community.h").replace("../src/", "")),
                               ("community_maps.h", read("port/linux/game/community_maps.h")),
                               ("community_maps.c", read("port/linux/game/community_maps.c"))), ("community_maps.c", "bmp_files.c", "map_jpeg.c"))


@pytest.mark.parametrize("case", ["switch", "dispatch", "conflict", "targets", "back", "empty", "keyboard", "layouts", "cards", "pending", "art",
                                  "browser", "dialogs", "search", "navigation", "offline", "refresh", "versions", "controller",
                                  "hover", "priority", "footer", "catalogue-footer", "shortcuts", "default", "description", "previews", "download", "unlisted", "remove",
                                  "join-source", "join-map", "join-mismatch", "join-cancel", "warning"])
def test_mods_menu(case):
    status, output = run(mods_menu(), case)
    assert status == 0, output


def test_installation_needs_the_whole_file_digest():
    status, output = run(mods_menu(("listing->bytes == bytes && *digest && !strcmp(listing->digest, digest)",
                                    "listing->bytes == bytes")), "versions")
    assert status == CHECK_FAILED, output


def test_switch_detects_dropped_selection():
    status, output = run(mods_menu(("mods_menu.community = !mods_menu.community;",
                                   "mods_menu.community = !mods_menu.community; mods_screen.chosen = 0;")), "switch")
    assert status == CHECK_FAILED, output
