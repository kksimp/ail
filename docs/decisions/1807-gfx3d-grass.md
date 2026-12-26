# ADR 1807: grass as blades made on the GPU

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.95
- Amends: [ADR 1692](1692-std-gfx3d.md)

## Context

Issue 3465: a game wants ground covered in grass to about 100 units, at 60
frames a second on a desktop card and with a good picture on an Apple M2.
As items (std.gfx3d.21) that is a record of 100 bytes a tuft built on the
CPU every frame, and tufts drawn as cut-out pictures shade each pixel many
times, which a chip that draws in tiles pays most for. The method here is
the one Sucker Punch described for Ghost of Tsushima (GDC 2021, "Procedural
Grass in Ghost of Tsushima"), written from the talk; no code is ported.

## Decision

- **`Scene.grass`, a list of `Grass` fields on a `Ground`** the renderer
  keeps (`renderer.add_ground`). Empty by default: no pipeline is made and
  nothing is sent until a frame has grass.
- **A blade is made in the vertex shader** from its number in its square and
  the point's number. Nothing is stored a blade: the frame sends about 120
  floats, and 32 bytes and one draw a square of 8 units.
- **Places and looks come from sums on whole numbers under 2^20**
  (`grass_hash`, `grass_seed`, `grass_place`), exact in a float and alike on
  the CPU, in SPIR-V and in Metal. The same place grows the same blade
  wherever the camera is and squares meet without a seam.
- **A blade's place is a step sequence, `i * (48831, 20097)` in 65536ths
  of the square, plus a shift of its own** of up to 0.35 of the spacing.
  Thinning draws the first blades, so every first count must cover the
  square evenly: over all counts from 64 to 65536 these steps keep the two
  nearest blades 0.52 of an even grid's spacing apart at worst. The first
  steps, the plastic number's rounded to 16 bits (49471, 37345), fell to
  0.24 near 12,800 blades and stood in rows there (found by The Living
  Chronicle's trial, whose 60243, 22695 reach 0.43). The shift is there
  because any step sequence shows rows when seen flat along the ground.
- **The CPU picks the squares and each square's blade count and points** by
  its nearest place; the shader does only the last thinning, by the blade's
  own distance. Blades thinned away go to their root and cost no pixels.
- **Far off, fewer and wider blades** (share `near / d`, width over the
  share), growing in over the last tenth, so the cover holds and nothing
  pops. Points drop 9, 5, 3 with distance.
- **Solid strips, all light at the points.** No blending, no cut-off, no
  texture: each pixel is shaded once and the fragment stage hands on a
  colour. Drawn before the items, so what stands in grass hides it early.
- **A blade's foot is the ground's colour (`far`) in the ground's light,**
  and a sinking blade ends as exactly that, so feet do not stand on the
  ground as dark stubs and the end of `reach` does not show. The item under
  the field is given the colour `far`.
- **The ground between the stalks is darkened by a shader written in AIL**
  (`gfx3d.grass_shaded`, std.gfx3d.41) that the game puts on the item under
  the field, with the camera's place in `Scene.params`. The lit shaders, the
  item's record and the frame's block are untouched.
- **Height and dryness change slowly over patches of 6 units** (`patchy`,
  `dry`), from the same hashes; a few blades are dry anywhere.
- **The wind is the scene's gust** (`Scene.gust`, ADR 1809), so grass,
  swaying items and cloth lean together.
- **Room is kept in the frame's floats for eight places that push blades
  aside** (feet, wheels); they are not read yet.

## Consequences

- The cost is points drawn, and it is printed: `Timings.blades` and
  `blade_points`. `Grass.detail` and `points` cut it for weaker machines.
- A blade is in the sun's shadow or out of it as a whole: one texel of the
  map at its root, read in the vertex shader, so the shadow's edge is soft by
  blades and costs no pixel work. Blades cast no shadows, and lamps
  (std.gfx3d.29) do not light grass.
- Renderers agree in the mean colour of a block, not pixel by pixel.

## Rejected alternatives

- **Tufts as swaying items with cut-out pictures.** The CPU and record cost
  above, and several layers of pixels thrown away by the cut-off.
- **Blades built on the CPU into a buffer each frame.** Hundreds of
  thousands of blades a frame is tens of megabytes moved.
- **A compute pass that culls blades into a buffer.** A second kind of
  pipeline on both GPUs for what the square's count and one comparison in
  the vertex shader already do.
- **Random numbers from `sin` or floats.** They differ between GPUs and from
  the CPU, so blades would move between machines and at square edges.
- **A "covered by grass" bit in the item's record and a multiply in the lit
  shaders.** No float of the record is free; it needs a bit of the maps
  word, an effect bit, a member of the frame block and a new variant of
  every lit shader on three renderers, for what a surface shader does
  already. Its cost is that the scene's four `params` are taken; a game
  that needs them writes its own ground shader and calls
  `grass_floor_light`.
- **A second sheet of ground drawn by the grass pass.** It would fight the
  game's own ground for the depth.
- **Blended tips for soft edges.** Needs sorting and shades pixels twice;
  four samples a pixel already soften a solid blade.
