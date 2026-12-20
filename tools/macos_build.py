#!/usr/bin/env python3
"""Build OpenCE for Apple Silicon. Run from the repository root."""
import argparse
from pathlib import Path
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import talking_timer_pack
from tools.ci_build import configure_macos, copy_licenses
from tools.release import version_key
from tools.linux_build import (MBEDTLS_DIR, MINIUPNPC_DEFINES, MINIUPNPC_DIR, ZLIB_DEFINES, ZLIB_DIR,
                               ZLIB_SOURCES, mbedtls_sources, miniupnpc_sources)

BUILD = Path("build/macos")
MAC = Path("port/macos")
ANDROID = Path("port/android")
LINUX = Path("port/linux/src")
SDL = Path("/opt/homebrew/opt/sdl3")


def host_build(n, table, image):
    flags = ["-arch arm64", "-O2", "-g", "-Wall", "-DHALO_MACOS=1", "-DHALO_MACOS_NATIVE_METAL=1", "-D_DARWIN_C_SOURCE",
             "-DMBEDTLS_THREADING_C", "-DMBEDTLS_THREADING_PTHREAD",
             "-I.", "-Iport/macos/host", "-Iport/android/include", "-Iport/android/host", "-Iport/linux/src",
             f"-I{SDL}/include", f"-I{ZLIB_DIR}", f"-I{MBEDTLS_DIR}/include",
             f"-I{MBEDTLS_DIR}/library"]
    n.rule(name="macos_cc", command="clang -MMD -MF $out.d $flags -c $in -o $out", depfile="$out.d",
           deps="gcc", description="MAC CC $out")
    objects = []

    def compile(source, extra=()):
        if source.suffix == ".mm":
            extra = ["-std=c++17", "-fobjc-arc", "-fblocks"]
        obj = BUILD / "obj" / source.with_suffix(".o")
        n.build(outputs=obj, rule="macos_cc", inputs=source, variables={"flags": " ".join([*flags, *extra])})
        objects.append(obj)

    for source in sorted((MAC / "host").glob("*")):
        if source.suffix in (".c", ".s", ".m", ".mm"):
            compile(source, [f"-I{MINIUPNPC_DIR}/include", f"-I{MINIUPNPC_DIR}/src", *MINIUPNPC_DEFINES]
                    if source.stem == "posix_upnp" else [])
    compile(table)
    for name in ("posix_mcc_preview", "posix_mcc_share", "workshop_authors", "server_json",
                 "posix_dtls", "posix_update", "xiso"):
        compile(LINUX / f"{name}.c")
    for source in sorted((ANDROID / "host").glob("steam_*.c")):
        compile(source, ["-w"] if source.stem == "steam_unpack" else [])
    compile(ANDROID / "host/host_mcc_hash.c")
    compile(ANDROID / "host/host_https.c")
    for source in mbedtls_sources():
        compile(source, ["-w"])
    for source in miniupnpc_sources():
        compile(source, ["-w", f"-I{MINIUPNPC_DIR}/include", f"-I{MINIUPNPC_DIR}/src", *MINIUPNPC_DEFINES])
    for name in ZLIB_SOURCES:
        compile(ZLIB_DIR / name, ["-w", *ZLIB_DEFINES])
    n.rule(name="macos_link",
           command=f"clang++ -arch arm64 -o $out $in -L{SDL}/lib -lSDL3 -framework Cocoa -framework Metal "
                   "-framework QuartzCore -Wl,-rpath,@executable_path/../Frameworks "
                   "-Wl,-headerpad_max_install_names", description="MAC LINK $out")
    binary = BUILD / "OpenCE"
    n.build(outputs=binary, rule="macos_link", inputs=objects)
    timer = talking_timer_pack.build(n, "macos", BUILD)
    n.build(outputs="macos", rule="phony", inputs=[binary, image, timer])


def run(*args):
    subprocess.run(args, check=True)


def bundle_icon(app, resources):
    source = Path("port/assets/icon/opence-icon.png")
    iconset = app.parent / "OpenCE.iconset"
    iconset.mkdir()
    for size in (16, 32, 128, 256, 512):
        for factor in (1, 2):
            pixels = size * factor
            if pixels > 512:
                continue
            suffix = "@2x" if factor == 2 else ""
            icon = iconset / f"icon_{size}x{size}{suffix}.png"
            subprocess.run(["sips", "-z", str(pixels), str(pixels), source, "--out", icon],
                           check=True, stdout=subprocess.DEVNULL)
    run("iconutil", "-c", "icns", iconset, "-o", resources / "OpenCE.icns")


def package(app):
    contents = app / "Contents"
    resources = contents / "Resources"
    frameworks = contents / "Frameworks"
    binary = contents / "MacOS/OpenCE"
    for path in [resources, frameworks, binary.parent]:
        path.mkdir(parents=True)
    shutil.copy2(BUILD / "OpenCE", binary)
    lib = frameworks / "libSDL3.0.dylib"
    source = SDL / "lib" / lib.name
    old = subprocess.check_output(["otool", "-D", source], text=True).splitlines()[1].strip()
    shutil.copy2(source, lib)
    lib.chmod(0o755)
    run("install_name_tool", "-id", f"@rpath/{lib.name}", lib)
    run("install_name_tool", "-change", old, f"@rpath/{lib.name}", binary)
    run("codesign", "--force", "-s", "-", lib)
    for source in [BUILD / "opence_guest.elf", BUILD / "talking-timer.bin", Path("port/assets/network/brokers.txt")]:
        shutil.copy2(source, resources)
    copy_licenses(resources, "macos")
    shutil.copy2(SDL / "LICENSE.txt", resources / "SDL3-LICENSE.txt")
    bundle_icon(app, resources)
    number = os.environ.get("HALO_BUILD_NUMBER", "1")
    version = os.environ.get("HALO_BUILD_VERSION") or "1.0.0"
    # The release title can end in a letter. Finder expects three numeric components.
    short_version = ".".join(map(str, version_key(version)[:3]))
    info = dict(CFBundleIconFile="OpenCE.icns", CFBundleName="OpenCE", CFBundleExecutable="OpenCE", CFBundleIdentifier="local.opence.macos",
                CFBundlePackageType="APPL", CFBundleVersion=number, CFBundleShortVersionString=short_version,
                NSHighResolutionCapable=True, NSMicrophoneUsageDescription="Use your microphone for voice chat in OpenCE.",
                NSLocalNetworkUsageDescription="Find and join OpenCE games on your network.")
    (contents / "Info.plist").write_bytes(plistlib.dumps(info))
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    title = f"OpenCE {version} (build-{number})" if os.environ.get("HALO_BUILD_VERSION") else "OpenCE"
    (resources / "BuildInfo.txt").write_text(f"{title} {revision}\nApple Silicon, native Metal\n")
    run("codesign", "--force", "-s", "-", app)
    run("codesign", "--verify", "--deep", "--strict", app)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--debug", action="store_true", help="Keep game assertions enabled")
    mode.add_argument("--configured", action="store_true", help="Use the configuration from tools/ci_build.py")
    args = parser.parse_args()
    os.chdir(ROOT)
    run(sys.executable, "tools/macos_setup.py")
    if not args.configured:
        configure_macos(debug=args.debug)
    run("ninja", "-j", str(min(os.cpu_count() or 4, 16)), "macos")
    output = BUILD / "OpenCE.app"
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        app = Path(tmp) / output.name
        package(app)
        if output.exists():
            shutil.rmtree(output)
        app.rename(output)
    print(f"Run with open {output}")


if __name__ == "__main__":
    main()
