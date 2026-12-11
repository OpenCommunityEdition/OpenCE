"""A Custom Edition host's Restart Game starts the same map with the same gametype, not with none (as co-op)."""

import re
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run, structure  # noqa: E402


def generated(fault=None):
    session = read("port/linux/game/custom_edition_menu_session.inl")
    engine = read("source/game/game_engine.c")
    player_ui = read("source/interface/player_ui.c")
    server = read("source/networking/network_server_manager.c")
    restart = function(session, "pc_menu_restart_game")
    setup = function(server, "network_game_server_setup_game_from_playlist")
    if fault == "reselect-map":
        setup = mutated(setup, "if (!pc_menu_restart_game_pending(server))", "")
    elif fault:
        restart = mutated(restart, fault, "")
    code = "\n".join((
        structure(engine, "game_engine_stage"),
        "static struct game_engine_stage global_stage;",
        "static struct game_variant_options player_ui_multiplayer_options;",
        re.search(r"^static struct\n\{.*?^\} ce_new_game;", session, re.M | re.S).group(0),
        *(function(engine, name) for name in (
            "game_engine_override_map_name", "game_engine_override_game_variant", "game_engine_get_current_stage")),
        *(function(player_ui, name) for name in (
            "player_ui_set_game_variant", "player_ui_set_game_variant_options", "player_ui_get_game_variant_options",
            "player_ui_game_variant_specified")),
        function(server, "network_game_server_variant_options"),
        restart,
        function(session, "pc_menu_restart_game_pending"),
        setup,
        function(session, "pc_menu_new_game_apply"),
        function(read("source/interface/ui_widget.c"), "network_game_reset_to_pregame_ui"),
    ))
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", ["restart", "map-elsewhere", "gametype-elsewhere", "client", "mcc", "over", "same-name", "ordinary-round", "split-restart", "split-postgame"])
def test_restart(case):
    status, output = run(build("ce_restart_game", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("fault, case", [
    ("reselect-map", "same-name"),
    ("\tgame_engine_override_game_variant(&game->variant);\n", "restart"),
    ("\tgame_engine_override_map_name(game->map.name);\n", "map-elsewhere"),
    ("\tplayer_ui_set_game_variant_options(&game->variant_options);\n", "gametype-elsewhere"),
])
def test_negative_control(fault, case):
    status, output = run(build("ce_restart_game", generated(fault)), case)
    assert status == CHECK_FAILED, output
