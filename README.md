<p align="center">
  <img src="port/assets/icon/opence-icon.png" alt="OpenCE" width="240">
</p>


<p align="center">
  <a href="https://github.com/OpenCommunityEdition/OpenCE/releases/latest"><img src="https://img.shields.io/github/v/release/OpenCommunityEdition/OpenCE?display_name=release&label=Download&style=for-the-badge" alt="Download"></a>
  <a href="https://halocombatevolved.com/"><img src="https://img.shields.io/badge/Play-in_browser-blue?style=for-the-badge" alt="Play in browser"></a>
  <a href="https://discord.gg/9gqcHyr5km"><img src="https://img.shields.io/badge/Discord-join-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a>
  <a href="https://zenith.hosting/host/opence"><img src="https://cdn.zenith.hosting/buttons/deploy-with-zenith.svg" alt="Deploy with Zenith" height="28"></a>
</p>

<h2 align="center">
Halo: Combat Evolved for Linux, Windows, macOS, Android and the web
</h2>

<p align="center">
<a href="https://github.com/OpenCommunityEdition/OpenCE">OpenCommunityEdition/OpenCE</a> is the Halo: Combat Evolved Xbox decompilation project targeting Linux, 
Windows, macOS on Apple Silicon, Android and web browsers.
  <br>
  <br>
  <strong>No game data is included. You need your own copy of Halo: Combat Evolved for the original Xbox to get started.</strong>
</p>
<hr>
<p align="center">
  Halo is a trademark of Microsoft. OpenCE is a fan project, not made or endorsed by Microsoft, Bungie, 343 Industries, or Halo Studios, and does not include any game assets or content.
</p>
<hr>
<br>

## Getting started

1. Download a [**release build**](https://github.com/OpenCommunityEdition/OpenCE/releases) for your platform. Debug builds are intended for troubleshooting and stop when an assertion fails.
2. Start `OpenCE.exe` on Windows, `opence` on Linux or `OpenCE.app` on an Apple Silicon Mac. On Android, install `OpenCE.apk`. Browser players use the site's import prompt.
3. Select your Xbox Halo disc image (`.iso` or `.xiso`) when prompted. OpenCE extracts the Xbox maps and starts the game. On Windows and Linux, you can also place the image beside the executable.

For Apple Silicon, download `halo-macos-release.zip`.
See the [Mac guide](port/macos/README.md) for signature checks, installation and building from source.

**Upgrading an existing installation**

On Windows and Linux, close the game and extract the whole release over your existing installation. Keep both executables. Existing shortcuts and scripts can still start `halo.exe` or `halo`, which launches OpenCE from the same folder. Your maps, settings and saves stay where they are. The updater needs write access to the game folder. You can run the game from a folder you own without administrator rights.

To roll back on desktop, close the game and restore the previous release together with its matching libraries. On Android, install the signed update over the existing app. Uninstalling the app deletes its data.

Xbox data goes in `maps`. Custom Edition and MCC content use their own folders:

| Content | Folder in the game data directory |
| --- | --- |
| Original Xbox maps | `maps` |
| Halo Custom Edition maps | `custom_maps` |
| MCC maps and packages | `mcc_maps` |

Keep these folders separate. Halo PC or MCC data does not replace the Xbox data needed to start OpenCE.

For installation, controls and platform requirements, see the [Windows](port/windows/README.md), [Linux](port/linux/README.md), [macOS](port/macos/README.md), [Android](port/android/README.md) or [browser](port/web/README.md) guide. Settings are available in the menus and `config.toml`.

Each release also has `SHA256SUMS` for the initial downloads and
`SHA256SUMS.sig`, that file's Ed25519 signature by the project's release
key, whose public key is [deploy/release-key.pub](deploy/release-key.pub).
`sha256sum -c --ignore-missing SHA256SUMS` checks the downloads, and
`tools/release_sign.sh verify SHA256SUMS` (OpenSSL 3) the signature.

The Linux README also covers the controls, every setting and the multiplayer features. These are almost the same on all platforms. The settings are in `config.toml` next to the game, and many are in the menus too.

The Arch-based distribution release is available on the [AUR](https://aur.archlinux.org/packages/opence-bin).

## MCC maps and campaigns

OpenCE supports Halo 1 MCC maps, including Workshop multiplayer maps and campaign packages. Compatibility is experimental; some maps or scripted features may not work correctly.

### Windows and Linux

1. Install Halo: Combat Evolved through your copy of MCC on Steam.
2. Subscribe to the Halo 1 Workshop maps or campaigns you want and let Steam finish downloading them.
3. Start OpenCE and open the MCC map or campaign selector.

**Steam Discovery and Campaign Missions are enabled by default.** Existing configurations retain your previous choices. Find these settings under **Settings > Online > Map Sharing > MCC Packages** in Modern menus, or **Settings > Network Setup > Map Sharing > MCC Packages** in the other menu styles.

OpenCE reads installed Workshop packages directly. When a map needs MCC's shared base resources, it can also read them directly from your installed MCC copy. **You do not normally need to extract or copy those resources yourself.** Package-supplied resources take priority, and Steam does not need to stay open while you play.

If a newly downloaded package is missing, reopen the map list or restart OpenCE. If your Steam installation is not detected, set its installation or library folder in the existing `[paths]` section of `config.toml`:

```toml
[paths]
steam = 'C:\Steam'
```

### Android

Download MCC's shared files and Halo 1 Workshop maps directly in OpenCE:

1. Open **Settings > Online > Steam Workshop** in Modern menus, or **Settings > Network Setup > Steam Workshop** in the other menu styles.
2. Sign in with a Steam account that owns **Halo: The Master Chief Collection** and **Halo: Combat Evolved Anniversary**, then complete Steam Guard approval if requested.
3. Use **MCC File Status** to download the shared resources, then **Browse Workshop** to find and install Halo 1 maps or campaigns.

When you join an MCC game while signed in, OpenCE can install its Workshop package and missing shared resources directly from Steam. It checks the package against the host's copy; if it differs or the download fails, the existing host-download prompt remains available. See the [Steam Workshop guide](docs/steam_workshop.md).

**Manual installation remains a fallback:** copy a complete Workshop package folder or ZIP from your PC. Quit OpenCE, long-press its launcher icon, choose **Import MCC maps**, then select **Workshop package**. Import required base resources using **Singleplayer shared resources** or **Multiplayer shared resources**. See the [Android import guide](port/android/README.md#importing-mcc-packages).

Workshop packages are stored on your PC under `steamapps/workshop/content/976730/<workshop ID>`. Keep their maps, package resources, JSON metadata and artwork together.

### Browser

Import your Xbox data first, then use **Custom maps** to import CE files or an MCC package folder. See the [browser import guide](port/web/README.md#custom-edition-and-mcc-imports) for supported layouts and storage limits.

### Local installation

Copy the complete downloaded Workshop folder from `steamapps/workshop/content/976730/<workshop ID>` into `mcc_maps`. Keep its contents unchanged: OpenCE reads the nested maps, metadata and previews, showing the authored mod and level names instead of the numeric folder name. Steam Discovery is not required for local packages.

The manual method still works: create `mcc_maps/MyCampaign` and place `.map` files directly inside it, with any supplied `bitmaps.map` and `sounds.map`. Metadata and previews are optional; without them, the menu uses folder/map names and its placeholder picture. Do not mix resources from different packages.

If Steam Discovery is unavailable or disabled, required base resources can be copied from your MCC installation into these locations:

| MCC installation file | OpenCE destination |
| --- | --- |
| `halo1/maps/bitmaps.map` | `mcc_maps/_shared/singleplayer/bitmaps.map` |
| `halo1/maps/custom_edition/bitmaps.map` | `mcc_maps/_shared/multiplayer/bitmaps.map` |
| `halo1/maps/custom_edition/sounds.map` | `mcc_maps/_shared/multiplayer/sounds.map` |

These are MCC's resources, including its own `custom_edition` directory. Self-contained packages do not need shared resources. See the [package layout guide](docs/mcc_maps.md#installation-and-menus) for manual layouts and supported metadata.

### Selecting a map

Choose **MCC Singleplayer** or **MCC Multiplayer** in the Level Select menu, open the package and select a level on the default PC menu. This is unfortunately not possible on the original Xbox menu.

Campaign Missions is on by default and uses the package's metadata for mission order and progression. Supported titles and previews appear automatically.

## Custom Edition maps

Put maps directly in `custom_maps` or group them one folder deep, such as `custom_maps/Friday Night/icefields.map`. Choose **Custom Edition** in the map list, open a folder to see its maps and press Back to return to the list.

Keep `bitmaps.map`, `sounds.map` and `loc.map` together at the top of `custom_maps` if you supply them yourself. Windows and Linux can also [find the shared files](docs/custom_edition_caches.md) in a Custom Edition or MCC installation.

The Gearbox multiplayer maps, such as Ice Fields and Death Island, can also be copied from your Custom Edition installation. They are not bundled with OpenCE. Maps that require OpenSauce are unsupported.

See the [Custom Edition guide](docs/custom_edition_caches.md) for format support and limitations.

## Playing online

- **Supports up to 128 players** on up to 128 machines and up to 4 players on each device in split screen.

- **Every platform plays together:** Windows, Linux, Android and the browser all support cross-play! On a local network, the native builds can play LAN. Browser players can play each other in rooms over WebRTC ([port/web/README.md](port/web/README.md)).

- **Peer-to-peer internet hosting:** join through the server browser or an invite link. A host lists a game as public in the server browser, or keeps it private for players with the invite link. With the Discord integration, the host can also send the invite through Discord.

- **Online co-op campaign:** with settings for friendly fire, player collisions and the number of enemies as a multiplier based on per player or static. 

- **New gametypes:** SWAT, Infection, Gun Game, Headhunter and Hardcore (Slayer, CTF, Oddball and King), in Select Gametype's OPENCE bank; Edit Gametypes' OPENCE OPTIONS gives any gametype their rules ([port/linux/README.md](port/linux/README.md), "OpenCE gametypes").

- **Voice & text chat:** push to talk (V) or an open microphone (can be changed in the menu's audio settings). Press T for text chat.

- **Map sharing:** a player who does not have the game's Custom Edition map downloads it from the other players.

- **Moderation:** the host can kick and ban players from the scoreboard menu or the `kick` and `ban` console commands. Players can vote to kick. 

- **Scrollable Scoreboard:** the mouse wheel or PageUp / PageDown scrolls through list of players in large multiplayer lobbies. 

- **A new netcode:** each machine moves its own player at once, and the host makes the decision for the game. Refer to [port/linux/NETCODE.md](port/linux/NETCODE.md).

- **Official dedicated server hosting:** [Zenith Hosting](https://zenith.hosting/host/opence) is the official host for OpenCE Fleet. Get your own dedicated servers in one click, managed from one dashboard.

[![Deploy with Zenith](https://cdn.zenith.hosting/buttons/deploy-with-zenith.svg)](https://zenith.hosting/host/opence)

### Hosting and sharing

The host's existing **Map Sharing** setting covers both Custom Edition maps and MCC packages. It is enabled by default. There is no separate **Share MCC Packages** option or manual package approval list to configure.

- **Custom Edition:** missing maps and required CE resource files can download from the game's players.

- **MCC:** Android players signed in with Steam can download Workshop packages directly from Steam. Otherwise, the joining player is offered a download from the host. Workshop packages can also offer a link to their Steam page, with a browser fallback on desktop.

- **MCC base resources stay local:** packages may depend on them, but those shared base files are not supplied by the host. Each player needs matching local resources, discovered from MCC on desktop, downloaded from Steam or imported on Android, or imported in the browser.

Downloaded MCC packages are validated before use. **Download Maps** controls whether a joining player accepts map downloads; transfers from the host ask for confirmation. Steam installs can update an existing Workshop package.

### Dedicated servers

Run `opence --server` (`OpenCE.exe --server` on Windows). Dedicated servers support Xbox, Custom Edition and MCC maps, including MCC campaign co-op. Use `sv_maps` to list available maps and their paths.

See the [dedicated server guide](docs/dedicated_server.md) for setup, rotations, administration and deployment. OpenCE also documents [Zenith Hosting](https://zenith.hosting/host/opence) for managed dedicated servers.

## Customising the game

Settings include display and frame-rate options, FOV, smooth motion, controller bindings, touch controls, menu styles and optional visual effects. The [settings reference](port/linux/README.md) lists their defaults and platform availability.

**Display**

| Option | What it does | Default |
| --- | --- | --- |
| DISPLAY MODE, RESOLUTION, WINDOW SIZE | Fullscreen, borderless or windowed, at any resolution (F11 switches) | Borderless, at the display's resolution |
| RESOLUTION SCALING | Draw at the window's resolution, or at the Xbox's 640x480 and scale it up | Native resolution |
| V-SYNC, FRAME RATE LIMIT | Wait for the display, or run free up to a frame cap; works with G-Sync and FreeSync | V-sync on |
| SMOOTH MOTION | A frame for every refresh of the display (60, 120, 240 Hz and more), blended between the game's 30 ticks a second | On |
| COLOR DEPTH | Choose 10-bit SDR for smoother skies, fog and glows on a compatible display (Windows and Linux). Restart to apply. | 8-bit |
| DITHERING | Hides the steps in skies, fog and glows in a fine grain, on any display (Windows and Linux; under Graphics > Screen Effects) | Off |
| INSTANT AIM | In first person, the view turns the frame the mouse moves, not up to two ticks later | On |
| MAIN MENU | Custom Edition's menus, or the original Xbox menus (no server browser, internet play or these settings there; Y or Tab on the Xbox main menu switches back) | PC |
| FOV, VIEWMODEL FOV | Field of view of the view and of the weapon and hands, from 80 to 150 degrees | Stock |

**Image quality**

| Option | What it does | Default |
| --- | --- | --- |
| ANTI-ALIASING | FXAA, SMAA, MSAA or SSAA | Off, as on the Xbox |
| TEXTURE FILTERING | Anisotropic filtering, from 2 to 16 - provides sharper floors, walls and terrain at an angle | Off, as on the Xbox |
| PER-PIXEL LIGHTING | Lights models for each pixel, without the facets of the Xbox's per-vertex lighting | Off |
| MODEL DETAIL | Keep more model detail at a distance at high resolutions, or always the most detailed | Stock |
| HIGH-RES HUD, HIGH-RES TEXT | The HUD from hand-drawn redraws at 8x the size, and text in the Overpass font, sharp at any resolution | On |

**Dynamic lighting and dynamic shadows**

| Option | What it does | Default |
| --- | --- | --- |
| DYNAMIC LIGHTING | Choose which projectiles, muzzle flashes, shields and vehicles light nearby surfaces under Video Setup → Graphics → Dynamic Lighting | Off |
| SHADOW MODE | Under Graphics → Shadows on desktop, choose Hard for crisp edges or Soft for filtered edges. Enabled lights can cast shadows across objects and level geometry. The mode takes effect on the next map load | Classic |
| SHADOW RESOLUTION | Classic object shadows scale up to 1024 pixels. Hard and Soft offer 128, 256, 512, 1024 or 2048 pixels per side | 128 |
| SUN SHADOWS, DISTANT SUN SHADOWS | Cast shadows in the direction of the map’s sun. Distant Sun Shadows extends their reach, including when zoomed in | Off |

**Extras**

| Option | What it does | Default |
| --- | --- | --- |
| LEGS | See your own legs when you look down in first person | Off |
| ARM SHIELDS | The energy shield's flare on your first-person arms too | Off |
| SHIELD GLOW, GLOW INTENSITY | Energy shields light up what is around them as they flare | Off |
| SHIELD LOOK | Enhanced adds electrical arcs and a recharge flare to stock player shields | Classic |
| OVERSHIELD | The overshield's own color, rising up the body as it charges | Off |
| PASSENGER THIRD PERSON | Third-person view for Warthog and Scorpion passengers (Campaign-only) | Off |

## Mods

Open **Mods** in the PC menus. Switch tabs with Q and E, the controller bumpers or a click or tap. Your selection and unsaved changes carry over when you switch.

- [**Installed Mods**](docs/mods.md#the-mods-menu) lets you turn mods on or off and change their order. The top mod takes priority. New mods start enabled. Open **Conflict** to check an incompatibility before turning a mod on.
- [**Community Maps**](docs/mods.md#community-maps) refreshes all sources when you open it by default. Choose **Filters > Catalogue > Offline** and **OK** to search installed Custom Edition maps and cached listings offline. OpenCE checks each download against the signed catalogue before installing it.

Put each [mod](docs/mods.md#a-mods-folder) in its own folder under `mods` with a `mod.toml`, a `tags` folder of Halo PC tag files and an optional PNG, JPEG or BMP preview. Mods apply to Xbox and Custom Edition maps. MCC packages use their own resources.

Downloads go into `custom_maps/Community Maps` by default. You can choose a different folder before confirming. [**Manage > Remove**](docs/mods.md#removing-a-map) removes one verified download and leaves the other maps in place. Supply your own [Custom Edition shared files](docs/custom_edition_caches.md).

## Building and contributing

Install Python, Ninja and the tools listed in your platform's guide, then run:

```sh
python configure.py --release
ninja windows
```

Use `ninja linux`, `ninja android_apk` or `ninja web` for the other platforms. Add `--portable` when configuring native builds intended for other computers. The Xbox SDK is not required.

Start with the [code reader's guide](docs/reading/README.md), [repository requirements](AGENTS.md) and [coding standards](CODINGSTANDARDS.md). Platform guides cover build options; the repository requirements list the regression checks.

Release downloads include `SHA256SUMS` for verification. Where signing is configured, verify `SHA256SUMS.sig` with `tools/release_sign.sh verify SHA256SUMS` using OpenSSL 3 and the [release key](deploy/release-key.pub).

### Publishing a release

Title the pull request into `main` with the version, for example `OpenCE 1.0.9` or `OpenCE 1.0.9a`.
An optional `release` or `hotfix` after the version stays out of the release title.
Versions increase in order from `1.0.9` to `1.0.9a`, `1.0.9b`, then `1.0.10`.

Write the changelog in the PR description. To keep instructions for reviewers out of the
release notes, put them above a `# Changelog` or `# OpenCE 1.0.9 Changelog` heading.
Everything below that heading is published. Without one, the whole description is published.

After the merge, the Build workflow reads the PR once and publishes when Linux, Windows,
[macOS](port/macos/README.md#release-builds), Android and web pass.
The `build-<number>` tag keeps older installations and dedicated servers updating.
If a push to `main` has no matching release PR, publication stops. For an emergency release,
run Build on `main` with both the version and changelog inputs.

## Credits

The decompilation is of the Xbox build 2342 (`cachebeta.exe`, SHA-256
`4cc87b45f721270392a96f1674ed2b5cd4a7bb4355faeab4531d1cf1884d9520`).
OpenCE starts from the decompilation of
[bnunu/halo-1](https://github.com/bnunu/halo-1), which is a fork of
[punpckhdq/halo](https://github.com/punpckhdq/halo). The artists of the
high-res redraws are in [AUTHORS.md](AUTHORS.md). The maintainers of OpenCE are Jonas Volman (@bnunu), MrBruh (@cybersecurity), Chester (@chestahh) and Guven (@GuvenHuso). Everyone else who has contributed is on the
[contributors page](https://github.com/OpenCommunityEdition/OpenCE/graphs/contributors).

The high-res HUD (the HIGH-RES HUD setting) is built on the HUD work of
Aerocatia and Jessie in
[Halo PC Restored](https://github.com/Aerocatia/halopc-restored); many
thanks to both of them for it.

## Licence

OpenCE is free software: you can give it to others and change it under the
terms of the GNU Affero General Public License as published by the Free
Software Foundation, version 3 of the License or (at your option) any later
version (`AGPL-3.0-or-later`). It comes with no warranty. The full text is in
[LICENSE](LICENSE).

- **From the change.** The AGPL applies from the commit that made the change,
  and to each release built from that commit or a later one. Earlier
  releases, and the source at every earlier commit, were released under
  [CC0 1.0](LICENSES/CC0-1.0.txt) and stay that way.

- **What OpenCE builds on.** The decompilation of
  [punpckhdq/halo](https://github.com/punpckhdq/halo) is under the AGPL 3.0
  from 17 October 2026, and under CC0 1.0 before that date.
  [bnunu/halo-1](https://github.com/bnunu/halo-1) is under CC0 1.0.

- **Contributions** are under `AGPL-3.0-or-later`. A change taken from a
  project under GPL 3.0 keeps that licence and its notices; the GPL 3.0 and
  the AGPL 3.0 let the two be combined (section 13 of each).

- **Hosts and servers.** If you change the game and let other persons play
  with your version over a network (for example, as the host of an internet
  game, or on a web site), the AGPL asks you to offer them the source of
  your version (section 13). The game as released has its source here, and
  each release's source is its tag (`build-<n>`).

- **Third-party code, fonts and art** keep their own licences, which are
  next to them (`port/third_party`, `port/assets/fonts`,
  `port/assets/icons`, `port/assets/text_filter`). The release downloads and
  the web site's `licenses.txt` carry their notices.

- **The talking timer's voice** is recorded by Rose on Toast
  (https://www.instagram.com/NyxFinSharkCat/), under CC BY 4.0
  (`port/assets/sound/talking_timer`).

- **Halo is not covered.** The licence covers the work of OpenCE's authors.
  It gives no rights in Halo, its maps or anything else that Microsoft owns.


## Disclaimer
OpenCE (Open Community Edition) is an unofficial fan project. It is not endorsed by or affiliated with Microsoft, Xbox Game Studios, Halo Studios, Activision or Bungie. Halo and Halo: Combat Evolved are trademarks of Microsoft Corporation; Halo © Microsoft Corporation.
No game data is included. You must provide your own copy of the game.
