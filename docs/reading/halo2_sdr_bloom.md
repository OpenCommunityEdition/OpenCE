# Halo 2 SDR bloom references

The target is a soft, early-2000s glow around lights in CE’s authored rooms.
Halo 2 on Xbox and Reformation in MCC Classic graphics guide the look.
Choose the final width and strength in OpenCE, using ceiling lamps, coloured
panels and the transition from shadow into daylight. For a repeatable comparison, capture a steady fixture, moving
plasma and a daylight exterior at a known resolution and brightness, with
HDR disabled. Keep the unscaled frames alongside the clip. The mod author's
[trailer](https://www.youtube.com/watch?v=NQMqU7pWiTU) identifies the
[Workshop release](https://steamcommunity.com/sharedfiles/filedetails/?id=3361280895).

## Milestones

| Milestone | Work | Completion check | Status |
| --- | --- | --- | --- |
| 1. Pin the SDR references | Capture a steady fixture, blue rifle and green pistol fire, and a daylight exterior in Reformation Classic. Record the mod version, brightness, resolution and timestamps. | A reviewer can replay the same shots and step through the projectiles at native resolution. Use original Xbox footage to cross-check the overall look. | Recorded the Midship fixture and rifle, Headlong pistol and Outskirts exterior locally in SDR. Regret adds an oblique green crossing against stone. The two weapons were recorded at different ranges. |
| 2. Put the candidate in the renderer | Apply bloom to each SDR world view before the HUD. Capture the same moving bolt immediately before and after the pass. | Compare consecutive frames with anti-aliasing off and with 4× MSAA. Identify any gaps in the halo and whether the candidate predicts them. | Implemented and tested on Windows. The blue rifle bolt kept its fringe. The uncharged pistol added only a faint fringe on some frames. |
| 3. Tune the SDR preset | Tune the fixture fringe and falloff in CE interiors. Check projectile colour in motion. Use pale outdoor surfaces to check for lost detail. | A soft halo is visible around fixtures while bright surface detail and moving projectiles remain legible. | The wider preset combines two blur radii and weights highlights by luminance and local contrast. See the measurements below. |
| 4. Add the player control | Expose Bloom in the Dynamic Lighting submenu. Keep it off by default and independent of dynamic light emitters. | Toggle it in game, restart, verify persistence and compare the world and HUD with it on and off. | Bloom is off by default under Graphics → Dynamic Lighting. The Windows menu saved the preference with the emitter switches off. |
| 5. Validate cost and compatibility | Compare bloom off and on at original and native resolutions, in split-screen and across supported platforms. | Check view boundaries, sustained frame rate, time below target and the most demanding minute. Record platform and hardware coverage. | [Windows timings, split-screen checks and WebGL 2 gameplay](halo2_sdr_bloom_validation.md) recorded. Android passed build validation. Android hardware testing remains open. |

## Locked SDR preset

Revision `961298dd3` is the SDR reference. The HDR renderer has its own
highlight response and gain. Check SDR changes against the same captured
source frame from the reference revision.

A light stands out when it is bright relative to the surface around it.
The renderer measures brightness from 65% Rec. 709 luma and 35% strongest
RGB channel. It uses a gradual response to both absolute brightness and
brightness above the local average. This lets isolated coloured lights
contribute while a large area of evenly lit concrete contributes little.

The extracted colour spreads through two separable Gaussian blurs. Their
standard deviations are 0.9% and 3% of the player's view height, about 4 and
14 full-resolution pixels at 480 lines. The broader blur supplies three
quarters of the glow. The blend tapers on bright receiving pixels and uses
each colour channel's remaining SDR headroom. It runs on the finished world
view before the HUD. See the [in-game checks](halo2_sdr_bloom_validation.md).

## HDR preset

The HDR renderer keeps the SDR blur widths. It decodes the native scene to linear light, softens how much very bright sources contribute to the halo, and adds the two blurs before exposure and tone mapping. Bright surfaces receive less glow. The fixture itself keeps its original highlight. The same Bloom setting selects the preset for the active renderer.

The [matched scene comparisons and frame timings](halo_bloom_benchmarks.md) cover the SDR reference, HDR tone-mapped to SDR, and native HDR output on the XG27ACDNG.

## Plasma in flight

With Bloom enabled, a projectile with a light volume and plasma impact damage
draws a faint outer copy of each volume sprite at 2.6 times its authored radius
and 24% of its alpha. The sprites follow the bolt's marker, colour, texture,
depth test and fade in both renderers. This gives a small moving source enough
width to read against sunlit rock while keeping the fixture presets intact.

At 640×480 on Blood Gulch with interpolation and 4× MSAA, the uncharged
pistol head measured 11 pixels vertically on all 20 sampled frames in each
renderer, up from 5–6. The measurement counts rows near the brightest part
of the head that gained over 10 levels in any 8-bit channel relative to the
pre-shot background. The rifle kept a visible fringe throughout its sampled
crossing too. The Boarding Action lamp and its surroundings matched the
previous tuning pixel for pixel on six simulation ticks in each renderer.
These HDR comparisons use GT7 tone mapping to SDR. The frame timings linked
above predate the additional plasma sprites.

## Reformation footage

| Shot | What the recording shows | How to use it |
| --- | --- | --- |
| [Evacuation sign, 0:31](https://www.youtube.com/watch?v=NQMqU7pWiTU&t=31s) | The author's restored view shows yellow lettering and dark bars inside the red sign. The narrow surrounding metal frame is distinct. An original Xbox inset shows the same sign. | Check that the fixture stays legible and that glow does not obscure its frame. |
| [Sunlit metal, 0:57](https://www.youtube.com/watch?v=NQMqU7pWiTU&t=57s) | In the Xbox and restored views the upper rail is bright. The mottling on the near face of the metal block and the joints in the darker ground remain visible. | Compare texture at the edge of a highlight and in the foreground of the same shot. |
| [Cairo Station firefight, 12:06–12:12](https://www.youtube.com/watch?v=1ZT1FjYM5xY&t=726s) | At 12:06 the player fires two blue plasma rifles. By 12:11 the player fires a pistol in the left hand and a rifle in the right. At 12:11.50 a blue-white shot is visible between the rifle and the reticle. Around 12:11.57 a compact green-white light is visible near the reticle, well away from the green muzzle flash. | Step through the 2160p60 upload to compare the colours and distinguish muzzle flash from the light downrange. The shots converge on the target, so the green light near the reticle cannot establish the width of the pistol's airborne halo. |

The published clips do not record the in-game brightness or the capture
transfer function. For a calibrated comparison, use a fixed camera with
both bolts crossing the same dark background, clear of their muzzles and
impacts. The locally installed Workshop manifest identifies version 1.0.0.

## Local Reformation capture

The local recordings use the installed Reformation 1.0.0 Workshop
maps in MCC 1.3528.0.0. A local copy of the mod manifest raised the
maximum supported build from 3385 to 3528 so MCC would list the campaign.
The Workshop maps were loaded directly. The campaign picker identified
Halo 2 Reformation. MCC's saved settings reported HDR off, 2560×1440,
100% render scale and Classic brightness 1.0.

| Local recording | Duration | What to compare |
| --- | --- | --- |
| `outskirts-opening.mkv` | 3.995 s, 313 frames | In the opening flyover the violet beam stands out against the sky. The silhouettes of the buildings remain distinct. |
| `outskirts-courtyard.mkv` | 1.989 s, 150 frames | At the first playable checkpoint the fire on the right borders sunlit rubble. Follow the rocks just above the flames and the concrete in shade on the left. |
| `midship-fixture.mkv` | 1.989 s, 149 frames | The large blue-white cap above the left ramp has a distinct edge. Use the adjacent dark pillar and the small white ramp lights as controls. |
| `midship-rifle.mkv` | 55.001 s, 4,358 frames | At 20.4–23.7 s, single shots travel toward the far wall. Frame 1669 shows a compact white core edged with blue near the reticle, separate from the cyan muzzle flash on the right. |
| `headlong-plasma.mkv` | 54.992 s, 4,370 frames | At 21.7–25.8 s, uncharged pistol shots travel toward a shaded wall. Frames 1895 and 1928 show a pale centre with a green fringe and a much smaller distant light on successive shots. |

At native resolution the blue channel beside the Midship lamp rises from
50 at x=675 to 98 at x=699 and 244 at x=707. Each value averages four
columns and rows 104–111 of the first frame. This is an apparent edge in
the finished scene, including the lighting and texture of the pillar.
Use it as a visual reference for falloff. Measuring a filter radius would
also require the same scene with the effect disabled.

Both weapons retain their distinctive colour downrange. These solo
recordings look along each shot and use different backgrounds and ranges.
The Regret recording below also shows green plasma crossing the view.

The local evidence directory is `build/bloom-m2/reformation-sdr` in the
capture checkout. The native recordings preserve RGB losslessly. Each has
a first-frame PNG and a file of Windows capture timestamps in 100 ns units.
Use the timestamps to judge motion. The 720p review copies apply those
timestamps for playback. The gameplay recordings include the HUD.
`plasma-native-crops.png` shows unscaled excerpts of both weapons
alongside a frame before firing.

For the OpenCE comparison, the green pistol bolt itself stayed visible
through all 20 sampled flight frames at 640×480 with anti-aliasing off.
Compared to the same view before the shot, its brightest green pixel rose
by 88–91 levels in the bloom-on image. Between 50 and 55 pixels gained
more than 40 green levels per frame. The blue rifle peaked 169–241 levels
above the background in blue across its ten frames. This measures the
whole projectile, including its original effect. The separate bloom pass
added a detectable outer fringe in only one of the 20 pistol frames.

### Regret solo encounter

At the opening of Regret on Normal, the camera faces the hologram and
enemy fire crosses the stone ledge to its left. In `regret-solo.mkv`,
frames 4954–4964 span 63.201–63.323 seconds on the capture clock. The
green shot moves from approximately (320, 477) to (652, 585) at 2560×1440.
Every one of the eleven consecutive frames shows a pale core with a green
fringe. The shot grows as it approaches the camera. The unscaled crops in
`regret-green-flight.png` follow its centre.

OpenCE's uncharged bolt is visibly dimmer. Its green trail stays visible
as it moves from shade into daylight on Blood Gulch, in 20/20 frames
with anti-aliasing off and 20/20 with 4× MSAA. Comparing whole
projectiles supports a steady appearance in motion. The different
projected sizes, materials and viewing angles preclude an exact match of
fringe width. Raising bloom enough to compensate for the difference in
the base projectile would also brighten other sources. This was the reason the first prototype
kept its extraction ramp during the projectile trials.

## Original Xbox cross-check

These three shots document the appearance on the original console.
ToughGamingGuy identifies the source for both recordings as an original
Xbox connected through an AV-to-HDMI converter to an Elgato HD60. The first
video includes The Armory before Cairo Station. Times below are relative to
each linked video.

| Shot | What to look at | What to compare in OpenCE |
| --- | --- | --- |
| [The Armory, 5:29](https://www.youtube.com/watch?v=4_yv6bLHHqQ&t=329s) | The bright white slanted panel to the right of centre, beside a dark upright. Its core has a distinct edge. A narrow soft fringe is visible along the left edge, and the grey wall panels further left remain distinct. | Use a bright fixture against a dim wall. Compare the distance from the fixture edge to where the fringe disappears, as a fraction of the height of the player's view. Check it at original and native rendering resolutions. |
| [Cairo Station, 16:27–16:29](https://www.youtube.com/watch?v=4_yv6bLHHqQ&t=987s) | At 16:28 a blue-white projectile moves down and away just left of the reticle. A blue fringe is visible around the pale centre. The greenish light on the floor is spatially distinct. | Follow a small plasma projectile through several frames. Keep the colour around its core and check that its halo persists as it crosses pixels. Judge the fringe on the dark background separately from illumination on the floor. |
| [Outskirts, 17:55–17:56](https://www.youtube.com/watch?v=ycHZXe9ELY4&t=1075s) | The Warthog gun flashes yellow-white against pale concrete. The road, the wall seams and the vehicle silhouette remain legible alongside the bright flash. | Use one preset indoors and out. Check for lost texture or a bright veil on sunlit terrain, including snow on Assault on the Control Room. |

The captures show the combined effects of the game, analogue conversion,
scaling and video compression. They support comparisons of apparent width,
colour and falloff. An exact Xbox filter radius, brightness threshold or blend
weight cannot be inferred from these frames. Use a fixed camera and paired
bloom-off and bloom-on captures to isolate OpenCE's contribution.

## Earlier narrow prototype

An offline comparison used three existing CE gameplay captures at their
original sizes: a patterned luminous panel, a plasma shot on Blood Gulch,
and pale outdoor geometry in Two Betrayals. Processing each source image
twice kept its framing and lighting identical. These captures already
include the HUD, and only the scene features were judged.

The broad additive trial obscured the pattern in the panel and bleached
the outdoor ledge. A narrower fringe with a softer blend preserved both.
The first in-engine candidate used these settings.

1. In the game's gamma-encoded SDR colour, weight each RGB pixel by
   `smoothstep(0.78, 0.98, max(r, g, b))`, then average into a texture one
   quarter of the view's width and height. This lets a saturated blue
   source qualify even when its red and green channels are dim.
2. Blur the extracted colour. The still-image trial used a Gaussian with
   a standard deviation of 0.008 times the reduced view's height. That is
   about four full-resolution pixels at a view height of 480.
3. Upsample the glow and combine each channel as
   `scene + 0.30 * glow * (1 - scene)`. This keeps detail in a bright
   source while allowing it to brighten a dark neighbour.

Across the outdoor crop, the broad trial (threshold ramp 0.62–0.92, blur
0.016 of view height, additive strength 0.42) newly clipped 32.21% of the
pixels. A pixel counted if every input channel was below 255 and at least
one output channel reached 255. The candidate newly clipped none. This measures
clipping in one CE image.

## First in-game motion comparison

The Windows test used a fixed camera on Blood Gulch at 640×480 in SDR. A
test build launched ordinary plasma rifle and pistol projectiles across the
view. Each pair of frames records the scene immediately before and after the
bloom pass on the same draw. A pre-shot pair identifies glow already present
in the background.

The blue bolt added a measurable fringe on all ten frames of its crossing
with anti-aliasing off and on all twelve with 4× MSAA. Its brightness varied
as it moved. With either setting the green bolt usually added zero in the
surrounding fringe at 8-bit precision. An independent evaluation of the
candidate on the captured source frames agreed with the renderer to within
one channel value across the projectile strip with anti-aliasing off, and
two with 4× MSAA. The pistol result was consistent with the narrow filter.
The Regret comparison above records the comparison that informed the projectile trials.

## Lower-threshold trials with the narrow prototype

Only the start of the extraction ramp varies in this offline comparison.
The end stays at 0.98, with the prototype's blur, blend and intermediate
8-bit rounding. The input is the saved bloom-off Windows frames. Flight
counts cover the ten rifle frames and the twenty pistol frames at ticks
150–159 with anti-aliasing off. A frame counts when any channel in the
six-pixel band around the bolt gains at least one 8-bit level after
subtracting the pre-shot background glow. This counts even very faint
changes. The outdoor measurement uses the snow and concrete crop above.

| Ramp start | Rifle frames with added fringe | Pistol frames with added fringe | Outdoor pixels gaining 4 or more levels in any channel |
| --- | ---: | ---: | ---: |
| 0.78 (prototype) | 10/10 | 1/20 | 31.5% |
| 0.70 | 10/10 | 5/20 | 50.7% |
| 0.62 | 10/10 | 9/20 | 61.3% |
| 0.50 | 10/10 | 11/20 | 67.6% |

Even at 0.50 the pistol's strongest added fringe reached just three
levels, and more than twice as much of the outdoor crop brightened by four
levels or more. The Regret crossing and the OpenCE flight captures supported retaining 0.78 for that prototype.
