"""An Android audio stream owns its performance hint for the lifetime of its callback thread."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run, structure


@pytest.mark.parametrize("case", ["playing", "unused", "unavailable"])
def test_stream_shutdown(case):
    host = read("port/android/host/host_sdl.c")
    program = build("android_audio_hint", (
        ("binding.inc", structure(host, "audio_binding")),
        ("under_test.inc", function(host, "audio_thread")),
    ))
    status, output = run(program, case)
    assert status == 0, output
