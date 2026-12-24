"""Refreshes use an isolated save folder, a controlled worker and a fake HTTPS endpoint."""

from pathlib import Path
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, constant, function, mutated, read, run


def repository(fault=None, web=False):
    source = read("port/linux/src/map_repository.c")
    internal = read("port/linux/src/p2p_internal.h")
    crypto = read("port/linux/src/p2p_crypto.c")
    # Only the isolated fixture accepts signatures made by its own temporary keys.
    code = "\n".join([
        *(f"#define {name} {constant(internal, name)}" for name in ("P2P_KEY_SIZE", "P2P_SIGNATURE_SIZE")),
        *(function(crypto, name) for name in ("p2p_equal", "p2p_ed25519_to_x25519", "p2p_ed25519_verify")),
        function(read("tools/harness/tests/map_jpeg.c"), "segment"),
        function(read("tools/harness/tests/map_jpeg.c"), "solid"),
        "#define HALO_WEB 1" if web else "",
        source[source.index("#define MAP_INDEX_URL"):],
    ])
    if fault:
        code = mutated(code, *fault)
    generated = tuple((name, read("port/linux/src/" + name))
                      for name in ("map_catalog.h", "map_catalog.c", "map_metadata.c", "map_jpeg.h",
                                   "map_jpeg.c", "map_repository.h"))
    generated += tuple((name, read("port/third_party/monocypher/" + name))
                       for name in ("monocypher.c", "monocypher.h", "monocypher-ed25519.c", "monocypher-ed25519.h"))
    generated += (("repository.inc", code),)
    return build("map_repository", generated, ("map_catalog.c", "map_metadata.c", "map_jpeg.c",
                                               "monocypher.c", "monocypher-ed25519.c"))


@pytest.mark.parametrize("case", ["ballot", "offline", "unsaved", "refresh", "damaged", "close", "digest", "preview", "picture", "sources", "unsigned",
                                   "signature", "legacy", "tamper", "address"])
def test_repository(tmp_path, case):
    status, output = run(repository(), case, cwd=tmp_path)
    assert status == 0, output


def test_web_downloads_are_direct_only(tmp_path):
    status, output = run(repository(web=True), "address", cwd=tmp_path)
    assert status == 0, output


def test_cached_signature_is_required(tmp_path):
    fault = ("if (p2p_ed25519_verify(catalogue_keys[i]", "if (1 || p2p_ed25519_verify(catalogue_keys[i]")
    status, output = run(repository(fault), "tamper", cwd=tmp_path)
    assert status == CHECK_FAILED and "local digest replaced" in output, output
