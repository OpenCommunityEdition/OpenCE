"""Android mouse capture from window creation through menus and F12."""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, function, read, run  # noqa: E402


def test_android_mouse_capture():
    platform = read("port/linux/src/sdl_platform.c")
    # Android uses the GL window, after the Metal implementation.
    video = function(platform[platform.rindex("BOOL platform_video_initialize("):], "platform_video_initialize")
    events = function(platform, "platform_pump_events")
    f12 = events.index("if (event.key.down && !event.key.repeat && event.key.scancode == SDL_SCANCODE_F12)")
    code = "\n".join((
        function(platform, "platform_mouse_capture"),
        "static BOOL start_window(void)\n{",
        video[video.rindex("#ifndef HALO_ANDROID"):],
        function(platform[platform.rindex("void platform_ui_pointer_set_active("):], "platform_ui_pointer_set_active"),
        "static void press_f12(void)\n{",
        events[f12:events.index("break;", f12)],
        "}",
    ))
    status, output = run(build("android_mouse_capture", (("under_test.inc", code),)), "capture")
    assert status == 0, output
