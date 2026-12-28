# ADR 1807: grass as blades made on the GPU

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.95
- Amends: [ADR 1692](1692-std-gfx3d.md)
- Amended by: [ADR 1826](1826-gfx3d-grass-carpet.md) (density, thinning, width, tufts)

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
- **The ground between the stalks is darkened by the lit shaders**
  ([ADR 1822](1822-gfx3d-ground-under-grass.md)), which replaced a shader
  written in AIL that the game put on the item under the field.
- **Height and dryness change slowly over patches of 6 units** (`patchy`,
  `dry`), from the same hashes; a few blades are dry anywhere.
- **The wind is the scene's gust** (`Scene.gust`, ADR 1809), so grass,
  swaying items and cloth lean together.
- **On Metal a square's blades are one indexed list of triangles, not an
  instance a blade.** On an M2 at 1920 by 1080, 480,000 blades as strips of
  9, 5 and 3 points, an instance each, took 12.7 ms; the same blades as one
  list of triangles a square 2.6 ms, and as one indexed list 1.2 ms, where
  the same strips with none of the blade's sums took 3.6 ms. The chip pays
  for each tiny instance, not for the sums or the pixels. An RTX 3070 draws
  either in the same time (the default field 0.9 ms at 2560 by 1440, strips
  1.70 ms a frame and the indexed list 1.72), so Vulkan draws the indexed
  list too and there is one way.
- **Thinned once more from 25 units on (`thin_from`)**: a blade under a
  pixel wide is worth less than its cost, and the picture holds.
- **The mean colour of a patch does not change with distance.** Without
  this a meadow turned brighter and yellower from 15 units on (The Living
  Chronicle's trial: 146, 142, 74 against 127, 120, 73 for the ground at
  25): a look along the ground sees only the lit tips. What a look at a
  given slant sees is worked out (`grass_seen`: the eye gets `tan(slant) /
  Grass.thick()` of a blade's height deep, thinning leaves that as it is),
  and each blade is shifted by the difference to a look from close by. A
  patch then stays within about 5 levels from 5 to 50 units, where it rose
  by 30. `GRASS_SEEN` and `GRASS_CROSS` were fitted to rendered patches at
  densities 100, 300 and 600. A wide far blade also takes the mean light of
  the blades it stands for, not the ground's light, which was brighter.
- **Tufts (`Grass.tufts`)**: blades pulled half the way to the nearest of
  one random middle in each cell of 0.32 units, a height a tuft, leaning
  out; after The Living Chronicle's trial, where evenly spread blades read
  as sprouting seed. The middle is looked for in the four cells around the
  place, not nine: four hashes a point, and the few places where a fifth
  cell's middle is nearer do not show.
- **A ground can be replaced under its handle or released**
  (`set_ground`, `release_ground`), for land a game reshapes.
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

**Points that draw nothing** (2026-12-26). Of 2.75 million points sent at
view 30, 20% belong to blades their own distance thins away and 15% to blades
outside the picture in squares partly in it; with a growth picture 37% and
10%. Metal's blade shader gives both up as soon as they can be told: the
first from a bound on the distance, before a hash or a read of the ground,
the second once the root is known, before shadow, light and color. The points
that are drawn are the same to the last bit. The frame's and the field's
floats are constants at fixed places, and what nothing depends on is not
worked out (tufts that do not pull, snow that no wave can change).

## Rejected alternatives

- **Fading the blades' colours to the ground's with distance.** It hides
  the brighter far band only where the ground happens to have the patch's
  mean colour, and a trial of it still measured 17 levels off at 25 units.
- **Tufts on a plain grid, or one tuft a square.** A grid shows as rows far
  off (seen in the trial); one a square is no tuft.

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
