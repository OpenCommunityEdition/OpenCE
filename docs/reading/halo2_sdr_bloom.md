# Halo 2 SDR bloom references

Use Halo 2 Reformation in MCC Classic graphics as the primary SDR tuning
reference. For a repeatable comparison, capture a steady fixture, moving
plasma and a daylight exterior at a known resolution and brightness, with
HDR disabled. Keep the unscaled frames alongside the clip. The mod author's
[trailer](https://www.youtube.com/watch?v=NQMqU7pWiTU) identifies the
[Workshop release](https://steamcommunity.com/sharedfiles/filedetails/?id=3361280895).

## Milestones

| Milestone | Work | Completion check | Status |
| --- | --- | --- | --- |
| 1. Pin the SDR references | Capture a steady fixture, blue rifle and green pistol fire, and a daylight exterior in Reformation Classic. Record the mod version, brightness, resolution and timestamps. | A reviewer can replay the same shots and step through the projectiles at native resolution. Use original Xbox footage to cross-check the overall look. | Xbox shots pinned. Matched Reformation clips pending. |
| 2. Put the candidate in the renderer | Apply bloom to each SDR world view before the HUD. Capture the same moving bolt immediately before and after the pass. | Compare consecutive frames with anti-aliasing off and with 4× MSAA. Identify any gaps in the halo and whether the candidate predicts them. | Implemented and tested on Windows. The blue rifle bolt kept its fringe. The green pistol bolt usually produced none. |
| 3. Tune the SDR preset | Match the fixture fringe, projectile colour and falloff against Reformation. Use pale outdoor surfaces to check for lost detail. | One preset reproduces the observed differences between sources, preserves bright surface detail and gives repeatable results in motion. | Pending the reference clips. |
| 4. Add the player control | Expose Bloom in the Dynamic Lighting submenu. Keep it off by default and independent of dynamic light emitters. | Toggle it in game, restart, verify persistence and compare the world and HUD with it on and off. | The renderer has a config switch. Menu work is pending. |
| 5. Validate cost and compatibility | Compare bloom off and on at original and native resolutions, in split-screen and across supported platforms. | Check view boundaries, sustained frame rate, time below target and the most demanding minute. Record platform and hardware coverage. | Windows, Android and web builds passed. Windows has the first runtime comparison. |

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

## Starting values for the SDR prototype

An offline comparison used three existing CE gameplay captures at their
original sizes: a patterned luminous panel, a plasma shot on Blood Gulch,
and pale outdoor geometry in Two Betrayals. Processing each source image
twice kept its framing and lighting identical. These captures already
include the HUD, and only the scene features were judged.

The broad additive trial obscured the pattern in the panel and bleached
the outdoor ledge. A narrower fringe with a softer blend preserved both.
Use the following as the first in-engine candidate:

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
two with 4× MSAA. The pistol result is consistent with the current filter.
Compare it with Reformation before changing the threshold.
