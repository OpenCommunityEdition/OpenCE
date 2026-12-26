"""Destroy the desktop GL context and window on exit so SDL restores the display's desktop mode."""
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run  # noqa: E402

CASES = ["shutdown", "no-context", "other-thread", "no-window"]
CONTROLS = {
    "skip-window": ("\tSDL_DestroyWindow(platform_window);\n", "", "shutdown"),
    "skip-context": ("\t\tSDL_GL_DestroyContext(platform_gl_context);\n", "", "shutdown"),
    "skip-thread-check": ("if (!platform_window || SDL_GetCurrentThreadID() != platform_event_thread)",
                          "if (!platform_window || SDL_GetCurrentThreadID() == platform_event_thread)",
                          "other-thread"),
}


def generated(control=None):
    code = function(read("port/linux/src/sdl_platform.c"), "platform_video_shutdown")
    if control:
        before, after, _ = CONTROLS[control]
        code = mutated(code, before, after)
    return (("under_test.inc", code),)


@pytest.mark.parametrize("case", CASES)
def test_video_shutdown(case):
    status, output = run(build("video_shutdown", generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", CONTROLS)
def test_negative_control(control):
    status, output = run(build("video_shutdown", generated(control)), CONTROLS[control][2])
    assert status == CHECK_FAILED, f"{control} escaped its check: {output}"


def test_shutdown_registered_at_window_creation():
    init = function(read("port/linux/src/sdl_platform.c"), "platform_video_initialize")
    thread_pos = init.index("platform_event_thread = SDL_GetCurrentThreadID();")
    atexit_pos = init.index("atexit(platform_video_shutdown)")
    mode_pos = init.index("platform_fullscreen_kind_apply();")
    context_pos = init.index("SDL_GL_CreateContext(platform_window)")
    assert thread_pos < mode_pos
    assert atexit_pos < mode_pos < context_pos
