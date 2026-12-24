# Controller button artwork

The original PNGs in `source/xbox`, `source/ps` and `source/switch` were supplied
by the project owner from the desktop folders `playstation button style`, `xbox button style` and
`switch controller button style`. The retained `source/` files are unchanged;
`source-sha256.json` records their SHA-256 hashes. This records the supplied
provenance, not an independent identification of their original artist.

The existing Xbox Classic, Classic Gems and Dark Gems assets remain in their original
folders and are not regenerated here. This set includes Xbox Classic Flat (formerly
Flat), Duke, Slim, 360, One, four PlayStation styles and three Switch styles. Face slots follow SDL's physical south, east,
west and north positions. Switch therefore uses B, A, Y and X in that order.

The Xbox Duke, Xbox 360 and Xbox One faces, OG Xbox Slim black/white buttons and five
Start/Back pairs are hand-drawn SVGs in `svg/`. The project owner supplied
the labelled Original Xbox ovals and the reference packs
`Prompts_for_alternate_control_schemes.2.zip` and `OG_Xbox_Buttons.2.zip`.
Duke uses slanted lettering on coloured gems. Slim and 360 share the same
four face textures. Xbox One uses the MCC references. Flat Menu/View follows the flat LB/RB style.
The arrows on the dark OG Xbox Slim and silver Xbox 360 buttons point right
for Start and left for Back. The SVGs use paths for all lettering.

The 512-pixel PNG exports in `source/redraw/` let the normal generator run
without an SVG renderer. After editing an SVG, export it at its intrinsic size
with librsvg (e.g. `rsvg-convert file.svg -o file.png`), keep the matching
basename and update its entry in `source-sha256.json`. Only the generated
textures are embedded. The menu choices are listed in
[Controller detection and button styles](../../../docs/reading/controller_buttons.md).

Regenerate with `python tools/controller_button_assets.py` from the repository
root. The script requires Pillow, NumPy and SciPy. It writes `buttons.json`, the
86 generated PNGs and `port/linux/game/controller_glyph_assets.h`. The generator
uses the repository's Overpass-900 font (see `../fonts/README.md`) to replace only
the supplied shoulder/trigger lettering: L1/R1/L2/R2 for PlayStation and
L/R/ZL/ZR for Switch. The project owner explicitly approved these deterministic
corrections. Source silhouettes, face artwork and original source files remain
unchanged. No commercial map fonts are used.

The short ASCII labels explicitly use Pillow's Basic text layout, matching
the committed artwork. Pillow otherwise selects Raqm automatically when it
is installed, which changes some label metrics and pixels on Linux.

The generator preserves each silhouette's aspect ratio within the established
HUD cell, and records half-alpha bounds for the renderer. Transparent padding
does not affect prompt centering. Thumbsticks retain the supplied three frames;
D-pad prompts and non-Xbox Start and Back retain the existing fallback.

`tools/test_controller_buttons.py` regenerates and compares every output and
checks the production renderer's bounds, advances, split-screen scale, opacity,
allocation failure and cleanup. Asset generation does not require retail maps.

RGBA resizing explicitly disables Pillow's preliminary reduction pass so the
generated pixels match the committed artwork on both Pillow 12.3 and 13.
[Pillow 13 began applying `reducing_gap` to RGBA thumbnails](https://pillow.readthedocs.io/en/stable/releasenotes/13.0.0.html#resizing-images-with-alpha);
the supplied Xbox gem/control generator uses the same explicit setting.
