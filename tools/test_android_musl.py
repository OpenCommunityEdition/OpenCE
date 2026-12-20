"""Exercise Android dependency acquisition without contacting the mirrors."""

import hashlib
import io
from pathlib import Path
import subprocess
import sys
import tarfile
from types import SimpleNamespace

import pytest

from tools import android_build as android, ci_build


@pytest.fixture
def musl(tmp_path, monkeypatch):
    monkeypatch.chdir(tmp_path)
    archive = android.THIRD_PARTY / (android.MUSL_DIR.name + ".tar.gz")
    archive.parent.mkdir(parents=True)
    android.SDL_DIR.mkdir()
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode="w:gz") as tar:
        tar.addfile(tarfile.TarInfo(android.MUSL_DIR.name + "/VERSION"))
    contents = data.getvalue()
    monkeypatch.setattr(android, "MUSL_SHA256", hashlib.sha256(contents).hexdigest())
    calls = []
    run = subprocess.run

    def download(command, **kwargs):
        if command[0] == "git":
            return subprocess.CompletedProcess(command, 0)
        if command[0] != "curl":
            return run(command, **kwargs)
        calls.append(command)
        target = Path(command[command.index("-o") + 1])
        if len(calls) == 1:
            target.write_bytes(b"incomplete")
            raise subprocess.CalledProcessError(28, command)
        target.write_bytes(b"wrong data" if len(calls) == 2 else contents)
        return subprocess.CompletedProcess(command, 0)

    monkeypatch.setattr(subprocess, "run", download)
    return archive, contents, calls


def test_mirrors_and_cached_archive(musl):
    archive, contents, calls = musl
    archive.write_bytes(b"corrupt cache")
    android.fetch_third_party()
    assert archive.read_bytes() == contents
    assert (android.MUSL_DIR / "VERSION").is_file()
    assert [call[-1] for call in calls] == list(android.MUSL_URLS[:3])
    for call in calls:
        assert call[call.index("--connect-timeout") + 1] == "10"
        assert call[call.index("--max-time") + 1] == "60"
    # A fresh runner gets only the tarball.
    (android.MUSL_DIR / "VERSION").unlink()
    android.MUSL_DIR.rmdir()
    android.fetch_third_party()
    assert (android.MUSL_DIR / "VERSION").is_file()
    assert len(calls) == 3


def test_no_verified_source(musl, monkeypatch):
    archive, _, calls = musl
    monkeypatch.setattr(android, "MUSL_SHA256", "0" * 64)
    with pytest.raises(OSError, match="musl"):
        android.fetch_third_party()
    assert [call[-1] for call in calls] == list(android.MUSL_URLS)
    assert list(archive.parent.iterdir()) == [android.SDL_DIR]


def test_interrupted_extraction(musl, monkeypatch):
    archive, contents, _ = musl
    archive.write_bytes(contents)

    def interrupted(command, **kwargs):
        assert command[0] == "tar"
        (Path(command[-1]) / android.MUSL_DIR.name).mkdir()
        raise subprocess.CalledProcessError(1, command)

    monkeypatch.setattr(subprocess, "run", interrupted)
    with pytest.raises(subprocess.CalledProcessError):
        android.fetch_third_party()
    assert set(archive.parent.iterdir()) == {archive, android.SDL_DIR}


def test_required_android_reports_download_failure(tmp_path, monkeypatch):
    def offline():
        raise OSError("musl download failed")

    monkeypatch.setattr(android, "fetch_third_party", offline)
    sln = SimpleNamespace(android_ndk=tmp_path)
    with pytest.raises(SystemExit, match="musl download failed"):
        android.generate_android_build(None, sln, required=True)
    android.generate_android_build(None, sln)


@pytest.mark.parametrize("platform", ci_build.OUTPUTS)
def test_ci_configures_android_only_for_android(platform, monkeypatch):
    def configure(command):
        assert ("--android=on" if platform == "android" else "--android=off") in command
        raise SystemExit("end of configure test")

    monkeypatch.setattr(sys, "argv", ["ci_build.py", platform, "debug"])
    monkeypatch.setattr(ci_build, "run", configure)
    with pytest.raises(SystemExit, match="end of configure test"):
        ci_build.main()
