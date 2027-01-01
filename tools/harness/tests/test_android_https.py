"""Check the Android import declarations and exercise both sides of the HTTPS call."""

import json
from pathlib import Path
import subprocess
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, ROOT, build, function, mutated, read, run, structure


def test_guest_import_registers():
    # Import stubs branch straight to the host. The two ABIs pack stack arguments differently.
    android = ROOT / "port/android"
    result = subprocess.run([
        "clang", "--target=arm64_32-apple-watchos", "-x", "c", "-fsyntax-only", "-Xclang", "-ast-dump=json",
        "-I", str(android / "include"), str(android / "guest/runtime/guest_host.h"),
    ], capture_output=True, text=True, check=True)
    imports = {node["name"]: node for node in json.loads(result.stdout)["inner"]
               if node["kind"] == "FunctionDecl" and node["name"].startswith(("host_", "recomp_events_"))}
    assert "host_https_get" in imports
    assert {"recomp_events_start", "recomp_events_frame", "recomp_events_send", "recomp_events_stop"} <= imports.keys()
    for name, declaration in imports.items():
        types = [p["type"]["qualType"] for p in declaration.get("inner", []) if p["kind"] == "ParmVarDecl"]
        floats = sum(t in ("float", "double") for t in types)
        assert not declaration.get("variadic") and max(floats, len(types) - floats) <= 8, (name, types)


def transport(fault=None):
    master = read("port/linux/src/master_list.c")
    android = master[master.index("#elif defined(HALO_ANDROID)"):]
    code = "\n".join([
        structure(master, "fetched"),
        function(master, "begins_with_name"),
        function(master, "header_value"),
        function(read("port/android/host/host_https.c"), "host_https_get"),
        function(android, "fetch"),
        function(master, "platform_https_get"),
        function(master, "platform_https_range"),
    ])
    if fault:
        code = mutated(code, *fault)
    return build("android_https", (("transport.inc", code), ("update.h", read("port/linux/src/update.h")),
                                   ("guest_host.h", f'#include "{ROOT.as_posix()}/port/android/guest/runtime/guest_host.h"'),
                                   ("host_https.h", read("port/android/include/host_https.h"))))


@pytest.mark.parametrize("case", ["get", "range", "interrupt", "wrong-range"])
def test_android_https(case):
    status, output = run(transport(), case)
    assert status == 0, output


def test_missing_range_header():
    status, output = run(transport(("fetched->range_start ? fetched->headers : NULL", "NULL")), "range")
    assert status == CHECK_FAILED and "request headers" in output, output
