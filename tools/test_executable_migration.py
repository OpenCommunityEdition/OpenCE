"""Run an old shortcut against the two files a desktop update installs."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import pytest

from tools import ci_build, symbolize_crash
from tools.harness import constant, function, read


ROOT = Path(__file__).resolve().parents[1]
WINDOWS = sys.platform == "win32"


@pytest.mark.parametrize("platform,game,legacy", [
    ("windows", "OpenCE.exe", "halo.exe"),
    ("linux", "opence", "halo"),
])
def test_desktop_release_contains_both_entry_points(platform, game, legacy):
    files = {Path(name).name for name in ci_build.OUTPUTS[platform]}
    assert {game, legacy} <= files


@pytest.mark.parametrize("config", ["debug", "release"])
def test_desktop_package(config):
    platform = "windows" if WINDOWS else "linux"
    folder = ROOT / "dist" / f"halo-{platform}-{config}"
    if not folder.is_dir():
        pytest.skip("needs the staged desktop build")
    files = {path.name for path in folder.iterdir() if path.is_file()}
    assert len(files) <= constant(read("port/linux/src/updater.c"), "MAXIMUM_UPDATE_FILES")
    assert not {"config.toml", "saves", "maps"} & {path.name for path in folder.iterdir()}
    manifest = folder / "recomplauncher.json"
    assert manifest.read_bytes() == (ROOT / manifest.name).read_bytes()
    data = json.loads(manifest.read_text(encoding="utf-8"))
    game = "OpenCE.exe" if WINDOWS else "opence"
    assert "saves" not in data
    for action in (data["prepare"], data["start"]):
        assert set(action["program"]) & files == {game}
        assert "HALO_NET_BROKERS_FILE" not in {name.upper() for name in action.get("env", {})}
    assert ("halo.exe" if WINDOWS else "halo") in files
    if not WINDOWS:
        for name in (game, "halo", "halo-server"):
            assert os.access(folder / name, os.X_OK)


@pytest.mark.parametrize("image", ["halo.exe", "OpenCE.exe"])
def test_crash_log_image_base(image):
    assert symbolize_crash.BASE.search(f"crash: {image} at 0x1A4000, build 1").group(1) == "1A4000"


@pytest.fixture
def install(tmp_path):
    if sys.platform not in ("win32", "linux") or not shutil.which("clang"):
        pytest.skip("needs desktop clang")
    folder = tmp_path / "OpenCE install"
    folder.mkdir()
    old = folder / ("halo.exe" if WINDOWS else "halo")
    game = folder / ("OpenCE.exe" if WINDOWS else "opence")
    source = ROOT / ("port/windows/legacy_launcher.c" if WINDOWS else "port/linux/legacy_launcher.c")
    # The destination records exactly what reached main, including any
    # empty arguments. It reads a relative file from the caller's folder.
    child = tmp_path / "child.c"
    child.write_text(r'''
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    int i;
    FILE *file = fopen("marker", "r");
    if (!file || !getenv("HALO_SAVE_ROOT")) return 1;
    printf("%c %s\n", fgetc(file), getenv("HALO_SAVE_ROOT"));
    for (i = 1; i < argc; i++) puts(argv[i]);
    return 37;
}
''')
    for path, exe in ((source, old), (child, game)):
        flags = ["--target=i686-pc-windows-msvc", "-lkernel32"] if WINDOWS else []
        subprocess.run(["clang", *flags, str(path), "-o", str(exe)], cwd=tmp_path, check=True)
    (tmp_path / "marker").write_text("X")
    moved = folder.rename(tmp_path / "Moved game")
    return moved / old.name, moved / game.name


def test_old_shortcut(install, tmp_path):
    old, game = install
    if not WINDOWS:
        # The previous Linux updater gave every newly added file mode 0644.
        game.chmod(0o644)
    args = ["--server", "--config", "profile one", "", 'say "hi"', "end\\", "halo://join/abc"]
    env = dict(os.environ, HALO_SAVE_ROOT="existing saves")
    result = subprocess.run([str(old), *args], cwd=tmp_path, env=env, capture_output=True, text=True, timeout=10)
    assert result.returncode == 37, result.stderr
    assert result.stdout.splitlines() == ["X existing saves", *args]
    assert os.access(game, os.X_OK)


def test_missing_game(install, tmp_path):
    old, game = install
    # A copy in the working directory must never be launched.
    game.rename(tmp_path / game.name)
    result = subprocess.run([str(old)], cwd=tmp_path, capture_output=True, timeout=10,
                            env=dict(os.environ, HALO_SAVE_ROOT="existing saves"))
    assert result.returncode not in (0, 37)


@pytest.mark.skipif(WINDOWS, reason="legacy Linux update modes")
def test_launcher_never_changes_link_target_permissions(install, tmp_path):
    old, game = install
    target = game.rename(tmp_path / "unrelated")
    target.chmod(0o644)
    game.symlink_to(target)
    assert subprocess.run([str(old)], cwd=tmp_path, timeout=10).returncode != 0
    assert target.stat().st_mode & 0o777 == 0o644
    game.unlink()
    game.symlink_to(old)
    assert subprocess.run([str(old)], cwd=tmp_path, timeout=10).returncode != 0


def updater_source(windows):
    """Stage files locally in place of downloading a release."""
    updater = read("port/linux/src/updater.c")
    files = read("port/windows/src/win32_update.c" if windows else "port/linux/src/posix_update.c")
    return "\n".join([
        r'''
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#define SDL_strcasecmp _stricmp
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#define SDL_strcasecmp strcasecmp
#endif
#define HALO_BUILD_FLAVOR "release"
#define platform_log(...) ((void)0)
#define updater_download_zip(...) 1
#define updater_download_zip_quietly(...) 1
static const char updater_directory[] = ".";
static int SDL_GetPathInfo(const char *path, void *unused)
{
    struct stat info;
    return stat(path, &info) == 0;
}
''',
        updater[updater.index("#define UPDATE_REPOSITORY"):updater.index("#define MAXIMUM_CHECK_SIZE")],
        function(files, "wide_from_utf8") if windows else "",
        *(function(files, name) for name in ("update_replace_file", "update_delete_file",
                                              "update_make_directory", "update_launch")),
        *(function(updater, name) for name in ("updater_path", "updater_partial_path",
                                               "updater_put_back", "updater_replace_files")),
        r'''
static int updater_unpack(const char *zip, char names[][256], int *count, char *error, size_t size)
{
    strcpy(names[0], UPDATE_GAME);
    strcpy(names[1], UPDATE_LAUNCHER);
    strcpy(names[2], "recomplauncher.json");
    *count = 3;
    return 1;
}
''',
        function(updater, "updater_install"),
        function(updater, "zip_name_allowed"),
        function(updater, "updater_clean_up"),
        read("tools/fixtures/executable_migration.c"),
    ])


@pytest.mark.skipif(sys.platform not in ("linux", "win32") or not shutil.which("clang"),
                    reason="needs desktop clang")
def test_updater_rollback(tmp_path):
    source = tmp_path / "update.c"
    source.write_text(updater_source(WINDOWS), encoding="utf-8")
    exe = tmp_path / ("migration.exe" if WINDOWS else "migration")
    flags = ["--target=i686-pc-windows-msvc", "-lkernel32"] if WINDOWS else []
    subprocess.run(["clang", *flags, str(source), "-o", str(exe)], cwd=tmp_path, check=True)
    subprocess.run([str(exe)], cwd=tmp_path, check=True, timeout=15)
