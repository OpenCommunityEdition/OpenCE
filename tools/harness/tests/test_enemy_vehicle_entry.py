"""Enemy vehicle entry through the shared seat check and the host's round settings."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, constant, enum_with, function, read, run


def test_enemy_vehicle_entry_requires_the_current_network_version():
    limits = read("port/linux/include/halo_port_limits.h")
    current = constant(limits, "HALO_PORT_NETWORK_VERSION")
    assert current >= 45
    assert constant(limits, "HALO_PORT_NETWORK_VERSION_OLDEST") == current
    assert constant(limits, "HALO_PORT_NETWORK_VERSION_OLDEST_MCC") == current


def test_enemy_vehicle_entry():
    engine = read("source/game/game_engine.h")
    object_types = read("source/objects/object_types.h")
    enums = "\n".join((
        enum_with(engine, "_game_variant_vehicle_riding_bit"),
        enum_with(engine, "game_engine_none = 0"),
        enum_with(read("source/game/game.h"), "_game_connection_local = 0"),
        enum_with(read("source/networking/network_game_manager.h"), "_network_game_enemy_vehicle_entry_bit"),
        enum_with(object_types, "_object_mask_unit"),
    ))
    network = read("port/linux/game/network_coop.c")
    code = "\n".join((
        function(network, "network_game_port_enemy_vehicle_entry_start"),
        function(network, "network_game_port_enemy_vehicle_entry"),
        function(read("source/units/units.c"), "unit_can_enter_seat"),
    ))
    status, output = run(build("enemy_vehicle_entry", (("enums.inc", enums), ("under_test.inc", code))), "")
    assert status == 0, output
