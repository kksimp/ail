# 1720. Surroundings are six pictures that shiny surfaces mirror

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.50 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1719](1719-gfx3d-sky-mirror-wetness.md)

## Context

ADR 1719 lets shiny surfaces mirror the sky's two colors. Indoors, at night under lit windows, or beside a mountain
that is not there as a mesh, two colors are not what is around the scene. Issue 3050, item 3, asks for a cube map
"given as six pictures or rendered from a point" that surfaces mirror by roughness.

## Decision

`renderer.add_environment(faces)` takes six square pictures of one size and `Scene.environment` names them. They
replace the two colors in the mirror term of ADR 1719 and change nothing else: the share by shine and angle, and
`Light.mirror` as the switch, stay. No new syntax.

- **Order and turn:** +x, -x, +y, -y, +z, -z, each as seen from the middle, which is the layout Vulkan and Metal
  both take with no change to the pictures.
- **Roughness:** a duller surface reads a smaller copy of the pictures, `(1 - gloss / 64)^2` of the way to the
  last copy at least four pixels wide. The copies are the same halvings every texture gets, made once on the CPU
  and uploaded, so the three renderers hold the same pixels.
- **The CPU rasteriser** blends the four nearest pixels and takes a pixel past a side's edge from the side next to
  it, as GPUs do across a cube's edges. Copies under four pixels are not used because there the corner blend, which
  the GPUs do with three pixels, would show.
- **One handle space:** surroundings are a texture handle; a field that wants a picture is cleared when it names
  surroundings, and the other way round.

On Vulkan the cube is one more binding of the frame's set, not a set of its own: devices that bind four sets are
already full. A scene with no surroundings has a white cube bound.

## Alternatives

- **One wide picture (equirectangular).** One file instead of six, but it wastes pixels at the poles, needs an
  `atan2` for each pixel, and its seam shows in the smaller copies. Rejected; a program can cut one into six.
- **Rendering the six pictures from a point in the scene.** Wanted for scenes that change; it is six more draws
  of the scene and a program can do it today with `render` and six cameras, then `add_environment`. Not built in.
- **A proper filter for each roughness (prefiltered importance sampling).** Closer to how rough surfaces blur, at
  a cost of seconds for each environment or a GPU pass on three renderers. The halvings are what every texture
  already has. Rejected for now.
- **Lighting matte surfaces from the pictures too.** `Light.ambient_color` and `ground_color` already do that
  with two colors a program picks to suit its pictures; summing the pictures for each normal is the prefilter
  above again. Rejected for now.
- **A separate list and handle type for surroundings.** Two more code paths in each backend for loading, replacing
  and removing. Rejected.

## Consequences

- `gfx3d.Texture` has a `cube` flag; `gfx3d.environment`, `cube_side`, `cube_towards`, `mirror_level` and
  `Texture.blurriest` are public, for tests and a program's own shader.
- The Metal backend's `objc_msgSend` declaration takes six arguments after the selector, for the one call that
  fills a side of a cube.
- Only the mirror term reads the surroundings: the background stays the scene's color. Drawing them behind
  everything (a sky box) is left for when a game asks.
