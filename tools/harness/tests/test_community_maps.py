"""Search and navigate a read-only catalogue without game data or a repository."""

from pathlib import Path
import sys

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from harness import CHECK_FAILED, build, function, mutated, read, run, structure


def catalogue(fault=None):
    source = read("port/linux/game/community_maps.c")
    if fault:
        source = mutated(source, *fault)
    return build("community_maps", (("community_maps.h", read("port/linux/game/community_maps.h")),
                                    ("community_maps.c", source)), ("community_maps.c",))


@pytest.mark.parametrize("case", ["identity", "filter", "pages", "bounds"])
def test_catalogue(case):
    status, output = run(catalogue(), case)
    assert status == 0, output


def test_local_catalogue():
    cache = read("port/linux/game/custom_edition_cache.c")
    maps = read("port/linux/game/custom_edition_maps.c")
    header = read("port/linux/game/custom_edition_cache.h")
    code = "\n".join([
        *(line for line in header.splitlines() if line.startswith(("#define CUSTOM_EDITION_MAP_DIRECTORY ",
                                                                   "#define CUSTOM_EDITION_INSTALL_MAP_DIRECTORY "))),
        structure(maps, "custom_edition_map"), structure(maps, "custom_edition_maps_globals"),
        "static struct custom_edition_maps_globals custom_edition_maps_globals;",
        function(cache, "custom_edition_cache_map_info"), function(cache, "custom_edition_download_valid"),
        *(function(maps, f) for f in ("custom_edition_maps_room", "custom_edition_map_add", "custom_edition_map_compare",
                                      "custom_edition_maps_look_for", "custom_edition_maps_browse",
                                      "browser_folder", "custom_edition_maps_location")),
    ])
    status, output = run(build("community_maps_local", (("under_test.inc", code),)), "scan")
    assert status == 0, output


def test_detects_lost_source():
    status, output = run(catalogue(("entry->source != filter->source", "0")), "identity")
    assert status == CHECK_FAILED, output
