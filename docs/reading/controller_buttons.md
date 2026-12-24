# Controller detection and button styles

Gamepads > Button Appearance contains AUTO BUTTON DETECTION, enabled by default for new configurations.
Saved choices are preserved. Detection limits Button
Style to the controller assigned to the menu's player. Turning it off exposes all
fourteen controller styles plus Keyboard; unknown or disconnected devices retain the saved manual choice.
Device detection always runs, including when the option is off.

Xbox offers Classic, Classic Gems, Classic Flat (formerly Flat), Duke, Slim, 360 and One. PlayStation offers Default,
Modern, Gems and Dark Gems. Switch offers Default, Modern and Gems. Default uses the
former Classic artwork on both controllers. Each family remembers
its preferred style. Labels use the detected family independently of artwork.
For example, P2's DualSense exposes PlayStation styles while P1's Xbox controller
continues using the Xbox preference. Steam Input may expose an Xbox identity.

| Xbox style | Bumper Style | Start/Back Style |
| --- | --- | --- |
| Classic, Classic Gems | Original Xbox (default), Modern Xbox (LB/RB), OG Xbox Slim | Original Xbox only |
| Classic Flat | LB/RB only | Flat Menu and View only |
| Duke | Original Xbox by default | Original Xbox by default |
| Slim | OG Xbox Slim by default | OG Xbox Slim by default |
| 360 | Xbox 360 by default | Xbox 360 by default |
| One | LB/RB only | Menu and View only |

Duke, Slim and 360 offer Original Xbox, OG Xbox Slim and Xbox 360 on both
selectors. Original Xbox pairs black and white buttons with labelled Start
and Back ovals. Slim pairs its black and white buttons with dark arrow buttons.
Xbox 360 pairs LB/RB with silver arrow buttons. Mix the two choices freely.
Selecting the style again resets both choices. OK saves your choices across
restarts. Local players share these settings.

Duke uses slanted gem lettering. Slim shares the 360 face buttons. Saved Xbox
Dark Gems preferences (`menu_gems` and `dark_gems`) now use Classic Gems in gameplay.

Turn on MENU GLYPHS to choose A/B/X/Y for PC menus. With AUTO BUTTON DETECTION
on, MENU GLYPH STYLE appears when the player's controller is detected as Xbox.
With detection off, it appears for any manually selected Xbox Button Style,
even without a connected controller. Choose XBOX DEFAULT (Dark Gems), XBOX DUKE, XBOX SLIM,
XBOX 360 or XBOX ONE independently of gameplay. Slim and 360
share artwork and save as separate choices. Bumpers and Start/Back follow
the active Button Style and its selected pairings. Turning MENU GLYPHS off
uses Dark Gems, Black/White and the original Start and Back ovals. The menu
style is remembered when the row is hidden or the controller disconnects.

Appearance settings remain available with High-Res HUD off; the artwork changes
apply when High-Res HUD is enabled in Graphics. Keyboard keycaps work independently.

KEYBOARD GLYPHS is on by default. Enable it alongside AUTO BUTTON DETECTION
to follow keyboard/mouse and controller activity in gameplay. The detected
Keyboard row is read-only; saved controller and manual preferences are retained.
With detection off, select Keyboard manually to keep keycaps. MENU GLYPHS, also
on by default, styles PC-menu legends and inline face-button, Start and Back
tokens independently of High-Res HUD. See [keyboard prompts](keyboard_prompts.md).

## Reading route

1. [controller_buttons.c](../../port/linux/src/controller_buttons.c) classifies SDL
   devices and owns per-port snapshots and style preferences. Existing assignments
   in [xinput_sdl.c](../../port/linux/src/xinput_sdl.c) supply device identity.
2. [controller_button_menu.inl](../../port/linux/game/controller_button_menu.inl)
   filters pending settings and the bumper and Start/Back rows without overwriting the
   manual preference. Dynamic labels retain their help indices. Cancel,
   Defaults, disconnects and live family changes retain normal menu behavior.
3. [controller_glyphs.c](../../port/linux/game/controller_glyphs.c) maps the viewport
   to its local input port. High-Res HUD draws controller prompts at 90% of
   their fitted size on Xbox, Custom Edition and MCC maps. The scale in
   [hud_button_layout.h](../../port/linux/game/hud_button_layout.h) keeps the
   text spacing and split-screen proportions. Xbox Slim and Xbox 360 face
   buttons sit one pixel lower at 1080p. Other buttons retain their centers.
4. [hud_hires_tags.c](../../port/linux/game/hud_hires_tags.c) identifies native and
   stock CE button entries before calling that renderer. Existing Xbox styles and
   low-resolution fallbacks keep their paths. The new cache is keyed by artwork,
   shared across viewports and disposed at normal map teardown.
5. [controller_button_assets.py](../../tools/controller_button_assets.py) generates
   the retained source artwork with deterministic platform labels. See its
   [provenance](../../port/assets/controller_buttons/README.md). Classic Xbox
   letters use transparent cutouts in [button_assets.py](../../tools/button_assets.py).

The settings table is in [the port README](../../port/linux/README.md).
[Button remapping](controller_remapping.md) is a separate Gamepad Setup submenu.
The production-C and artwork checks in [test_controller_buttons.py](../../tools/test_controller_buttons.py)
and [test_hud_button_style.py](../../tools/test_hud_button_style.py) cover family
selection, pending settings, unknown devices, glyph geometry, animated controls,
opacity, bumper choices and cache cleanup. Driver behavior and real hardware require playtesting.
