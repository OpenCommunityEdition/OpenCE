"""Run the desktop updater and invite entry points without a network or user account."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


@pytest.mark.parametrize("case", ["standalone", "managed"])
def test_desktop_services(case):
    source = []
    for file, names in [
        ("updater", ["updater_start", "updater_server_check", "updater_server_install", "updater_server_install_start"]),
        ("p2p", ["p2p_register_url_scheme", "handoff_key"]),
        ("p2p_signal", ["brokers_list"]),
    ]:
        text = read("port/linux/src/" + file + ".c")
        source.extend(function(text, name) for name in names)
    status, output = run(build("recomplauncher", (("services.inc", "\n".join(source)),)), case)
    assert status == 0, output
