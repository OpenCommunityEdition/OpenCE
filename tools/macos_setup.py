#!/usr/bin/env python3
"""Prepare public Mac build dependencies; never downloads game data or the XDK."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/macos"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plugin", action="store_true", help="Compile the LLVM pointer adapter")
    args = parser.parse_args()
    llvm = Path(os.environ.get("HALO_MACOS_LLVM_BIN", "/opt/homebrew/opt/llvm@22/bin"))
    version = subprocess.check_output([llvm / "llvm-config", "--version"], text=True).strip()
    if version.split(".")[0] != "22":
        raise RuntimeError("The compiler pass requires LLVM 22")
    if args.plugin:
        flags = shlex.split(subprocess.check_output(
            [llvm / "llvm-config", "--cxxflags", "--ldflags", "--libs", "core", "passes"], text=True))
        subprocess.run([llvm / "clang++", "-shared", "-fPIC", "port/macos/compiler/guest_rebase.cpp",
                        "-o", BUILD / "guest_rebase.dylib", *flags], check=True)
        return
    toolchain = BUILD / "toolchain"
    binary = toolchain / "bin"
    binary.mkdir(parents=True, exist_ok=True)
    for name, path in [("llvm-ar", llvm / "llvm-ar"), ("ld.lld", Path("/opt/homebrew/opt/lld@22/bin/ld.lld"))]:
        if not path.exists():
            raise RuntimeError(f"Missing {path}. Install llvm@22 and lld@22 with Homebrew.")
        link = binary / name
        if not link.exists():
            link.unlink(missing_ok=True)
            link.symlink_to(path)
    print(f"Apple build dependencies ready (LLVM {version})")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"Setup failed: {error}", file=sys.stderr)
        sys.exit(1)
