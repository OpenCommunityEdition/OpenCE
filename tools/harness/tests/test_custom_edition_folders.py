"""Custom Edition's local filenames, network versions and downloaded script rules."""

import subprocess
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import ROOT, build, function, read, run  # noqa: E402


def folder_tool():
    cache = read("port/linux/game/custom_edition_cache.c")
    files = read("port/linux/game/map_share_files.c")
    share = read("port/linux/game/map_share.c")
    maps = read("port/linux/game/custom_edition_maps.c")
    code = "\n".join([
        *(function(files, name) for name in ("hex_digit", "map_share_name_hashed", "map_share_name_base_length",
                                               "name_device", "map_share_name_safe")),
        function(maps, "stock_map_index"), function(maps, "custom_edition_maps_download_name"),
        *(function(cache, name) for name in (
            "maps_folder", "maps_folder_has", "custom_edition_map_folders", "custom_edition_map_paths_forget",
            "map_version_matches", "map_in_subfolder", "map_by_name", "hashed_map_matches", "map_by_hash",
            "custom_edition_map_find_version", "custom_edition_download_available")),
        *(function(share, name) for name in ("downloaded_maps_list_path", "downloaded_maps_file_name",
                                             "downloaded_maps_list_contains", "downloaded_maps_listed",
                                             "downloaded_maps_append", "downloaded_maps_mark", "map_share_preserve_download")),
        function(files, "rename_beside"),
        function(cache, "join_map_message"),
        function(cache, "custom_edition_level_name"),
        function(read("source/networking/network_client_manager.c"), "network_game_client_map_name_is_valid"),
    ])
    platform = "port/windows/src/win32_files.c" if sys.platform == "win32" else "port/linux/src/posix_files.c"
    return build("custom_edition_folders", (("under_test.inc", code), ("posix.h", read("port/linux/src/posix.h")),
                 ("custom_edition_folders.h", read("port/linux/src/custom_edition_folders.h"))),
                 (str(ROOT / "port/linux/src/custom_edition_folders.c"), str(ROOT / platform)))


@pytest.mark.parametrize("case", ["precedence", "versions", "restrictions", "rename", "read-only", "rescan", "limits", "links",
                                  "download", "lobby"])
def test_folder(case, tmp_path):
    for folder in ("Zulu", "Alpha Pack", "Alpha Pack/Nested", "z" * 63, "a" * 64):
        (tmp_path / folder).mkdir()
    for file in ("Zulu/arena.map", "Alpha Pack/arena.map", "Alpha Pack/loc.map", "Alpha Pack/Nested/deep.map",
                 "Alpha Pack/other_00000004.map", "Alpha Pack/other_00000009.map",
                 "z" * 63 + "/valid.map", "a" * 64 + "/wide.map",
                 "Zulu/" + "m" * 51 + ".map", "Zulu/" + "x" * 52 + ".map"):
        (tmp_path / file).touch()
    if case == "links":
        if sys.platform == "win32":
            subprocess.run(["cmd", "/c", "mklink", "/J", "Alias", "Zulu"], cwd=tmp_path, check=True)
        else:
            (tmp_path / "Alias").symlink_to(tmp_path / "Zulu", target_is_directory=True)
            (tmp_path / "Zulu/alias.map").symlink_to(tmp_path / "Zulu/arena.map")
    (tmp_path / "downloaded_maps.txt").write_text("arena.map\nother_12345678.map")
    status, output = run(folder_tool(), case, cwd=tmp_path)
    assert status == 0, output
    if case == "restrictions":
        assert "sorted.map" in (tmp_path / "downloaded_maps.txt").read_text()
        assert (tmp_path / "Zulu/downloaded_maps.txt").read_text() == "sorted.map\n"
        status, output = run(folder_tool(), "relocated", cwd=tmp_path)
        assert status == 0, output
