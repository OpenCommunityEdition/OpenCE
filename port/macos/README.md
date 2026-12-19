# OpenCE on Apple Silicon

The Apple Silicon client uses Metal and OpenCE's game, menus, server browser,
map sharing and network protocol.

## Download and play

Look for `halo-macos-release.zip` on the [release page](https://github.com/OpenCommunityEdition/OpenCE/releases).
The ZIP targets macOS 26 on Apple Silicon.
It has an ad hoc signature and has not been notarized by Apple. macOS may
block it on first launch. You can also [build from source](#build-from-source).

To verify the download, put the ZIP, `SHA256SUMS` and `SHA256SUMS.sig`
from the same release in one folder. From that folder,
use OpenSSL 3 and a trusted checkout of OpenCE to verify the project's
signature and then the ZIP.

```sh
sh /path/to/OpenCE/tools/release_sign.sh verify SHA256SUMS &&
  grep '  halo-macos-release\.zip$' SHA256SUMS | shasum -a 256 -c -
```

Extract the ZIP, copy `OpenCE.app` to Applications and open it. To update,
quit the game and replace the app. Your maps and saves are stored separately.

## Build from source

Install the Xcode Command Line Tools and Homebrew. From the repository root, run

```sh
brew install python ninja llvm@22 lld@22 sdl3
python3 tools/macos_build.py
open build/macos/OpenCE.app
```

The build expects Homebrew in `/opt/homebrew`. The first build fetches the
same pinned SDL headers and musl sources as OpenCE's ARM client. It needs
internet access. The build uses the public headers under `port/include/xdk`.
No Xbox SDK or Android SDK is needed.

## First launch

On first launch, choose your original Xbox Halo disc image (`.iso` or
`.xiso`). The importer extracts the maps locally. You can also import
from Terminal before the first launch.

```sh
build/macos/OpenCE.app/Contents/MacOS/OpenCE --import "/path/to/Halo.xiso.iso"
```

The app is signed locally and includes the game executable, Metal renderer,
SDL runtime and network configuration. You can copy it to Applications.
The maps, `custom_maps`, `config.toml`, `save` and `debug.txt` live in
`~/Library/Application Support/OpenCE`. Rebuilding the app leaves that folder
alone. Halo OG uses a separate folder.

Open **Multiplayer** and select an Internet game in the server browser. A
server may offer to download a custom map. As with other clients, the
server's version and required content have to be compatible. See the
[networking guide](../linux/NETCODE.md) for the protocol.

The client accepts an SDL gamepad or keyboard and mouse. F11 switches
between fullscreen and windowed mode. F12 releases or captures the mouse.
Metal supports the original picture, native Retina resolution and percentage
scaling through `display.resolution_scaling`. Use `original` for 480 lines.
The renderer also supports FXAA at startup. Newer desktop effects such as
modern shadows, bloom and HDR are unavailable. Some shared settings may
still appear in the menus. Dedicated server hosting, the desktop updater
and Intel Macs are outside this target. MCC maps and voice chat are unverified.

## Implementation

The native host, compiler pass and Metal backend are adapted from
[Halo OG at b8bf0e42a](https://github.com/pfista/halo-og/tree/b8bf0e42ab6d5db5a8ace6da370a32133183fa71)
under AGPL-3.0-or-later, with earlier contributions retaining their original
terms. The Mac target uses OpenCE's 32-bit ARM guest sources and build rules.
The LLVM pass preserves 32-bit game addresses in a separate virtual memory
region. The host runs the compiled ARM instructions directly. The guest
translates Xbox render state and shader programs into Metal commands and
Metal Shading Language. The native host submits these to the SDL Metal view.
The Mac target links no ANGLE, EGL or OpenGL renderer.

## Release builds

In public repositories the [Build workflow](../../.github/workflows/build.yml)
runs macOS alongside Linux, Windows, Android and web on pushes that change more
than Markdown and on manual runs. The standard `macos-26` runner builds both
`halo-macos-debug.zip` and `halo-macos-release.zip`. It extracts each app and
checks its signature, architecture and dependencies. CI needs no game data
and does not test gameplay.

To try a branch without publishing, use **Actions → Build → Run workflow**
and select a branch other than `main`. Both ZIPs are available for three days.
On `main`, publication waits for every platform to pass. Both Mac ZIPs use
the same build number and `SHA256SUMS` as the other downloads.

## Check a build

Compile and run the Metal shader regression test without game data.

```sh
clang -fobjc-arc -DXGPU_SHADER_STANDALONE -Iport/macos/metal \
  port/macos/tests/projected_textures.m port/macos/metal/nv2a_psh.c \
  port/linux/src/xgpu_text.c -framework Foundation -framework Metal \
  -o build/macos/projected_textures
build/macos/projected_textures
codesign --verify --deep --strict build/macos/OpenCE.app
```

After importing the maps, run a local game with bots using a temporary save
folder. The log should report game ticks and a clean exit. This test uses
the real Metal renderer and leaves Internet play off.

```sh
root=$(mktemp -d)
ln -s "$HOME/Library/Application Support/OpenCE/maps" "$root/maps"
HALO_DATA_ROOT="$root" HALO_HIDDEN_WINDOW=1 HALO_NET_ONLINE=false \
  HALO_NETWORK_TEST=local:bloodgulch:slayer HALO_NETWORK_TEST_START=3 \
  HALO_BOTS=4 HALO_TEST_INPUT=bot:1 HALO_EXIT_AFTER=35 \
  build/macos/OpenCE.app/Contents/MacOS/OpenCE
```
