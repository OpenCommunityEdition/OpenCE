"""Custom Edition map sharing piece compression and security bounds (map_share.c)."""

import functools
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, ROOT, constant, enum_with, function, mutated, read, structure  # noqa: E402
from tools.linux_build import ZLIB_DEFINES, ZLIB_SOURCES  # noqa: E402

HARNESS = ROOT / "tools/harness"
ZLIB_DIR = ROOT / "port/third_party/zlib"
CASES = ["round-trip-compressed", "incompressible-fallback", "unnegotiated-rejected", "zip-bomb-rejected",
         "corrupt-and-trailing-rejected", "slot-reuse-after-compressed"]

NEGATIVE_CONTROLS = {
    "unbounded-inflate": (
        ("if (rc != Z_STREAM_END || strm.avail_in != 0 || strm.total_out != piece_bytes)",
         "if (0 && rc != Z_STREAM_END)"),
        "inflate_piece", "zip-bomb-rejected",
    ),
    "unnegotiated-accepted": (
        ("if (!config_boolean(\"network.map_share_compress\") || !(connection->remote_codecs & MAP_SHARE_CODEC_ZLIB))",
         "if (0)"),
        "frame_block_compressed", "unnegotiated-rejected",
    ),
}

FUNCTIONS = ("put_long", "get_long", "request_find", "request_remove", "finish_piece", "inflate_piece",
             "frame_capabilities", "frame_block", "frame_block_compressed", "serving_compress_piece")

_workdir = tempfile.TemporaryDirectory(prefix="halo-harness-compress-")


def generated(fault=None, faulty_function=None):
    header = read("port/linux/game/map_share.h")
    source = read("port/linux/game/map_share.c")
    config = "#define MAP_SHARE_HASH_BYTES %d\n" % constant(header, "MAP_SHARE_HASH_BYTES")
    config += "#define MAP_SHARE_PIECE_BYTES %d\n" % constant(header, "MAP_SHARE_PIECE_BYTES")
    config += "#define MAP_SHARE_BLOCK_BYTES %d\n" % constant(header, "MAP_SHARE_BLOCK_BYTES")
    config += enum_with(source, "_frame_hello") + "\n"
    config += "#define MAP_SHARE_CODEC_ZLIB 1UL\n#define MAP_SHARE_ZLEVEL 3\n"
    structs = ""
    for name in ("download_file", "source", "download", "request", "serving", "connection", "map_share_globals"):
        structs += structure(source, name) + "\n"
    under_test = "static struct map_share_globals map_share_globals;\n"
    under_test += "static z_stream map_share_deflate_stream;\nstatic boolean map_share_deflate_ready;\n"
    for name in FUNCTIONS:
        code = function(source, name)
        if fault and name == faulty_function:
            code = mutated(code, *fault)
        under_test += code + "\n"
    return (("config.inc", config), ("structs.inc", structs), ("under_test.inc", under_test))


@functools.lru_cache(maxsize=None)
def build_compress(generated_files):
    work = Path(_workdir.name) / f"map_share_compress-{abs(hash(generated_files)):x}"
    work.mkdir(parents=True, exist_ok=True)
    for name, text in generated_files:
        (work / name).write_text(text)
    cc = os.environ.get("CC", "clang")
    abi = ["--target=i686-pc-windows-msvc", "-fuse-ld=lld", "-D_CRT_SECURE_NO_WARNINGS="] if os.name == "nt" else ["-m32"]
    objs = []
    for name in ZLIB_SOURCES:
        obj = work / f"zlib_{name}.o"
        res = subprocess.run([cc, *abi, "-std=gnu11", "-O2", "-w", *ZLIB_DEFINES, "-I", str(ZLIB_DIR),
                              "-c", str(ZLIB_DIR / name), "-o", str(obj)], capture_output=True, text=True)
        if res.returncode:
            raise RuntimeError(f"zlib {name} failed:\n{res.stderr}")
        objs.append(str(obj))
    exe = work / ("map_share_compress.exe" if os.name == "nt" else "map_share_compress")
    res = subprocess.run([cc, *abi, "-std=gnu99", "-O2", "-Wall", "-Werror", "-Wno-unused-function",
                          "-Wno-unused-variable", *ZLIB_DEFINES, "-I", str(HARNESS / "include"),
                          "-I", str(ZLIB_DIR), "-I", str(work),
                          str(HARNESS / "tests/map_share_compress.c"), *objs, "-o", str(exe)],
                         capture_output=True, text=True)
    if res.returncode:
        raise RuntimeError(f"map_share_compress.c failed:\n{res.stderr}")
    return exe


def run_case(exe, case):
    res = subprocess.run([str(exe), case], capture_output=True, text=True, timeout=60)
    return res.returncode, (res.stdout + res.stderr).strip()


@pytest.mark.parametrize("case", CASES)
def test_case(case):
    status, output = run_case(build_compress(generated()), case)
    assert status == 0, output


@pytest.mark.parametrize("control", NEGATIVE_CONTROLS)
def test_negative_control(control):
    fault, faulty_function, case = NEGATIVE_CONTROLS[control]
    status, output = run_case(build_compress(generated(fault, faulty_function)), case)
    assert status == CHECK_FAILED, f"map_share.c with fault ({control}) passed '{case}': {output}"
