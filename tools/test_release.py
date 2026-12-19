"""The release PR, the player's version and the numeric tag used by older games."""

import json
import os
from pathlib import Path
import subprocess

import pytest

from tools import release, linux_build, macos_release, windows_build

ROOT = Path(__file__).resolve().parent.parent


@pytest.mark.parametrize("title, version", [
    ("OpenCE 1.0.9", "1.0.9"), ("OpenCE 1.0.9a", "1.0.9a"),
    ("OpenCE 1.0.8b hotfix", "1.0.8b"), ("OpenCE 1.0.10 release", "1.0.10"),
])
def test_release_title(title, version):
    assert release.pr_version(title) == version


@pytest.mark.parametrize("title", [
    "OpenCE 1.0", "OpenCE 1.0.9ab", "OpenCE 1.0.09", "Other 1.0.9",
    "OpenCE 1.0.9$(echo bad)", "OpenCE 1.0.9\nversion=2", "OpenCE 65536.0.0",
])
def test_invalid_title(title):
    with pytest.raises(ValueError):
        release.pr_version(title)


def test_merge_selects_only_its_own_release_pr():
    pr = dict(title="OpenCE 1.0.9", merged_at="now", merge_commit_sha="abc", base={"ref": "main"})
    others = [dict(pr, merged_at=None), dict(pr, merge_commit_sha="xyz"), dict(pr, base={"ref": "testing"})]
    assert release.merged_pr(others + [pr], "abc") == pr
    for unmatched in (others, [pr, pr]):
        with pytest.raises(ValueError):
            release.merged_pr(unmatched, "abc")


def test_changelog():
    changes = "## Graphics\n\n- **Loading** — chester\n\n## Servers\n\n- Keep `$HOME` and $(echo test)"
    body = "Don't merge until Sunday.\r\n\r\n# OpenCE 1.0.9 Changelog\r\n\r\n" + changes
    assert release.changelog(body, "1.0.9") == changes
    assert release.changelog(changes, "1.0.9a") == changes
    for bad in (None, "  ", "# Changelog\n", "# OpenCE 1.0.8 Changelog\n" + changes):
        with pytest.raises(ValueError):
            release.changelog(bad, "1.0.9")


def test_release_order():
    previous = [{"name": "Build 534 (d75a850)"}, {"name": "OpenCE 1.0.9a"}]
    for version in ("1.0.9b", "1.0.10", "1.1.0", "2.0.0"):
        release.check_version(version, previous)
    for version in ("1.0.8", "1.0.9", "1.0.9a"):
        with pytest.raises(ValueError):
            release.check_version(version, previous)


@pytest.mark.parametrize("event", ["pull_request", "push", "workflow_dispatch"])
def test_release_snapshot(event, tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    monkeypatch.setenv("GITHUB_EVENT_NAME", event)
    monkeypatch.setenv("GITHUB_EVENT_PATH", "event.json")
    monkeypatch.setenv("GITHUB_OUTPUT", "outputs")
    monkeypatch.setenv("GITHUB_SHA", "abc")
    monkeypatch.setenv("GITHUB_SERVER_URL", "https://github.com")
    monkeypatch.setenv("GITHUB_REPOSITORY", "owner/project")
    monkeypatch.setenv("GITHUB_RUN_NUMBER", "601")
    monkeypatch.setenv("GITHUB_RUN_ID", "1234")
    limits = Path("port/linux/include/halo_port_limits.h")
    limits.parent.mkdir(parents=True)
    limits.write_text("#define HALO_PORT_NETWORK_VERSION 45\n")
    body = "Hold for testing\n# OpenCE 1.0.9 Changelog\n## Fixes\n\n- A fix — chester\nversion=bad"
    pr = dict(title="OpenCE 1.0.9", body=body, merged_at="now", merge_commit_sha="abc", base={"ref": "main"})
    data = {"push": {}, "pull_request": {"pull_request": pr},
            "workflow_dispatch": {"inputs": {"version": "1.0.9", "changelog": body}}}
    Path("event.json").write_text(json.dumps(data[event]))
    replies = {"commits/abc/pulls": [pr], "releases?per_page=100": [{"name": "OpenCE 1.0.8b"}]}
    monkeypatch.setattr(release, "github", replies.__getitem__)
    release.main()
    assert Path("outputs").read_text() == "version=1.0.9\n"
    if event == "pull_request":
        assert not Path("notes.md").exists()
    else:
        notes = Path("notes.md").read_text(encoding="utf-8")
        assert notes.startswith("Network version: 45  \n[Build 601](https://github.com/owner/project/actions/runs/1234)")
        assert "Hold for testing" not in notes and "## Fixes\n\n- A fix — chester\nversion=bad\n" in notes


def test_macos_release_matches_build(monkeypatch):
    commit = "a" * 40
    published = dict(tag_name="build-622", name="OpenCE 1.1.0a", target_commitish=commit,
                     draft=False, prerelease=False)
    tag = {"object": {"sha": commit}}
    responses = {"releases/tags/build-622": published, "git/ref/tags/build-622": tag}
    monkeypatch.setattr(macos_release, "github", responses.__getitem__)
    assert macos_release.release_version("622", commit) == "1.1.0a"

    for change in (dict(target_commitish="b" * 40), dict(draft=True), dict(prerelease=True),
                   dict(name="OpenCE 1.1.0a\nOTHER=value"), dict(tag_name="build-623")):
        responses["releases/tags/build-622"] = published | change
        with pytest.raises(ValueError):
            macos_release.release_version("622", commit)

    responses["releases/tags/build-622"] = published
    tag["object"]["sha"] = "b" * 40
    with pytest.raises(ValueError):
        macos_release.release_version("622", commit)


def test_native_version(monkeypatch, tmp_path):
    monkeypatch.setattr(windows_build, "BUILD", tmp_path)
    monkeypatch.setenv("HALO_BUILD_NUMBER", "600")
    monkeypatch.setenv("HALO_BUILD_VERSION", "1.0.9a")
    flags = linux_build.updater_defines(True)
    assert "HALO_BUILD_NUMBER=600" in flags and r'HALO_BUILD_VERSION=\"1.0.9a\"' in flags
    resource = windows_build.windows_resources().read_text()
    assert 'VALUE "ProductVersion", "1.0.9a"' in resource
    assert "PRODUCTVERSION 1,0,9,600" in resource
    monkeypatch.delenv("HALO_BUILD_VERSION")
    assert 'VALUE "ProductVersion", "build-600"' in windows_build.windows_resources().read_text()


def test_desktop_release_reader(tmp_path):
    src = ROOT / "port/linux/src"
    code = (src / "updater.c").read_text(encoding="utf-8")
    program = tmp_path / "release.c"
    reader = tmp_path / ("reader.exe" if os.name == "nt" else "reader")
    program.write_text("""
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "server_json.h"
""" + code[code.index("struct updater_release"):code.index("static struct updater_release")] +
        code[code.index("static int updater_version_name"):code.index("static int updater_latest_release")] + """
int main(int argc, char **argv)
{
    struct updater_release release;
    if (updater_read_release(argv[1], (int)strlen(argv[1]), &release))
        printf("%ld %ld %s", release.build, release.network_version, release.name);
    return 0;
}
""")
    subprocess.run(["clang", "-m32", "-std=gnu11", "-I", src, program, src / "server_json.c", "-o", reader],
                   check=True)

    def read(tag, name):
        response = dict(assets=[dict(name="file.zip")], tag_name=tag, name=name,
                        body="Network version: 45  \n## Changes\nNetwork version: 99")
        return subprocess.check_output([reader, json.dumps(response)], text=True)

    assert read("build-601", "OpenCE 1.0.9a") == "601 45 OpenCE 1.0.9a"
    assert read("build-534", "Build 534 (d75a850)") == "534 45 OpenCE build 534"
    assert read("build-601", "OpenCE 1.0.9\nother") == "601 45 OpenCE build 601"
    for tag in ("build-601a", "build-0", "build--2", "v1.0.9", "build-" + "9" * 25):
        assert not read(tag, "OpenCE 1.0.9")
