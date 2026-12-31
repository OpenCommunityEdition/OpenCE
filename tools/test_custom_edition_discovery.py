"""Desktop Custom Edition discovery with real settings and temporary installations."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import pytest

from harness import function

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "port/linux/src"
WINDOWS = sys.platform == "win32"


@pytest.fixture(scope="module")
def discovery(tmp_path_factory):
    cc = shutil.which("clang")
    if not cc:
        pytest.skip("needs clang")
    work = tmp_path_factory.mktemp("ce-install")
    for name in ("port_config.c", "port_config.h"):
        shutil.copy(SRC / name, work)
    shutil.copy(ROOT / "port/linux/include/halo_decal_projection.h", work)
    (work / "platform.h").write_text("void platform_log(const char *, ...);\n")
    (work / "SDL3").mkdir()
    (work / "SDL3/SDL.h").write_text("""
typedef struct { int size, modify_time; } SDL_PathInfo;
#define SDL_GetPathInfo(path, info) 0
#define SDL_GetBasePath() ""
""")
    if WINDOWS:
        (work / "pthread.h").write_text("""
typedef int pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER 0
#define pthread_mutex_lock(p)
#define pthread_mutex_unlock(p)
""")
    source = (SRC / "xbox_files.c").read_text()
    first = function(source, "custom_edition_child")
    last = function(source, "platform_custom_edition_root")
    driver = r'''
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "posix.h"
#include "port_config.h"
#define MAX_PATH 260
void platform_log(const char *format, ...) {}
int recomplauncher_preparing(void) { return 0; }
int recomplauncher_managed(void) { return getenv("TEST_MANAGED") != NULL; }
void recomplauncher_start(void) { }
int posix_command_line_argument(int index, char *text, posix_ulong size) { return 0; }
#ifdef _WIN32
int win32_custom_edition_root(int view, char *path, unsigned long size)
{
    const char *value = getenv(view == 32 ? "CE_REG32" : "CE_REG64");
    return value && snprintf(path, size, "%s", value) < (int)size;
}
#endif
'''
    driver += function(source, "trim_separators") + "\n" + source[source.index(first):source.index(last)] + last
    driver += r'''
int main(int argc, char **argv)
{
    char text[1024];
    if (argc == 3)
    {
        if (!strcmp(argv[2], "enable") && !config_write_boolean(argv[1], 1))
            return 1;
        puts(config_boolean(argv[1]) ? "true" : "false");
        return 0;
    }
    if (argc == 2 && (!config_text(argv[1], text, sizeof(text)) || strcmp(text, config_string(argv[1]))))
        return 1;
    puts(argc == 2 ? config_string(argv[1]) : platform_custom_edition_root());
    return 0;
}
'''
    (work / "driver.c").write_text(driver)
    exe = work / ("detect.exe" if WINDOWS else "detect")
    files = ROOT / "port/windows/src/win32_files.c" if WINDOWS else SRC / "posix_files.c"
    flags = ["--target=i686-pc-windows-msvc", "-fuse-ld=lld", "-D_CRT_SECURE_NO_WARNINGS"] if WINDOWS else ["-pthread"]
    toml = ROOT / "port/third_party/tomlc17"
    # Use config's stdio reads and writes in place of SDL.
    subprocess.run([cc, *flags, "-DHALO_ARM64_GUEST", "-I", work, "-I", SRC, "-I", toml,
                    work / "driver.c", work / "port_config.c", files, toml / "tomlc17.c", "-o", exe], check=True)
    return exe


@pytest.mark.parametrize("name, pin", [
    ("vsync", {"HALO_NO_VSYNC": "1"}),
    ("interpolation", {"HALO_INTERPOLATION": "0"}),
    ("high_res_hud", {"HALO_HIGH_RES_HUD": "0"}),
    ("high_res_text", {"HALO_HIGH_RES_TEXT": "0"}),
])
def test_launcher_display_settings(discovery, tmp_path, name, pin):
    manifest = json.loads((ROOT / "recomplauncher.json").read_text(encoding="utf-8"))
    setting = next(item for item in manifest["settings"] if item["id"] == name)
    key = f"display/{name}"
    config = tmp_path / "config.toml"
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("HALO_")}
    env["TEST_MANAGED"] = "1"

    def launch(action="read", **extra):
        return subprocess.check_output([discovery, f"display.{name}", action], cwd=tmp_path,
                                       env={**env, **extra}, text=True).strip()

    assert launch() == setting["defaults"][key] == "true"
    on, off = [choice["set"] for choice in setting["choices"]]
    assert on == {key: "true"} and off == {key: "false"}
    other = "future_option = 7  # keep this setting"
    config.write_text(f"[display]\n{other}\n{name} = {off[key]}\n")
    assert launch() == "false"
    assert launch("enable") == "true"
    assert launch(**pin) == "false"
    assert launch() == "true"
    assert other in config.read_text()


def test_managed_paths(discovery, tmp_path):
    config = tmp_path / "config.toml"
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("HALO_")}
    env.update(HALO_CONFIG_FILE=str(config), HALO_GPU_DUMP_SHADERS="outside")
    config.write_text("[paths]\nmcc_maps = 'outside'\n[debug]\ntexture_dump_directory = 'outside'\n"
                      "[server]\nstatus_file = 'outside'\n")

    def read(name, **extra):
        return subprocess.check_output([discovery, name], cwd=tmp_path, env={**env, **extra}, text=True).strip()

    for key, expected in (("debug.gpu_dump_shaders", "./logs"), ("debug.texture_dump_directory", "./logs"),
                          ("server.status_file", "./logs/status.json"), ("paths.mcc_maps", "")):
        assert read(key, TEST_MANAGED="1") == expected
        assert read(key) == "outside"
    assert read("debug.screenshot_directory", TEST_MANAGED="1") == ""


def test_mcc_maps_setting(discovery, tmp_path):
    config = tmp_path / "config.toml"
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("HALO_")}
    env["HALO_CONFIG_FILE"] = str(config)

    def read():
        return subprocess.check_output([discovery, "paths.mcc_maps"], cwd=tmp_path, env=env, text=True).strip()

    assert read() == ""
    assert 'mcc_maps = ""' in config.read_text()
    config.write_text("[paths]\nmcc_maps = 'Shared Library'\n")
    assert read() == "Shared Library"
    env["HALO_MCC_MAPS_ROOT"] = "Server Library"
    assert read() == "Server Library"
    assert "Server Library" not in config.read_text()


@pytest.fixture
def detect(discovery, tmp_path):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("HALO_", "CE_REG"))}
    env.update(HALO_CONFIG_FILE=str(tmp_path / "config.toml"), HOME=str(tmp_path),
               WINEPREFIX=str(tmp_path / "prefix"), ProgramFiles=str(tmp_path / "programs"))
    env["ProgramFiles(x86)"] = str(tmp_path / "programs")
    env["ProgramW6432"] = str(tmp_path / "programs")

    def run(**changes):
        result = subprocess.run([discovery], cwd=tmp_path, env={**env, **changes},
                                capture_output=True, text=True, check=True)
        value = result.stdout.strip()
        return Path(value) if value else None
    return run


def install(root):
    (root / "MaPs").mkdir(parents=True)
    (root / "HaloCE.exe").touch()
    return root


@pytest.fixture
def standard_install(tmp_path):
    programs = tmp_path / "programs" if WINDOWS else tmp_path / "prefix/drive_c/Program Files (x86)"
    return install(programs / "Microsoft Games/Halo Custom Edition")


def test_discovery_and_overrides(tmp_path, standard_install, detect):
    assert detect() == standard_install
    assert detect(HALO_CUSTOM_EDITION_DISCOVERY="false") is None
    assert detect(HALO_CUSTOM_EDITION="0") is None
    assert detect(HALO_CUSTOM_EDITION_ROOT=str(tmp_path / "missing")) is None
    manual = tmp_path / "manual"
    (manual / "maps").mkdir(parents=True)
    assert detect(HALO_CUSTOM_EDITION_ROOT=str(manual)) == manual
    assert detect(HALO_CUSTOM_EDITION_ROOT=str(manual), HALO_CUSTOM_EDITION_DISCOVERY="0") == manual


def test_missing_install(detect):
    assert detect() is None


def test_retail_and_invalid_install(standard_install, detect):
    (standard_install / "HaloCE.exe").rename(standard_install / "halo.exe")
    assert detect() is None
    (standard_install / "HaloCE.exe").mkdir()
    assert detect() is None
    (standard_install / "HaloCE.exe").rmdir()
    (standard_install / "HaloCE.exe").touch()
    (standard_install / "MaPs").rmdir()
    (standard_install / "MaPs").touch()
    assert detect() is None


@pytest.mark.parametrize("initial", [None, "", "[game]\ncustom_edition = true\n", '[paths]\ncustom_edition = ""\n'])
def test_discovery_defaults_on(tmp_path, standard_install, detect, initial):
    config = tmp_path / "config.toml"
    if initial is not None:
        config.write_text(initial)
    assert detect() == standard_install
    assert config.read_text().count("custom_edition_discovery = true") == 1
    assert detect(HALO_CUSTOM_EDITION_DISCOVERY="0") is None
    assert detect() == standard_install


def test_discovery_when_config_cannot_be_completed(tmp_path, standard_install, detect):
    config = tmp_path / "config.toml"
    initial = "[game]\ncustom_edition = true\ninvalid =\n"
    config.write_text(initial)
    assert detect() == standard_install
    assert config.read_text() == initial


@pytest.mark.parametrize("enabled", [False, True])
def test_explicit_discovery_setting(tmp_path, standard_install, detect, enabled):
    config = tmp_path / "config.toml"
    setting = f"custom_edition_discovery = {str(enabled).lower()}"
    config.write_text(f"[game]\n{setting}\n")
    assert detect() == (standard_install if enabled else None)
    assert detect(HALO_CUSTOM_EDITION_DISCOVERY="0" if enabled else "1") == (None if enabled else standard_install)
    assert detect() == (standard_install if enabled else None)
    assert config.read_text().count(setting) == 1


@pytest.mark.skipif(not WINDOWS, reason="Windows registry views")
def test_registry_order(tmp_path, standard_install, detect):
    first = tmp_path / "custom location"
    second = install(tmp_path / "other")
    values = dict(CE_REG32=str(first), CE_REG64=str(second))
    assert detect(**values) == second
    install(first)
    assert detect(**values) == first
    assert detect(CE_REG32=first.name) == standard_install


@pytest.mark.skipif(WINDOWS, reason="Wine prefixes")
def test_wine_prefixes(tmp_path, detect):
    default = install(tmp_path / ".wine/drive_c/program files/Microsoft Games/Halo Custom Edition")
    assert detect() == default
    custom = install(tmp_path / "prefix/drive_c/Program Files/microsoft games/halo custom edition")
    assert detect() == custom
