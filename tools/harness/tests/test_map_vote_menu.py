"""The ballot's live menu code with the client and renderer replaced by a fixture."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, enum_with, function, mutated, read, run, structure  # noqa: E402


def ballot(fault=None):
    vote = read("port/linux/game/menu_map_vote.c")
    network = read("port/linux/game/network_map_vote.h")
    menu = read("port/linux/game/menu_functions.c")
    mcc = constant(read("port/linux/game/mcc_maps.h"), "MCC_MAPS_FIRST_DISPLAY_INDEX")
    parts = [
        f"#define MCC_MAPS_FIRST_DISPLAY_INDEX {mcc}",
        enum_with(read("port/linux/src/p2p.h"), "P2P_LOBBY_MAP_INSTALLED"),
        enum_with(network, "NETWORK_MAP_VOTE_MAXIMUM_CHOICES"),
        enum_with(read("port/linux/game/menu_map_vote.h"), "MENU_THUMBNAIL_PREVIEW"),
        enum_with(read("port/linux/src/p2p.h"), "P2P_MAP_UNKNOWN"),
        enum_with(read("port/linux/game/menu_map_vote.h"), "MENU_MAP_GLYPH_WIDTH"),
        enum_with(read("port/linux/game/menu_map_vote.h"), "MENU_PANEL_CENTER"),
        structure(network, "network_map_vote_status"),
        structure(read("port/linux/game/menu_mods.h"), "mod_picture"),
        '#include "map_repository.h"',
        '#include "custom_edition_folders.h"',
        enum_with(read("port/linux/game/menu_map_vote.h"), "MENU_PREVIEW_BROWSER"),
        enum_with(read("port/linux/src/p2p.h"), "P2P_LISTING_MAP_SIZE"),
        "void menu_map_previews_dispose(short screen);",
        "void menu_map_vote_previews_update(struct network_map_vote_status const *status);",
        function(read("source/math/integer_math.c"), "set_rectangle2d"),
        function(read("source/math/integer_math.c"), "offset_rectangle2d"),
        function(vote, "vote_columns"), function(vote, "menu_map_vote_column"),
        function(vote, "menu_map_vote_bounds"), function(vote, "menu_map_vote_move"),
        function(vote, "vote_gametype"),
        menu[menu.index("#define MAP_VOTE_WINNER_MILLISECONDS"):menu.index("static void map_vote_begin(")],
    ]
    handlers = ["scenario_name", "menu_map_display_index", "browser_map_level", "browser_ce_preview", "lobby_browser_map_state",
                "focused_row", "focus_row", "map_vote_begin", "map_vote_new", "map_vote_lobby_check",
                "map_vote_open", "map_vote_update", "map_vote_focus", "pc_menu_map_vote_scroll"]
    code = [function(menu, name) for name in handlers]
    code.extend(function(vote, name) for name in ("menu_panel_join", "vote_join_panels", "vote_label", "vote_arrows", "menu_map_picture"))
    code.extend(function(vote, name) for name in ("menu_original_thumbnails", "thumbnail_bordered", "vote_original_picture"))
    code.extend([structure(vote, "thumbnail_stop"),
                 function(vote, "menu_panel_picture"), function(vote, "menu_map_thumbnail"), "#define menu_map_thumbnail record_thumbnail"])
    mods = read("port/linux/game/menu_mods.c")
    catalog = read("port/linux/src/map_catalog.c")
    code.extend(function(catalog, name) for name in ("lower", "map_catalog_compare"))
    code.extend(function(mods, name) for name in ("mods_picture_draw", "mods_card_picture_bounds", "mods_row_picture_bounds",
                                                 "mods_preview_bounds", "mods_picture_number"))
    code.append(function(read("port/linux/game/network_lobby.c"), "network_lobby_map_format"))
    code.append(vote[vote.index("static int vote_map_format("):vote.index("void menu_map_vote_choice(")])
    code.extend(function(vote, name) for name in ("menu_panel_map_glyph", "menu_panel_fade", "menu_map_vote_choice", "vote_line",
                                                 "menu_map_vote_details"))
    code.append(function(read("port/linux/game/menu_lobby.c"), "browser_map_label"))
    code.append("#undef menu_map_thumbnail")
    code.append(function(read("source/networking/network_game_manager.c"), "network_game_reset_for_next_round"))
    code = "\n".join(code)
    if fault:
        code = mutated(code, *fault)
    headers = tuple((name, read("port/linux/src/" + name)) for name in
                    ("map_catalog.h", "map_repository.h", "custom_edition_folders.h"))
    return build("map_vote_menu", headers + (("vote.h", "\n".join(parts)), ("handlers.h", code)))


@pytest.mark.parametrize("case", ["community", "servers", "glyphs", "bounds", "focus", "arrows", "connection", "session", "winner", "gametypes",
                                  "menu-clock", "pictures", "preview", "fade", "scroll", "original", "artwork", "thumbnail-style", "corners"])
def test_map_vote_menu(case):
    status, output = run(ballot(), case)
    assert status == 0, output


@pytest.mark.parametrize("case, original, broken", [
    ("servers", "strlen(map) < P2P_LISTING_MAP_SIZE", "strlen(map) <= P2P_LISTING_MAP_SIZE"),
    ("servers", "result.rgba && *entry->digest && !strcmp(result.digest, entry->digest)", "result.rgba"),
    ("community", "!map->shared_name && map->archived", "map->archived"),
    ("glyphs", "status->has_level_names ?", "TRUE ?"),
    ("glyphs", "if (status->count >= 6)\n\t\tmenu_panel_map_glyph", "if (status->count >= 5)\n\t\tmenu_panel_map_glyph"),
    ("glyphs", "if (glow)", "if (FALSE)"),
    ("menu-clock", "halo_server_mode() || !game_time_menu_scene()", "TRUE"),
    ("pictures", "if (format == P2P_MAP_MCC)", "if (FALSE)"),
    ("pictures", "index != NONE || custom_edition_level_name(map_name)", "index != NONE"),
    ("session", "status->session != map_vote_screen.session ||", ""),
    ("bounds", "item->visible = row < status->count;", "item->visible = TRUE;"),
    ("arrows", "if (grid && focused)", "if (focused)"),
    ("arrows", "title_scale, MENU_BLUE, FALSE, focused", "title_scale, MENU_BLUE, FALSE, TRUE"),
    ("connection", "menu_map_thumbnail(level, box, style, join ? join->y0 : 0, join ? join->y1 : 0)",
     "menu_map_thumbnail(level, box, style, join ? join->y0 : 0, 0)"),
    ("connection", "panel->x0 + 3, card.y1 - 2", "panel->x0 + 2, card.y1 - 2"),
    ("connection", "card.y1 == panel->y1 ? 12 : 2", "card.y1 == panel->y1 ? 12 : 3"),
    ("fade", "{.35f,255}", "{.4f,255}"),
    ("corners", "1.7859f, 2.9002f", "2.2f, 3.4f"),
    ("corners", "1.7859f, 2.9002f", "1.4f, 2.5f"),
    ("artwork", "source.x0 += (w - crop) / 2;", "source.x0 = 0;"),
    ("thumbnail-style", "picture.y0 += 7;", "picture.y0 -= 1;"),
    ("original", "offset_rectangle2d(&bounds, width + 1, 0);", "offset_rectangle2d(&bounds, width, 0);"),
])
def test_vote_negative_control(case, original, broken):
    status, output = run(ballot((original, broken)), case)
    assert status == CHECK_FAILED, output
