"""OpenCE asks NVIDIA's driver for threading, and DXGI's presents, only during its startup."""
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]


@pytest.mark.skipif(not shutil.which("clang"), reason="needs clang")
@pytest.mark.parametrize("windows", [False, True])
def test_driver_policy(tmp_path, windows):
    exe = tmp_path / ("threading.exe" if sys.platform == "win32" else "threading")
    flags = ["--target=i686-pc-windows-msvc"] if sys.platform == "win32" else []
    # SDL calls are implemented by the fixture on both hosts.
    (tmp_path / "SDL3").mkdir()
    (tmp_path / "SDL3/SDL.h").touch()
    config = (ROOT / "port/linux/src/port_config.c").read_text(encoding="utf-8")
    table = config[config.index("enum config_type"):config.index("#define NUMBER_OF_CONFIG_SETTINGS")]
    (tmp_path / "settings.inc").write_text(table, encoding="utf-8")
    if windows:
        flags.append("-DTEST_WINDOWS")
    subprocess.run(["clang", *flags, "-I", tmp_path, "-std=gnu89", "-I", ROOT / "port/linux/src",
                    ROOT / "tools/fixtures/driver_threading.c", "-o", exe], cwd=tmp_path, check=True)
    cases = ["server", "headless", "on", "auto", "invalid", "unsupported", "amd", "no-context",
             "denied", "cleanup"]
    cases += ["busy", "windows-hdr", "game-hdr", "hdr-without-window", "dxgi",
              "driver-present"] if windows else ["inherited-on", "inherited-off"]
    for case in cases:
        subprocess.run([exe, case], cwd=tmp_path, check=True, timeout=10)


@pytest.mark.skipif(sys.platform != "win32" or not shutil.which("clang"), reason="needs Windows clang")
def test_preserve_nvidia_profiles(tmp_path):
    exe = tmp_path / "profile.exe"
    subprocess.run(["clang", "--target=i686-pc-windows-msvc", "-std=gnu89",
                    "-D_CRT_SECURE_NO_WARNINGS", "-I", ROOT / "port/linux/src",
                    ROOT / "tools/fixtures/threading_profile.c", "-o", exe,
                    "-ladvapi32", "-lbcrypt"], cwd=tmp_path, check=True)
    subprocess.run([exe], cwd=tmp_path, check=True, timeout=10)
