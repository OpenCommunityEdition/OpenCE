"""Small native compiler and generated PNG fixtures for MCC regressions."""
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zlib

import pytest

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from tools.linux_build import ZLIB_DEFINES, ZLIB_DIR, ZLIB_SOURCES  # noqa: E402

ZLIB_DIR = ROOT / ZLIB_DIR
ZLIB_FLAGS = (*ZLIB_DEFINES, "-I", str(ZLIB_DIR))


def compile_zlib(work):
    clang = shutil.which("clang")
    if not clang:
        pytest.skip("clang required")
    flags = ["--target=i686-pc-windows-msvc", "-D_CRT_SECURE_NO_WARNINGS"] if sys.platform == "win32" else []
    objs = []
    for name in ZLIB_SOURCES:
        src = ZLIB_DIR / name
        obj = work / ("zlib_" + src.stem + ".o")
        res = subprocess.run([clang, *flags, "-std=gnu11", *ZLIB_FLAGS, "-w", "-c", str(src), "-o", str(obj)],
                             capture_output=True, text=True)
        assert res.returncode == 0, res.stderr
        objs.append(obj)
    return objs


def compile_tool(work, sources, extra_flags=()):
    clang = shutil.which("clang")
    if not clang:
        pytest.skip("clang required")
    exe = work / ("test.exe" if sys.platform == "win32" else "test")
    flags = ["--target=i686-pc-windows-msvc", "-fuse-ld=lld", "-D_CRT_SECURE_NO_WARNINGS"] if sys.platform == "win32" else []
    result = subprocess.run([clang, *flags, "-std=gnu89", "-Wall", "-Wextra", "-Werror", *extra_flags,
                             "-I", str(work), "-I", str(ROOT / "port/linux/game"),
                             *map(str, sources), "-o", str(exe)], capture_output=True, text=True)
    assert result.returncode == 0, result.stderr
    return exe


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def png(width=3, height=2, channels=4, filter_type=0, *, extra=b"", raw=None):
    pixels = bytes((i * 37 + 11) % 256 for i in range(width * height * channels))
    stride = width * channels
    def paeth(a, b, c):
        p = a + b - c
        return min((a, b, c), key=lambda v: abs(p - v))
    rows = bytearray()
    for y in range(height):
        rows.append(filter_type)
        for x in range(stride):
            a = pixels[y * stride + x - channels] if x >= channels else 0
            b = pixels[(y - 1) * stride + x] if y else 0
            c = pixels[(y - 1) * stride + x - channels] if y and x >= channels else 0
            predictor = (0, a, b, (a + b) // 2, paeth(a, b, c))[filter_type] if filter_type < 5 else 0
            rows.append((pixels[y * stride + x] - predictor) % 256)
    header = struct.pack(">IIBBBBB", width, height, 8, {1: 3, 3: 2, 4: 6}[channels], 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + extra + chunk(b"IDAT", zlib.compress(rows if raw is None else raw)) + chunk(b"IEND", b""), pixels
