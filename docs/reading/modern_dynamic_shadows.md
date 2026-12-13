# Modern lighting and shadows

This branch ports GulchCE's Modern Dynamic Shadows v1.1 to OpenCE. It uses the existing Xbox, Custom Edition and MCC loading paths. [Source release](https://github.com/chestahh/GulchCE/tree/build-766)

Open Video Setup, choose Graphics, then Dynamic Lighting to enable emitters. Under Shadows, choose Hard or Soft and load a map. Classic is the default. During play, a plasma bolt passing a biped can project its silhouette onto a wall. Shadows follow the bolt until the light expires or leaves the selection. Desktop shadow maps range from 128 to 4096 pixels per side.

Hard uses the four depth comparisons previously used by Soft. Soft keeps that edge at contact. As the gap between the caster and the surface grows, the shadow edge widens. Sunlight uses a fixed angular spread. Fixtures use their emitting area, the flashlight has a small fixed source and local lights use a fraction of their range.

On desktop, `display.soft_shadow_filter` selects the filter on map load. The default `"pcss"` uses [percentage-closer soft shadows](https://developer.download.nvidia.com/shaderlibrary/docs/shadow_PCSS.pdf). It searches for blockers at 13 positions, estimates the penumbra from their depth and filters up to eight shadow texels from the centre. The `"fast"` approximation uses five positions and a four-texel limit. Both patterns stay fixed in light space. At higher resolutions the limits cover less of the scene.

- [Light collection and preferences](../../port/linux/game/lighting_config.c) and [projectile lighting](../../port/linux/game/plasma_lighting.c) supply the render-time preferences and light poses.
- [Shadow selection](../../port/linux/game/modern_shadows.c) handles map lifetime, per-view selection, owner exclusions and caster submission. Eight local lights can cast simultaneously per view. The active flashlight shares that budget unless the extra flashlight slot is enabled.
- [Spotlights and fixtures](../../port/linux/game/modern_spots.inl) handle the flashlight and up to two independent nearby fixtures. [Sun shadows](../../port/linux/game/modern_sun.inl) use separate resources for environmental coverage. Distant Sun Shadows extends that coverage and accounts for scoped views.
- [OpenGL rendering](../../port/linux/src/d3d8_gl.c) owns the depth targets, cached draw data and receiver filtering. Map preparation and cleanup run through the game and renderer lifecycle. The Android build excludes enhanced dynamic lighting and modern shadow rendering. Web uses its OpenGL ES path without desktop shadow maps.

The shadow pass follows each material's cutout mask. Model shaders use the base bitmap's alpha channel. Environment shaders use the bump bitmap's alpha channel, which can carry the openings in chain-link fences and railings. World geometry applies the authored scroll and bump scale. Models use their base texture coordinates.

Sun Colour Tint is on by default. Turn it off to keep the brightness and colour of exposed outdoor lightmaps. A passing object then darkens the baked surface equally across its colour channels. On models, a sun blocker attenuates the existing directional light. Ambient light, weapon glows and other local lights keep their own contributions. Both modes use the same sky light, caster geometry and distance fade.

With Fixture Shadows enabled, the renderer reads the shader's radiosity power and emitted RGB. For example, a glowing wall panel with zero power adds no shadow source. For an emitting BSP surface, `material_patches` groups nearby triangles and uses their area and surface normal to place a directed light. Long strips receive several sources along their length. Their areas sum to the original surface area. A panel's shadow removes part of the baked illumination when a new caster blocks the panel. At the same point, doubling the power doubles the panel's contribution up to the shadow filter's brightness limit.

On models, [the emitter pass](../../port/linux/game/model_emission.inl) places a local light at the posed part centroid. Destroying a region or selecting a permutation without the emitting material removes its light. The nearest local camera and the material's emitted intensity determine which parts compete for the eight local lights. Existing weapon and shield emitters have priority. Model lights reach up to eight world units, with a full-scale RGB intensity at 100 units of authored power for a white emitter.

A same-map restart invalidates shadow geometry and cached depths. It retains the sun targets and detail range established at map load, including when a multiplayer level restarts in singleplayer. Unloading the map releases those resources.

Fixture Shadows also controls shadows in the active flashlight beam. If an older configuration enabled either flashlights or fixtures, the combined switch starts on. Flashlight Budget still chooses whether a lit beam shares the local light budget or uses its own slot.

The [settings table](../../port/linux/README.md) lists the individual controls. The [feature tests](../../tools/harness/tests/test_modern_shadows.py) exercise selection, ownership and resource limits.
