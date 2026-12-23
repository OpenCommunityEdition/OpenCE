"""Refreshes use an isolated save folder, a controlled worker and a fake HTTPS endpoint."""

from pathlib import Path
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import build, read, run


def repository():
    source = read("port/linux/src/map_repository.c")
    generated = tuple((name, read("port/linux/src/" + name))
                      for name in ("map_catalog.h", "map_catalog.c", "map_metadata.c", "map_jpeg.h",
                                   "map_jpeg.c", "map_repository.h"))
    generated += tuple((name, read("port/third_party/monocypher/" + name))
                       for name in ("monocypher.c", "monocypher.h"))
    generated += (("repository.inc", source[source.index("struct map_provider const map_repository_provider"):]),)
    return build("map_repository", generated, ("map_catalog.c", "map_metadata.c", "map_jpeg.c", "monocypher.c"))


@pytest.mark.parametrize("case", ["offline", "refresh", "damaged", "close", "digest", "preview", "sources"])
def test_repository(tmp_path, case):
    status, output = run(repository(), case, cwd=tmp_path)
    assert status == 0, output
