# Mods

A mod is a folder of Halo PC tag files that the game plays over a map's own
tags on your machine, as a resource pack does: sounds (a high-res audio
pack), bitmaps (a texture pack, a HUD redraw), text (a translation), models
(higher-detail weapons, vehicles and scenery) and model and environment
shaders (how those are lit and shine). Only the machine that
has a mod plays it. Nothing of a mod is sent to another machine, and a mod
changes nothing that the machines of a network game must agree on, so you
can play with mods in any game, with players who have other mods or none. (A host's mod sounds of other lengths change how long
the host's scripts and AI wait for dialogue to end; the host decides those
for every machine, so they still agree.)

The game's code is `port/linux/game/mods.c` (with `mod_sounds.c`,
`mod_bitmaps.c`, `mod_strings.c`, `mod_models.c` and `mod_shaders.c`, one
for each kind of tag) and `port/linux/src/port_mods.c` (the mods folder and its files).

## A mod's folder

The mods are in the `mods` folder of the data root (the folder with
`maps/`; on Android the app's data folder, on the web the browser's storage
for the site). Each mod is a folder in it, with a `mod.toml` and a `tags`
folder:

```
mods/
  hd_audio/
    mod.toml
    preview.png
    tags/
      sound/sfx/weapons/assault rifle/fire.sound
      sound/dialog/...
  german/
    mod.toml
    tags/
      ui/hud/hud_item_messages.unicode_string_list
```

The files in `tags` have the paths of the tags they replace: a tag's name,
then its group's extension, as the Halo Editing Kit and Invader keep them.
`tags/sound/sfx/weapons/assault rifle/fire.sound` replaces the sound tag
`sound\sfx\weapons\assault rifle\fire` of every map that has one. Names are
not case-sensitive. The game only looks up the names of the map's tags among
a mod's files: a mod cannot add tags, and no tag name of a map makes a path
outside the mod.

For artwork in **Installed Mods**, put a picture beside `mod.toml`.
OpenCE uses the first picture it can read in this order.

- `preview.png` (non-interlaced, 8-bit indexed, RGB or RGBA)
- `preview.jpg` or `preview.jpeg` (baseline JPEG)
- `preview.bmp` (uncompressed 24-bit or 32-bit BMP)

Keep each file within 4 MiB and 2048 pixels on each side. Keep the subject
near the centre because previews crop the edges to fill their frames.
A missing or unreadable picture gets the same question mark as a map
without a preview.

`mod.toml` says what the mod is. Every key is optional:

```toml
name = "High-res audio"       # what the Mods menu shows (else the folder's name)
id = "hd_audio"               # what other mods name it by (else the folder's name)
version = "1.0"
authors = ["Someone", "Someone else"]   # or one string
description = "The game's sounds at 44 kHz"
maps = ["a10", "bloodgulch"]  # the maps it is for, by their files' names (else every map)
load_after = ["hd_textures"]  # mods it plays over: they load before it
load_before = ["fixes"]       # mods that play over it: they load after it
incompatible = ["other_audio"]  # mods it cannot be played with
format = 1                    # the mods' format it is made for
flag_team_permutations = false  # use team colours for CTF flag models (see Bitmaps)
channel_order = "pc"          # "xbox": its multipurpose maps and HUD meters are in the Xbox's channel order
```

`load_after`, `load_before` and `incompatible` name other mods by their `id`
or their folder's name, not case-sensitive. A mod they name that is not in
the mods folder is passed over. `maps = []` is every map.

A folder without `mod.toml` is not a mod. A mod made for a later `format`
than the build's, or whose `maps` names no map, is not played. The game
logs anything else wrong in `mod.toml` (an unknown key, a value of the
wrong type) and uses the rest; a `mod.toml` that is not TOML at all is
logged, and the mod played without what it says.

The game's log is its output: the terminal on Linux, `halo.log` beside
`OpenCE.exe` on Windows, logcat on Android, and the page's log on the web.

Limits: 256 mods, folder names of 63 bytes at most, 262144 files in all, 24
folders deep under `tags`, and 64 maps in a mod's `maps`.

## The Mods menu

In the PC menus, **Mods** opens on **Installed Mods**. Click or tap a tab,
press Q or E, or use the controller's bumpers to switch tabs. The list
keeps your place and any changes to the order or to which mods are on.
Priority 1 plays over every mod below it. Press Enter or A to turn the
chosen mod on or off. With a mouse or touchscreen, choose a mod and
click or tap it again to toggle it.

**Video Setup > User Interface > Menu Style** also sets the Mods layout.

- **Default** lists seven names. **Thumbnail Style** switches between
  a wide preview and a smaller bordered picture.
- **Modern** shows five rows with pictures and authors.
- **Xbox** shows three cards. Use Left and Right to browse and the
  triggers or Z and C to move a mod left or right.

In the two list styles, use Up and Down to browse. Left and Right or
**Move Up** and **Move Down** change priority. With Controller Navigation
active, Up and Down wrap between the first and last rows. The scroll wheel
moves through the list or cards, and the page arrows jump between groups.

With Controller Navigation active, the footer groups the actions on one
line in all three layouts. The triggers on the left change priority.
**Details** (Y) and **Save** (X) sit in the middle. **Enable** or
**Disable** (A) and **Cancel** (B) sit on the right.

In any layout, **Details** (Y or Tab) shows which maps a mod applies
to. Use Left and Right or **Previous** and **Next** to page through long
lists. B or Esc takes you back.

If a mod conflicts with one that's on, **Conflict** explains why.
**Back** leaves it off. Choose **Enable Anyway** (X or Delete) to turn
it on despite the warning. You can always turn a conflicting mod off.

**Unsaved** appears when the order or enabled mods differ from the saved
list. Choose **OK** or press X with Controller Navigation active to save.
On Xbox cards, **Save** also works with Delete. Changes apply immediately,
even on a loaded map. **Cancel** (B or Esc) discards them.

## Community Maps

Open **Mods > Community Maps** to browse your Custom Edition maps.
With Custom Edition enabled, the browser uses the same folders, pictures
and descriptions as map selection. It leaves out stock maps and Forge
entries that have only a sidecar file. Close Mods and open it again to
pick up changes on disk.

The catalogue defaults to **Online**. The first time you open Community
Maps after entering Mods, OpenCE refreshes all sources in the background.
Opening **Installed Mods** alone makes no catalogue requests.

To use only installed maps and cached listings, descriptions and previews,
choose **Filters > Catalogue > Offline** and **OK**. OpenCE remembers your
choice in `game.community_maps_online` in `config.toml`.

**Live** means the main index is current. If a source is unavailable,
the others can still refresh
against the last usable index. **Cached** means you're browsing a saved
index. **List unsaved** means the latest verified list couldn't be
written to disk. OpenCE keeps it in memory and retries the save when
you reopen Mods and return to Community Maps. If you quit before it
succeeds, only the last list saved to disk survives. Searches run on
your machine.

**Default** shows ten names. **Modern** shows five rows with pictures.
On both tabs, **Thumbnail Style > Original** adds a thin border to the
large preview, Modern row pictures and Xbox card pictures. Installed Mods
shows priority beside bordered Modern pictures and inside fading Modern
pictures and Xbox cards.

Use Up and Down to choose a map and Left and Right to turn pages. On
**Xbox**, use Left and Right to move between the three cards. Scroll to move
through the list or click or tap an arrow to change pages.

With Controller Navigation active, all three layouts show **Search** (Y)
and **Filters** (X) on the left, **Details** (Start) in the centre and
**Download** or **Manage** (A) beside **Back** (B) on the right.

- Choose **All Maps**, **Multiplayer** or **Campaign** with the triggers,
  Z and C, or a click or tap.
- **Search** (Y, Tab or /) finds part of a file name, map title or author
  where supplied. Case doesn't matter. Type or paste up to 38 printable
  ASCII characters and press Enter. On a controller, move with the pad,
  press A to type, X to erase and Y or Start to search. **Clear** returns
  to the previous selection if it's still in the list.
- **Filters** (X, Delete or F) lets you select a source, show installed
  or available maps, and filter by format. **CE detected** means OpenCE
  recognised a local map header. **Unverified** means the catalogue alone
  can't establish compatibility. OpenCE checks the file before
  installing it. **Available** shows maps you haven't installed.
- **Default** keeps local maps first. You can sort by name or put the
  smallest files first. Use Up and Down to choose a row and Left and
  Right to change it. **OK** applies changes. **Cancel** discards them.
  With Controller Navigation active, Y resets the filters, X applies
  them and B cancels.
- **Details** (Start or D) shows the preview and map information.
  **Manage** (A or Enter) shows the local folder, version, size and
  any missing shared resource the game detects. Click or tap the selected
  map again to open the same screen.
- **Back** (B or Esc) closes a dialog or returns to **Installed Mods**.
  Switching tabs keeps the selected map, search, filters and pending mod
  changes until you leave Mods.

### Downloading a map while joining

When you join a LAN or Internet game without its Custom Edition map,
OpenCE checks the host's offer against the online catalogue. Leave
**Download Maps** on in Network Setup. The host must have **Share Maps** on.

- **Community Maps** (A) installs the matching version in
  `custom_maps/Community Maps`. You can remove it later with **Manage**.
- **Host** (X) downloads the map from the game's players. You can choose
  this while the catalogue loads or if the repository download fails.
- **Cancel** (B) leaves the game.

The catalogue must have a signed match for the file name, size and full
sharing hash. A different version already using the name also rules out a
browser install. **Host** can keep both versions. With the catalogue
offline, the game downloads from players as before. Missing resource maps
always come from players. Joining continues when the files are ready.

### What the catalogue tells you

The browser combines three sources. The **Source** filter changes which
maps you see. It doesn't turn individual repositories on or off.

- [FractumSeraph's signed map index](https://github.com/FractumSeraph/OpenCE/tree/map-index)
  identifies each version by its file digest and lists its size and checksum.
  OpenCE requests the signature from GitHub first. When it matches the
  verified copy on disk, OpenCE can skip fetching the index again.
- [The HaloMaps archive on FractumSeraph](https://halomaps.fractumseraph.net/)
  supplies published titles, authors, categories, screenshots and descriptions
  for entries with matching archive IDs.
- [HaloNet (HAC2)](https://maps.halonet.net/) supplies categories for
  Custom Edition entries linked by the index's ZIP references.

The browser hides downloads that exceed Custom Edition's file size
limit, use a file name OpenCE can't install or lack a distinct link
for that version on your platform. If you already have an identical
copy under a usable name, OpenCE can still recognise it as installed.

One version can appear under several sources. **All sources** shows it
once. A matching file name alone can't add another source. Listings without
a reliable category appear only in **All Maps**. Installed maps keep their
local categories and pictures.

OpenCE uses a local description when the map supplies one. Otherwise
it can show the matching archive description after installation.

The selected map's picture loads first. Online, the browser requests
missing pictures for the visible rows or cards and descriptions for the
selected map or visible Xbox cards. These requests identify the relevant
archive items to FractumSeraph. A question mark stands in for missing,
ambiguous or unsupported artwork.

Map selection and map voting can use a downloaded map's cached picture
even when you're offline. OpenCE checks the installation record for the
map and uses the picture for that version while it remains in the cache.
A local BMP takes priority.

The selected server, lobby and map vote can show a Community Maps
picture for a Custom Edition map you haven't installed. Local pictures
take priority. The host must supply a complete Custom Edition map name
that identifies a single version in the signed catalogue. OpenCE skips
internet listings where the name might be cut short.

With **Catalogue** set to **Online**, OpenCE can fetch missing listings
and pictures. FractumSeraph can see which pictures you request.
**Offline** uses only cached data. Showing a picture never downloads
the map or marks it as installed.

Different versions of one file have separate entries. **Version** is the
header checksum. When a name repeats, the eight characters in parentheses
come from the file digest. OpenCE checks installed files of matching size
in the background. When the whole file matches, **All sources** shows the
local copy once. Select **FractumSeraph** to see it under its published
name with an **Installed** mark.

OpenCE reads up to 4 MiB and 16,384 entries from the fixed HTTPS index.
The save folder holds a copy of each list and a rotating cache of up to
128 pictures and 128 descriptions. Images must be supported baseline JPEGs
or PNGs up to 512 KiB and 1,024 pixels per side. A description page can
be up to 128 KiB. A local digest detects incomplete cache files.

### Downloading a map

1. If you switched the catalogue off, choose **Filters > Catalogue >
   Online** and **OK**. Enable `game.custom_edition` if you've turned it off.
2. Select a map and choose **Download** (A or Enter). Check the file
   name, version, size and destination. The published file name can
   differ from the display title. Downloads go into `custom_maps/Community Maps`
   by default. Use Left or Right, or click or tap **Save to**, to choose
   loose files in `custom_maps` or a folder where OpenCE already found
   Custom Edition maps. Existing maps stay where they are. This uses your
   [custom maps folder](../port/linux/README.md#settings), including
   `paths.custom_maps` if you share it with other installs.
3. Choose **Download** again to start. The progress bar shows how many
   megabytes of the map OpenCE has written, including when unpacking a
   ZIP. The prompt names the current source. If OpenCE tries another
   source, progress starts over. **Cancel** (B or Esc) stops the transfer
   and all retries. The current request can finish before OpenCE removes
   the partial file. After an interruption, OpenCE uses a record in
   your save folder to clean up its own partial download. It leaves
   files it can't identify alone.
4. After verification, the browser refreshes and shows where the map was
   installed. The **Available** filter hides it. Use **Manage** to check
   its folder and any missing shared resource. The browser downloads the
   map alone. You still need your own shared resource maps. If OpenCE
   reports **Map saved** but the file is missing from the list, reopen
   Mods to scan the folder again before retrying the download.

If another map uses that name, OpenCE keeps it and declines the download.
If a transfer fails, check your connection, folder access and free space,
then select the map again. A file that differs from the signed list
cannot be installed. Refresh the catalogue before trying again.

### Checking a version

**Signed list** means OpenCE checked who published the index. A signature
covers the index only. The archive descriptions and pictures are separate,
and a listed map may still be incompatible with OpenCE.

On Windows, Linux and Android, OpenCE tries the
[direct copy](https://halomaps.fractumseraph.net/maps/) first, then
[HaloNet (HAC2)](https://maps.halonet.net/), Mirror 2 and Mirror 1 when
a ZIP is available. The web build uses direct copies only. HaloNet
doesn't allow the cross-origin requests the browser needs.

If versions share a file name, OpenCE skips the common direct link.
Only a ZIP reference in the signed entry can supply that version.
For a unique file name without a ZIP reference, OpenCE can
try a single matching name from HaloNet's Custom Edition list. That
match doesn't change the map's category or which sources list it.

A failed request, an unusable ZIP or a file that differs from the signed
entry makes OpenCE discard that attempt and try the next source. A local
write error or a name conflict stops the download. Every copy must match
the selected entry's exact byte count and whole-file BLAKE2b-256 digest.
Changing the source filter can't change which file matches.

OpenCE requests up to 2 MiB at a time over HTTPS. For ZIPs, it reads
the directory and streams one top-level, stored or deflated `.map` of
the listed size into a temporary file. It skips bundled extras and
uses the signed file name for installation. It rejects ambiguous matches,
encrypted or split archives, ZIP64 and data descriptors. Archives are
limited to 1 GiB, 256 entries and a directory and end record within the
last 128 KiB.

OpenCE checks the verified file's Custom Edition header, scenario type
and version. Before making it available as a `.map`, OpenCE records its
name in `downloaded_maps.txt` in the root of `custom_maps` and beside
the file. The same script restrictions apply as for maps downloaded
when joining a game, even if you move the file between folders under
the same name.

OpenCE checks a signed index whenever it loads it, even offline, using the
[provider's Ed25519 keys](https://github.com/FractumSeraph/OpenCE/blob/7f6f687a02b373a155fe71eadf1b66dd9877b1df/port/linux/src/map_index_key.h)
and its [signed format](https://github.com/FractumSeraph/OpenCE/blob/7f6f687a02b373a155fe71eadf1b66dd9877b1df/port/linux/src/map_list_index.h).
It rejects revisions before 1795803144 and keeps the last verified index
if a refresh fails, rolls back or changes the contents of the same
revision. Older unsigned caches can still be browsed until the first
verified refresh. They can't supply map links or block a signed update.

### Removing a map

Select an installed map and open **Manage**. Press A or choose **Remove**
to see the folder and file name. Press A or choose **Remove** again to
confirm. B backs out of either prompt. You can also cancel while OpenCE
checks the file. This works offline.

OpenCE removes only the selected `.map` and its installation record,
then refreshes the list. It keeps the folder, other maps, previews,
shared resources and `downloaded_maps.txt`, which protects against
running scripts from downloads. Other installs that share the folder
also lose access to the map you remove.

**Remove** requires a matching record in `community-installs` in your
save folder. OpenCE checks the local file again before removing it.
Maps in use, manual copies, multiplayer downloads and older browser
downloads without a record are left alone. If you move or edit a map,
or OpenCE can't save its record, you can still manage the file yourself.

## The load order

Every mod in the mods folder is on until you turn it off. The mods load in
an order, and where two mods have a file for the same tag, the one loaded
later plays.

- The default order is the folders' names in alphabetical order (not
  case-sensitive), except that the mods a mod must load after (those it
  asks to load after, and those that ask to load before it) are taken to
  just before it. Mods that ask in a ring (a after b, b after a) load
  alphabetically, and the game's log says so.
- The game loads the mods in reverse priority order. The last one loaded
  has priority 1 and appears first in **Installed Mods**.
- A warning sign beside a mod means it is on the wrong side of a mod it
  asks to load before or after (both on): a mod that loads after another is
  above it in the menu. A red cross marks a conflict or a mod OpenCE
  can't play. Mods made for a later build or with no matching names in
  `maps` stay off. **Details** explains why.

The menu keeps the order, and the mods turned off, in `mods/load_order.toml`,
by the mods' folders' names:

```toml
order = ["german", "hd_audio", "hd_textures"]
disabled = ["hd_textures"]
```

A mod added to the folder later is put where the default order puts it,
after the mod before it there (but on the side it asks for of the mods it
names), and is on. A mod gone from the folder is left out. When the file
cannot be written, the game says so in its log and keeps the order until it
quits.

### Mods that cannot be played together

When a mod that is on names another that is on as `incompatible`, the game
asks as it starts, before the window opens:

- **Play anyway** plays them all (closing the box does too);
- **Turn off ...** turns off the mods named as incompatible (if mod A says
  it cannot be played with mod B, B is turned off), and keeps that in
  `load_order.toml`;
- **Quit** closes the game.

The Mods menu turns them on again. On the web, **Quit** starts the page
again. A run nobody watches (`debug.hidden_window`, `debug.null_renderer`,
`debug.exit_after` or `debug.network_test`) is not asked: it plays them all,
and the game's log says which conflict.

At the console:

| Command | What it does |
| --- | --- |
| `mods_list` | Lists the mods in the mods folder in their load order, and which are on, then how many of the map's string lists, bitmaps, sounds and models the mods play. |
| `mods_reload` | Finds the mods again and reads their files again: a changed file is read again (one that now fails a check leaves what was played before), a new one is played, and the map's tag comes back for a file that is gone. If a sound changed, all sounds stop. It does nothing while `mods_enable false`. |
| `mods_enable false` | Plays the map's own tags until `mods_enable true` or the next map. |

These commands work in any game, a client's too: they change nothing of the
game.

### Getting a mod onto each platform

- **Linux, Windows**: put the mod's folder in `mods/` next to `maps/`.
- **Android**: put it in `mods/` in the app's data folder,
  `/sdcard/Android/data/com.halo.decomp/files/mods`, for example with
  `adb push hd_audio /sdcard/Android/data/com.halo.decomp/files/mods/`.
- **Web**: on the page, **Mods**, **Add a mod folder…** copies a mod's
  `mod.toml`, optional preview pictures and `tags` folder into the browser's storage for the site.
  **Remove** deletes it again.

## What a mod can replace

The game plays these groups from a mod. It does not read the files of any
other group (a `.weapon`, `.vehicle`, `.model_collision_geometry` or
`.scenario`, for example): they would change what the machines of a network
game must agree on.

| Group | Extension | What it is |
| --- | --- | --- |
| Sound | `.sound` | Sounds, music and dialogue |
| Bitmap | `.bitmap` | Textures, sprites, the HUD's pictures |
| Unicode string list | `.unicode_string_list` | The text the game shows |
| String list | `.string_list` | Other text |
| Model | `.gbxmodel` (Halo PC's), `.model` (the Xbox's) | What objects look like: weapons, first-person weapons and arms, vehicles, scenery, characters |
| Model shader | `.shader_model` | How an object's model is drawn: its maps, self-illumination, specular and reflection |
| Environment shader | `.shader_environment` | How a level's surfaces are drawn: base, detail, bump, self-illumination, specular and reflection maps |

A file must be a Halo PC tag file of its group, as the Halo Editing Kit's
tools and Invader write them (a model also as `invader-extract` writes an
Xbox map's: `.model`). The game checks every count, size and offset
in it against the file, and every value against what the game reads, before
it uses the file. A file that fails a check is left out (the map's tag
plays), and `debug.txt` and the console say why.

### Sounds

- The samples can be 16-bit PCM, Xbox ADPCM or Ogg Vorbis, mono or stereo,
  at 22 or 44 kHz. The game converts them to the Xbox ADPCM that it plays,
  as it does for Custom Edition maps: mono at 22 kHz, stereo at its own rate.
- Empty values are filled in as a map's build fills them in: the defaults
  of the sound's class, the playback rates and the bend.
- A sound must have permutations: a file with an empty pitch range (some
  Halo PC translations have them) is left out.
- A permutation must fit in a block of the sound cache (one sound's samples:
  `MAXIMUM_SOUND_DATA_SIZE`).

### Bitmaps

- A bitmap's types and formats are those the game draws: 2D, 3D and cube
  maps; A8, Y8, AY8, A8Y8, R5G6B5, A1R5G5B5, A4R4G4B4, X8R8G8B8, A8R8G8B8,
  DXT1, DXT3, DXT5 and P8 bump. Sides are 4096 at most (512 for a 3D
  bitmap). A bitmap that is not a power of two on each side is drawn
  linear, as a Custom Edition map's is: it must be an uncompressed 2D
  bitmap.
- One bitmap's pixels may take a quarter of the texture cache: 64 MB on
  Linux and Windows, 5.5 MB on Android and the web (a 2048 x 2048 DXT5 with
  its mipmaps fits on all of them).
- A bitmap replaces the map's bitmap of its name, and the map's other tags
  use it as the map's: it must have at least as many bitmaps, of the same
  types, and as many sequences, each with at least as many sprites. It can
  be larger: a redraw at twice the size is drawn at the map's size, sharper.
- The HUD draws a bitmap at its own size. So for each HUD element that draws
  a mod's bitmap, the game scales the element by the map's size of what it
  draws (its sprite, or with no sprites its bitmap) to the mod's, when that
  is the same ratio for all of them. A bitmap the HUD draws that is not the
  map's redrawn so (Halo PC's HUD bitmaps lay their sprites out to other
  sizes) is left out. The HUD's digits can be the map's size or twice it.
- The menus draw a bitmap in their widgets' bounds, whatever its size.
- Halo PC keeps the channels of a model shader's multipurpose maps and of
  the HUD's meters in another order than the Xbox. The game finds those
  bitmaps among the mod's and draws them in the Xbox's order, as it does for
  Custom Edition maps (`custom_edition_bitmaps.c`). A mod whose bitmaps are
  already in the Xbox's order (taken from an Xbox map, say) says
  `channel_order = "xbox"` in `mod.toml`, and they are drawn as they are.
  It is the whole mod's: keep bitmaps of the two orders in two mods.
- The pixels are read from the file when the texture cache loads them, not
  kept in memory.

#### CTF flag colours

Set `flag_team_permutations = true` in your mod's `mod.toml` to give each
team its own flagpole texture. Replace a single-image base bitmap with
exactly three 2D images of the same size. Put the default image first,
then red and blue. Supply both the world and first-person bitmaps if
the models use different ones. The colour follows the flag, even when an
opponent carries it.

Only the mod supplying each base bitmap can opt it in. Other texture
stages, nonzero shader permutations and maps whose bitmap already has
multiple images keep their usual selection. Players just enable the mod.

#### High-res pictures

A HUD bitmap made larger is drawn larger: on the Xbox's maps the HUD draws
a bitmap at its own size (above). To draw one sharper at the map's size,
keep the bitmap at the map's size and put an 8-bit RGB or RGBA PNG of it
beside it, named after it with `.hires.png` in place of `.bitmap`
(`tags/ui/hud/bitmaps/combined/hud_waypoints.hires.png`). With the high-res
HUD on (`display.high_res_hud`), the HUD draws the picture in place of the
first image in that bitmap. Keep its layout and multiply both dimensions
by the same whole number, at least 2. Only the mod supplying the active
bitmap can supply its picture. World and shadow draws still use the
bitmap's pixels.

Use the colours as displayed. For a grey AY8 sheet, use a grey PNG whose
alpha is its grey. The game still places and sizes the bitmap by the
`.bitmap` file. If a picture cannot be read or does not fit, the game
logs the problem and draws the bitmap.

Use `mods_reload` after adding, changing or removing pictures. Each PNG
can be up to 16 MiB. The pictures share a 64 MiB texture budget, including
mipmaps. When a picture would exceed it, the HUD draws the bitmap and
releases unused pictures after the frame.

### Text

- A list keeps the map's number of strings: a mod's strings past it are
  left out, and the map's own strings stay where the mod's list is shorter.
- The game uses many strings as the format of what it prints
  (`%s was killed by %s`). A mod's string replaces the map's only if it has
  the same conversions in the same order (`%s`, `%d`, ...); otherwise the
  map's string stays. A translation keeps the conversions of the original.
- Unicode strings are UTF-16, as the tool writes them.
- The main menu is the port's own (the PC version's menus, `port/assets/menus`),
  whose text is in tags named `pc\...`. A mod's `ui\shell` lists change the
  Xbox's menus (`display.menus = "xbox"`) and the text shown while playing
  (HUD messages, the multiplayer messages, the pause menu).

### Models

A model is more than what is drawn: its nodes (its skeleton) are what its
animations move, its markers are where projectiles leave a weapon, where a
unit sits and where things attach, and its regions and permutations are what
damage and an object's variant choose among. The machines of a network game
agree on those, so a mod's model must have the map's:

- the same nodes: their names, hierarchy and default positions;
- the same markers: their names, regions, permutations, nodes, positions
  and rotations (on the model's permutations, as the Halo Editing Kit keeps
  them, or on the model, as a map does);
- the same regions and permutations: their names and flags.

Positions and rotations may differ from the map's by 0.001 at most (a model
exported again is not always bit for bit the map's). Only what is drawn is
the mod's: the geometries, their parts and vertices, which geometry each
permutation draws at each detail level, the detail levels' cutoffs, the
base map's scale, and which shaders each part is drawn with. A detail level
the map draws must draw one of the mod's geometries, and one the map draws
nothing at stays so. Every shader must be one the map has (a mod cannot add
tags); a mod's shaders and bitmaps can redraw them.

The model is checked against each map's own model of its name as that map
loads. On a map whose model of that name has other nodes, markers or
regions (a custom map's own assault rifle, say), or lacks a shader the mod
names, the mod's model is left out and the map's drawn; the mod's other
files still play there. `maps` in `mod.toml` keeps a mod to the maps it is
made for.

- Where a mod has both, its `.gbxmodel` plays; otherwise the file of the mod
  loaded later, whichever its format.
- What the tool works out as it builds a map is worked out as it does: a
  part's strip is its triangles block, its centroid's nodes are its most
  weighted, its links of 0 to the parts drawn before and after it are none,
  a base map scale of 0 is 1, and a model whose tag asks for it has the
  normals of its vertices that share a position blended. The vertices are
  compressed as the game draws them.
- A part's links to the parts drawn before and after it (for transparency)
  must not go round.
- A model of 44 nodes or more (the renderer skins 43 at once; only Custom
  Edition maps' have so many) is drawn a part's own nodes at a time, as a
  Custom Edition map's is: a part's vertices may name 22 nodes at most.
- The collision geometry, the animations and the object's tag are the map's:
  a larger weapon still hits and is hit where the map's does, and an object
  is still left undrawn by the map's bounds of it (a much larger model may
  vanish at the screen's edges).
- Every model made from a file is kept until the map changes, a file edited
  and read again by `mods_reload` too, and counts against the mods' memory.

### Shaders

A mod's `.shader_model` and `.shader_environment` files replace the map's
model and environment shaders of their names: everything Halo PC's tag has
(its flags, maps, scales, functions, colors, self-illumination, specular and
reflection) is the file's. The other shader groups (transparent, glass,
water, meter, plasma and the chicago shaders) are the map's.

- A shader's material type says how projectiles, footsteps and impacts meet
  what it covers, and the machines of a network game agree on those: it is
  the map's, as are its physics flags (a mod's shader of another material
  is drawn as the file has it but hit as the map's is).
- A mod cannot add tags: every bitmap the file names, and an environment's
  lens flare, must be one the map has, of the kind the field draws (a cube
  map where a reflection is drawn, a 2D texture elsewhere), and an
  environment's base map must have bitmaps. A mod's bitmaps can redraw them. A
  file that names a tag the map has not got is left out on that map.
- Every enum must be within its values and every number finite, as for a
  map's own shader.
- What the tool works out as it builds a map is worked out as it does: an
  environment's bump map scale for x and y is its bump map scale, a black
  material color is white, a model's map scales of 0 are 1, and a
  reflection falloff distance past its cutoff makes both 0.
- What Halo PC's tag has not got (where it is padding, the Xbox has fields)
  is the map's.

A model's parts can be drawn with a shader of every group Halo PC has but
one: `shader_transparent_chicago_extended`, which Gearbox added for Halo PC.
The Xbox game does not have it, so do not use it: use a
`shader_transparent_chicago` shader instead. (A Custom Edition map's
chicago extended shaders become chicago shaders as the map loads, keeping
only their four-stage maps: see
[custom_edition_caches.md](custom_edition_caches.md).) As for every
shader, it must be one the map has.

## Making a mod

1. Get the tags you want to change as tag files. `invader-extract` extracts
   them from a map, and the Halo Editing Kit's tags are Halo PC's own.
2. Change them with the Halo Editing Kit or Invader (`invader-bitmap`,
   `invader-sound` and `invader-model` build bitmaps, sounds and models from
   images, audio files and JMS files). Keep each tag's name.
3. Put them in `tags/` of a folder in `mods/`, with a `mod.toml`.
4. Load a map (a new mod is on). `mods_reload` at the console reads the
   files again as you change them, without loading the map again.

`debug.txt` has a line for every file the game leaves out, and why, and a
summary of what each kind of tag plays from the mods:

```
mods: 9 string lists from their files (9 new), 0 given back, 0 left out
mods: 66 HUD placements scaled to draw larger bitmaps at the map's size
mods: 354 bitmaps from their files (354 new), 0 given back, 6 left out
mods: 313 sounds from their files (313 new), 0 given back, 2 left out
mods: 4 models from their files (4 new), 0 given back, 1 left out
mods: 12 shaders from their files (12 new), 0 given back, 0 left out
```

## How it operates

- When a map's tags load, at `mods_reload` and at the Mods menu's **OK**,
  the game lists the files of the mods that are on, once, in a table of
  their tag paths. Each of the map's sound, bitmap, string list, model and
  model and environment shader tags is looked up in it.
- A tag replaced by a mod takes the file's values in place, so everything
  that holds the tag keeps it, and the map's own values come back when the
  file goes. A sound playing or a texture in the cache is never changed
  under the game: before a reload changes anything, the sounds stop and the
  caches let go of what they hold.
- The mods' tags keep at most 512 MB in memory (192 MB on Android and the
  web): their files, their sounds' samples, their bitmaps' tags and their
  models' geometry.
- A Custom Edition map takes mods as an Xbox map does.
