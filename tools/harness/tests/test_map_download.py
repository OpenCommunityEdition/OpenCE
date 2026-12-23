"""Run the download worker with controlled HTTPS replies and real temporary files."""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, ROOT, build, function, mutated, read, run, structure


def downloader(fault=None):
    repository = read("port/linux/src/map_repository.c")
    master = read("port/linux/src/master_list.c")
    worker = read("port/linux/src/map_download.c")
    code = "\n".join([
        function(master, "platform_https_range"),
        function(repository, "map_repository_url"),
        function(repository, "map_repository_file_digest"),
        function(read("port/linux/src/map_catalog.c"), "map_listing_matches"),
        worker[worker.index("static struct"):],
    ])
    if fault:
        code = mutated(code, *fault)
    generated = tuple((name, read("port/linux/src/" + name)) for name in
                      ("posix.h", "custom_edition_folders.h", "map_catalog.h", "map_repository.h", "map_download.h"))
    generated += tuple((name, read("port/third_party/monocypher/" + name))
                       for name in ("monocypher.h", "monocypher.c"))
    generated += (("response.inc", structure(master, "fetched")), ("worker.inc", code))
    platform = "port/windows/src/win32_files.c" if sys.platform == "win32" else "port/linux/src/posix_files.c"
    return build("map_download", generated, ("monocypher.c", str(ROOT / platform)))


@pytest.mark.parametrize("case", ["sorted", "loose", "unsigned", "ambiguous", "foreign", "unsafe", "escape",
                                  "occupied", "partial",
                                  "interrupted", "cancel", "late", "race", "tamper", "short", "oversize", "redirect",
                                  "wrong-range", "blocked", "changed", "digest"])
def test_download(case, tmp_path):
    status, output = run(downloader(), case, cwd=tmp_path)
    assert status == 0, output
    partials = list(tmp_path.rglob("*.part"))
    if case == "partial":
        assert len(partials) == 1 and partials[0].read_bytes() == b"\x01"
    else:
        assert not partials
    maps = list(tmp_path.rglob("*.map"))
    if case in ("sorted", "loose"):
        expected = tmp_path / ("maps/Community" if case == "sorted" else "maps") / "Test Map.map"
        assert maps == [expected] and expected.stat().st_size == 2097152 + 8192
    elif case in ("occupied", "race"):
        assert len(maps) == 1 and maps[0].read_bytes() == b"existing"
    else:
        assert not maps


def test_rejects_a_different_file_of_the_same_length(tmp_path):
    fault = ("*digest && !strcmp(listing->digest, digest)", "*digest")
    status, output = run(downloader(fault), "tamper", cwd=tmp_path)
    assert status == CHECK_FAILED and "wrong contents" in output, output
