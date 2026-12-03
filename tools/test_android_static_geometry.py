"""Check Android's pooled per-draw uploads and its static geometry cache.

Compile the production code of port/linux/src/d3d8_gl.c with fake GL: the
pooled uploads never write a buffer that a queued draw reads, and the static
cache uploads each range once, drops it on release and address reuse, and
streams a range whose GL storage cannot be had.
"""
import os
import shutil
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]


def between(text, start, end):
    first = text.index(start)
    return text[first:text.index(end, first)]


def compile_test(directory, source, include, name, defines=()):
    compiler = shutil.which(os.environ.get("CC", "clang"))
    if not compiler:
        pytest.skip("clang required")
    work = directory / name
    work.mkdir()
    (work / Path(include[0]).name).write_text(include[1])
    target = ["--target=i686-pc-windows-msvc", "-fuse-ld=lld"] if os.name == "nt" else ["-m32"]
    executable = work / ("test.exe" if os.name == "nt" else "test")
    result = subprocess.run(
        [compiler, *target, *defines, "-std=gnu89", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
         "-Wno-unused-parameter", "-O2", "-I", str(work), str(ROOT / source), "-o", str(executable)],
        capture_output=True, text=True, check=False)
    assert result.returncode == 0, result.stdout + result.stderr
    return executable


@pytest.fixture(scope="module")
def programs(tmp_path_factory):
    renderer = (ROOT / "port/linux/src/d3d8_gl.c").read_text()
    directory = tmp_path_factory.mktemp("android-static-geometry")
    static = between(renderer, "#ifdef HALO_ANDROID\n/* ---------- static geometry", "/* ---------- vertex data */")
    pooled = between(renderer, "#ifdef HALO_GLES\n/* port: WebGL on Metal", "static void attribute_format(")
    return {
        "static": compile_test(directory, "port/android/tests/static_geometry_test.c",
                               ("static_geometry.inc", static), "static"),
        "pooled": compile_test(directory, "port/android/tests/pooled_upload_test.c",
                               ("pooled_upload.inc", pooled), "pooled"),
        "web": compile_test(directory, "port/android/tests/pooled_upload_test.c",
                            ("pooled_upload.inc", pooled), "web", ["-DHALO_WEB=1"]),
    }


@pytest.mark.parametrize("case", ["reuse", "reload", "address_reuse", "allocation_failure", "regions", "stale_overlap", "changed_bytes", "stale_cover", "partial_overwrite", "small_overwrite", "load_over_geometry", "quiet_logs",
                                  "disabled"])
def test_static_geometry(programs, case):
    result = subprocess.run([str(programs["static"]), case], capture_output=True, text=True, timeout=15, check=False)
    assert result.returncode == 0, result.stdout + result.stderr


@pytest.mark.parametrize("variant,case", [("pooled", "frames"), ("pooled", "large"),
                                          ("pooled", "disabled"), ("web", "frames"), ("web", "large")])
def test_pooled_uploads(programs, variant, case):
    result = subprocess.run([str(programs[variant]), case], capture_output=True, text=True, timeout=15, check=False)
    assert result.returncode == 0, result.stdout + result.stderr

def test_vertex_color_layout(tmp_path):
    from harness import function, structure

    renderer = (ROOT / "port/linux/src/d3d8_gl.c").read_text()
    production = (structure(renderer, "vertex_shader_layout")
                  + "\nstruct vertex_shader_object { struct vertex_shader_layout layouts; "
                    "void *instructions; unsigned long instruction_count, id; int lighting; };\n"
                  + function(renderer, "vertex_shader_layout_get") + "\n" + function(renderer, "vertex_shader_get"))
    executable = compile_test(tmp_path, "port/android/tests/vertex_color_layout_test.c",
                              ("vertex_color_layout.inc", production), "vertex_color_layout")
    subprocess.run([str(executable)], check=True)


def test_render_target_mip_gaps(tmp_path):
    from harness import function

    renderer = (ROOT / "port/linux/src/d3d8_gl.c").read_text()
    production = function(renderer, "render_target_prepare_mips")
    executable = compile_test(tmp_path, "port/android/tests/render_target_mip_gaps_test.c",
                              ("render_target_mip_gaps.inc", production), "render_target_mip_gaps")
    subprocess.run([str(executable)], check=True)
