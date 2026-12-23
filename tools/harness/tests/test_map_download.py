"""Run the download worker with controlled HTTPS replies and real temporary files."""

import struct
import subprocess
import sys
import time
import zipfile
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
        function(repository, "map_repository_has_source"),
        function(repository, "map_repository_urls"),
        function(repository, "map_repository_file_digest"),
        function(read("port/linux/src/map_catalog.c"), "map_listing_matches"),
        worker[worker.index("static struct"):],
    ])
    if fault:
        code = mutated(code, *fault)
    generated = tuple((name, read("port/linux/src/" + name)) for name in
                      ("posix.h", "custom_edition_folders.h", "map_catalog.h", "map_repository.h", "map_download.h",
                       "map_archive.h", "map_archive.c", "master_list.h"))
    generated += tuple((name, read("port/third_party/monocypher/" + name))
                       for name in ("monocypher.h", "monocypher.c"))
    generated += (("response.inc", structure(master, "fetched")), ("worker.inc", code))
    platform = "port/windows/src/win32_files.c" if sys.platform == "win32" else "port/linux/src/posix_files.c"
    zlib = ROOT / "port/third_party/zlib"
    inflate = ("adler32.c", "crc32.c", "inffast.c", "inflate.c", "inftrees.c", "zutil.c")
    generated += (("zlib_prefixed.h", f'#include "{zlib.as_posix()}/zlib_prefixed.h"'),)
    generated += tuple((name, f'#define Z_PREFIX\n#include "{zlib.as_posix()}/{name}"') for name in inflate)
    return build("map_download", generated, ("map_archive.c", *inflate, "monocypher.c", str(ROOT / platform)))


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
        expected = tmp_path / ("maps/Community Maps" if case == "sorted" else "maps") / "Test Map.map"
        assert maps == [expected] and expected.stat().st_size == 2097152 + 8192
    elif case in ("occupied", "race"):
        assert len(maps) == 1 and maps[0].read_bytes() == b"existing"
    else:
        assert not maps


@pytest.mark.parametrize("case", ["sorted", "loose", "cancel", "late", "reselect", "after", "record", "tamper",
                                  "manual", "replacement", "linked", "moved", "truncated", "bad-digest"])
def test_uninstall(case, tmp_path):
    # Run the next Manage in a new process, including with no catalogue.
    tool = downloader()
    folder = tmp_path / ("maps" if case == "loose" else "maps/Community Maps")
    path = folder / "Test Map.map"
    status, output = run(tool, "loose" if case == "loose" else "sorted", cwd=tmp_path)
    assert status == 0, output
    record, = (tmp_path / "community-installs").glob("*.txt")
    original = path.read_bytes()
    protected = ["downloaded_maps.txt", "Test Map.png", "Test Map.txt", "Other.map",
                 "bitmaps.map", "sounds.map", "loc.map"]
    for filename in protected:
        (folder / filename).write_bytes(b"Test Map.map\r\n")
    action = case
    if case == "after":
        (tmp_path / "replacement").write_bytes(original)
    if case in ("manual", "replacement", "linked", "moved", "truncated"):
        action = "refused"
        if case == "manual":
            record.unlink()
        elif case == "replacement":
            path.rename(tmp_path / "old")
            path.write_bytes(original)
        elif case == "linked":
            (tmp_path / "copy").hardlink_to(path)
        elif case == "moved":
            path.rename(folder / "Other Name.map")
            path.write_bytes(original[::-1])
        else:
            record.write_bytes(record.read_bytes()[:-1])
    if case == "bad-digest":
        record.write_bytes(b"a" * 64)
        action = "wrong-digest"
    status, output = run(tool, "remove-" + action, cwd=tmp_path)
    assert status == 0, output
    if case in ("sorted", "loose"):
        assert not path.exists() and not record.exists()
    else:
        assert path.is_file()
        if case == "moved":
            assert (folder / "Other Name.map").read_bytes() == original
            assert path.read_bytes() == original[::-1]
        elif case not in ("tamper", "bad-digest"):
            assert path.read_bytes() == original
    assert all((folder / f).read_bytes() == b"Test Map.map\r\n" for f in protected)
    assert not list(folder.glob("*.removing"))


@pytest.mark.parametrize("case", ["swap", "swap-cancel"])
def test_replaced_partial_survives(tmp_path, case):
    status, output = run(downloader(), case, cwd=tmp_path)
    assert status == 0, output
    part, = tmp_path.rglob("*.part")
    assert part.read_bytes() == (tmp_path / "saved").read_bytes()


@pytest.mark.parametrize("interruption", ["abandoned", "crash"])
def test_recover_after_worker_exit(tmp_path, interruption):
    tool = downloader()
    for case in (interruption, "sorted"):
        status, output = run(tool, case, cwd=tmp_path)
        assert status == 0, output
    assert not list(tmp_path.rglob("*.part"))
    assert (tmp_path / "maps/Community Maps/Test Map.map").is_file()


@pytest.mark.skipif(sys.platform != "win32", reason="Windows path spelling")
def test_manage_case_variations(tmp_path):
    (tmp_path / "maps/Community Maps").mkdir(parents=True)
    tool = downloader()
    for case in ("case", "remove-sorted"):
        status, output = run(tool, case, cwd=tmp_path)
        assert status == 0, output
    assert not list(tmp_path.rglob("*.map"))


def test_recovery_leaves_replaced_partial(tmp_path):
    tool = downloader()
    assert run(tool, "abandoned", cwd=tmp_path)[0] == 0
    part, = tmp_path.rglob("*.part")
    part.rename(tmp_path / "kept")
    part.write_bytes(b"other installation")
    assert run(tool, "recover", cwd=tmp_path)[0] == 0
    assert run(tool, "sorted", cwd=tmp_path)[0] == 0
    assert part.read_bytes() == b"other installation"
    assert (part.parent / "Test Map.map").is_file()


def test_recovery_respects_another_process(tmp_path):
    tool = downloader()
    with subprocess.Popen([str(tool), "lock"], stdin=subprocess.PIPE, cwd=tmp_path) as owner:
        try:
            for _ in range(200):
                if (tmp_path / "ready").exists():
                    break
                time.sleep(0.01)
            assert (tmp_path / "ready").is_file()
            assert run(tool, "busy", cwd=tmp_path)[0] == 0
        finally:
            owner.communicate(b"x", timeout=5)
        assert owner.returncode == 0
    assert run(tool, "sorted", cwd=tmp_path)[0] == 0


@pytest.mark.skipif(sys.platform == "win32", reason="POSIX removal uses a temporary rename")
def test_recover_removal_then_manage_again(tmp_path):
    tool = downloader()
    for case in ("sorted", "interrupted-remove", "recover", "remove-sorted"):
        status, output = run(tool, case, cwd=tmp_path)
        assert status == 0, output
    assert not list(tmp_path.rglob("*.removing"))
    assert not list(tmp_path.rglob("*.map"))


def test_redirected_download_folder(tmp_path):
    # The path, digest and file identity still match through the link.
    tool = downloader()
    status, output = run(tool, "sorted", cwd=tmp_path)
    assert status == 0, output
    folder = tmp_path / "maps/Community Maps"
    target = folder.rename(tmp_path / "moved")
    if sys.platform == "win32":
        subprocess.run(["cmd", "/c", "mklink", "/J", folder.name, str(target)], cwd=folder.parent, check=True)
    else:
        folder.symlink_to(target, target_is_directory=True)
    status, output = run(tool, "remove-refused", cwd=tmp_path)
    assert status == 0, output
    assert (target / "Test Map.map").is_file()


def test_missing_installation_record_keeps_the_map(tmp_path):
    tool = downloader()
    blocked = tmp_path / "community-installs"
    blocked.write_bytes(b"existing")
    status, output = run(tool, "no-record", cwd=tmp_path)
    assert status == 0, output
    status, output = run(tool, "remove-refused", cwd=tmp_path)
    assert status == 0, output
    assert blocked.read_bytes() == b"existing"
    assert (tmp_path / "maps/Community Maps/Test Map.map").is_file()


def test_remove_one_of_two_downloads_in_the_same_folder(tmp_path):
    tool = downloader()
    folder = tmp_path / "maps/Community Maps"
    records = tmp_path / "community-installs"

    def step(action):
        status, output = run(tool, action, cwd=tmp_path)
        assert status == 0, output

    # Even two downloads with identical bytes must have independent records.
    step("sorted")
    first, = records.glob("*.txt")
    step("second")
    second, = set(records.glob("*.txt")) - {first}
    other = folder / "Second.map"
    preview = folder / "Second.png"
    preview.write_bytes(b"keep")
    contents = other.read_bytes()
    receipt = second.read_bytes()
    step("remove-sorted")
    assert not (folder / "Test Map.map").exists() and not first.exists()
    assert other.read_bytes() == contents and second.read_bytes() == receipt
    assert preview.read_bytes() == b"keep"
    step("remove-second")
    assert not other.exists() and not second.exists()
    assert preview.read_bytes() == b"keep"


def archive(path, case):
    """A real ZIP with a differently named map and unrelated content."""
    data = (bytes(range(251)) * 8400)[:2097152 + 8192]
    method = zipfile.ZIP_STORED if case in ("stored", "secondary") else zipfile.ZIP_DEFLATED
    name = {"path": "../Other.map", "slash": "a_Other.map", "no-map": "other.exe"}.get(case, "Other.map")
    with zipfile.ZipFile(path, "w", method) as output:
        output.writestr("README.txt", "ignore me")
        output.writestr("installer.exe", "ignore me")
        contents = {"overrun": data + b"!", "underflow": data[:-1], "digest": data[::-1]}
        output.writestr(name, contents.get(case, data))
        if case == "ambiguous":
            output.writestr("second.map", data)
        output.comment = b"comment"
        member = output.getinfo(name)
    local = member.header_offset
    buf = bytearray(path.read_bytes())
    central = buf.rindex(b"PK\x01\x02")
    end = buf.rindex(b"PK\x05\x06")
    if case == "slash":
        # zipfile normalises separators when writing on Windows.
        buf[local + 31] = buf[central + 47] = ord("\\")
    if case == "truncated":
        del buf[-8:]
    if case == "directory":
        struct.pack_into("<I", buf, end + 16, 0xfffffff0)
    if case == "offset":
        struct.pack_into("<I", buf, central + 42, 0xfffffff0)
    if case == "symlink":
        struct.pack_into("<I", buf, central + 38, 0o120777 << 16)
    if case == "different-name":
        buf[local + 30] ^= 1
    if case == "header":
        buf[local + 18] ^= 1
    if case == "data":
        buf[local + 30 + len(name) + 4] ^= 1
    if case in ("crc", "overrun", "underflow", "unsupported", "encrypted", "flags", "descriptor"):
        for base in (local, central + 2):
            if case == "crc":
                buf[base + 14] ^= 1
            if case in ("overrun", "underflow"):
                struct.pack_into("<I", buf, base + 22, len(data))
            if case == "unsupported":
                buf[base + 8] = 99
            if case in ("flags", "encrypted", "descriptor"):
                buf[base + 6] = {"flags": 2, "encrypted": 1, "descriptor": 8}[case]
    path.write_bytes(buf)
    return data


@pytest.mark.parametrize("case", ["direct", "only", "stored", "flags", "secondary", "tertiary", "recover", "hint",
                                  "cancel", "stop", "blocked", "range", "size", "overflow", "whole", "absent", "digest",
                                  "large", "descriptor", "path", "slash", "no-map", "ambiguous", "truncated", "directory", "offset", "symlink",
                                  "different-name", "header", "data", "crc", "overrun", "underflow", "unsupported", "encrypted"])
def test_archive_download(case, tmp_path):
    expected = archive(tmp_path / "payload.zip", case)
    success = case in ("direct", "only", "stored", "flags", "secondary", "tertiary", "recover", "hint")
    failure = case in ("cancel", "stop", "blocked", "range", "size", "overflow", "whole", "absent", "digest", "large")
    tool = downloader()
    status, output = run(tool, "zip-" + (case if success or failure else "bad"), cwd=tmp_path)
    assert status == 0, output
    folder = tmp_path / "maps/Community Maps"
    if success:
        assert [f.name for f in folder.iterdir()] == ["Test Map.map"]
        assert (folder / "Test Map.map").read_bytes() == expected
        status, output = run(tool, "remove-sorted", cwd=tmp_path)
        assert status == 0, output
    if case == "blocked":
        part, = folder.iterdir()
        assert part.suffix == ".part" and part.read_bytes() == b"\x01"
    else:
        assert not list(folder.iterdir())
    assert not list((tmp_path / "community-installs").glob("*.txt"))
    assert not (tmp_path / "maps/Other.map").exists()


def test_detects_removal_without_a_digest_check(tmp_path):
    tool = downloader(("!strcmp(digest, installation.digest) ? MAP_DOWNLOAD_VERIFIED", "1 ? MAP_DOWNLOAD_VERIFIED"))
    status, output = run(tool, "sorted", cwd=tmp_path)
    assert status == 0, output
    status, output = run(tool, "remove-tamper", cwd=tmp_path)
    assert status == CHECK_FAILED and "skipped fresh digest" in output, output


def test_rejects_a_different_file_of_the_same_length(tmp_path):
    fault = ("*digest && !strcmp(listing->digest, digest)", "*digest")
    status, output = run(downloader(fault), "tamper", cwd=tmp_path)
    assert status == CHECK_FAILED and "wrong contents" in output, output


def test_archive_requires_the_selected_digest(tmp_path):
    archive(tmp_path / "payload.zip", "digest")
    fault = ("*digest && !strcmp(listing->digest, digest)", "*digest")
    status, output = run(downloader(fault), "zip-digest", cwd=tmp_path)
    assert status == CHECK_FAILED and "accepted bad archive" in output, output
