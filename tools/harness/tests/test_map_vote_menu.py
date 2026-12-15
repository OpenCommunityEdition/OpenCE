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
        enum_with(network, "NETWORK_MAP_VOTE_MAXIMUM_CHOICES"),
        structure(network, "network_map_vote_status"),
        function(read("source/math/integer_math.c"), "set_rectangle2d"),
        function(read("source/math/integer_math.c"), "offset_rectangle2d"),
        function(vote, "vote_columns"), function(vote, "menu_map_vote_column"),
        function(vote, "menu_map_vote_bounds"), function(vote, "menu_map_vote_move"),
        function(vote, "vote_gametype"),
        menu[menu.index("#define MAP_VOTE_WINNER_MILLISECONDS"):menu.index("static void map_vote_begin(")],
    ]
    handlers = ["scenario_name", "menu_map_display_index", "focused_row", "focus_row",
                "map_vote_begin", "map_vote_new", "map_vote_lobby_check",
                "map_vote_open", "map_vote_update"]
    code = [function(menu, name) for name in handlers]
    code.extend(function(vote, name) for name in ("vote_join_panels", "vote_label", "vote_arrows", "menu_map_picture"))
    code.append(function(read("source/networking/network_game_manager.c"), "network_game_reset_for_next_round"))
    code = "\n".join(code)
    if fault:
        code = mutated(code, *fault)
    return build("map_vote_menu", (("vote.h", "\n".join(parts)), ("handlers.h", code)))


@pytest.mark.parametrize("case", ["bounds", "focus", "arrows", "connection", "session", "winner", "gametypes",
                                  "menu-clock", "pictures"])
def test_map_vote_menu(case):
    status, output = run(ballot(), case)
    assert status == 0, output


@pytest.mark.parametrize("case, original, broken", [
    ("menu-clock", "halo_server_mode() || !game_time_menu_scene()", "TRUE"),
    ("pictures", "index != NONE || custom_edition_level_name(map_name)", "index != NONE"),
    ("session", "status->session != map_vote_screen.session ||", ""),
    ("bounds", "item->visible = row < status->count;", "item->visible = TRUE;"),
])
def test_vote_negative_control(case, original, broken):
    status, output = run(ballot((original, broken)), case)
    assert status == CHECK_FAILED, output
