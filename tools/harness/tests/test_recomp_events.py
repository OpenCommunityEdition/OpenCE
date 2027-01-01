"""A local launcher reads the native event stream without an account or game data."""

import json
import os
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


@pytest.mark.parametrize("android", [False, True] if os.name != "nt" else [False])
def test_session(android, tmp_path):
    service = read("port/linux/src/posix_recomp_events.c")
    header = read("port/linux/src/recomp_events.h")
    exe = build("recomp_events", (("service.inc", service), ("recomp_events.h", header),
                                  ("platform.inc", "#define __ANDROID__ 1" if android else "")))
    status, output = run(exe, "android" if android else "desktop", tmp_path)
    assert status == 0, output
    lines = output.splitlines()
    if android:
        assert lines.pop(0) == "test-key"
    hello = {"t": "hello", "game": "opence", "console": "xbox", "sdk": "opence",
             "memory": False, "version": "1.2.3a"}
    expected = [hello, {"t": "save_loaded", "frame": 1},
                {"t": "event", "name": "mission_01", "frame": 2},
                {"t": "lboard", "id": 1, "value": 60033, "frame": 2}]
    if not android:
        expected.append(hello)
    expected.extend([{"t": "casual", "reason": "modified"},
                     {"t": "event", "name": "mission_10", "frame": 3}])
    assert [json.loads(line) for line in lines] == expected


def test_partial_writes():
    service = read("port/linux/src/posix_recomp_events.c")
    for name, statement in (("open_channel", "channel.connected = 1; return 1;"),
                            ("drain_channel", "return 1;"), ("write_channel", "return test_write(bytes, size);")):
        original = function(service, name)
        service = service.replace(original, original.split("{", 1)[0] + "{" + statement + "}")
    service = service.replace("CloseHandle(channel.pipe);", "(void)0;").replace("close(channel.socket);", "(void)0;")
    exe = build("recomp_writes", (("faults.inc", service), ("recomp_events.h", read("port/linux/src/recomp_events.h"))))
    status, output = run(exe, "interrupted")
    assert status == 0, output
    hello, first, second = map(json.loads, output.splitlines())
    assert hello["t"] == "hello"
    assert [(line["t"], line["id"], line["value"]) for line in (first, second)] == [
        ("lboard", 5, 900), ("lboard", 5, 300)]
