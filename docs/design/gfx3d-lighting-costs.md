# What std.gfx3d's lighting costs

Non-normative. Measured 2026-12-23 with `tools/job3d/showcase.ail` (a street at dusk: 164 items, three lamps, sun
shadows, fog and a grade in the base scene) at 1920x1080 on an RTX 3070 with Vulkan. The GPU's time for a frame, the
least of 32 frames per line, with the base scene measured again before every line (1.45 ms each time).

| Turned on | Over the base scene |
|---|---|
| Shadow steps, three (std.gfx3d.43) | +0.03 ms |
| Sky light (.44) | 0.00 |
| Ambient occlusion (.45) | +0.30 |
| Bloom (.46) | +0.26 to +0.29 |
| Sky mirrored and wetness (.48, .49) | 0.00 |
| Surroundings (.50) | 0.00 to +0.01 |
| The sky drawn (.56) | +0.05 |
| Light through leaves (.55) | 0.00 to +0.05 |
| Normal and roughness maps (.23, .24) | +0.01 |
| Shadows from two lamps (.58) | +0.25 (the shadow map 0.41 ms of the frame) |
| All of them without lamps' shadows | +0.64 to +0.83 (2.08 to 2.29 ms a frame) |
| All of them with | +1.11 (2.59 ms a frame) |

Three runs; where they differ both ends are given. Halos (.59) are not measured yet.

The lines near 0.00 do change the picture (the tool counts the pixels each one changes). They cost nothing to turn on
because the lamps' fragment shader works every term out for every pixel and a setting only scales it: a scene that
already draws with that shader (it has a point light, fog, a grade, a shiny item, a map or a cut-out) pays for them
whether or not it uses them. Ambient occlusion and bloom are passes of their own, and their cost grows with the
picture's size, not with the scene.

## Effects that are off

That every term is worked out for every pixel stopped being acceptable with shadows from lamps, halos, a drawn sky and
bounced light (std.gfx3d.56, .58 to .60): with all four in the one shader, a 20,576-item world at 1920x1080 with 16
lamps went from 3.86 to 5.82 ms of GPU time on the RTX 3070 while using none of them. Since then Vulkan builds the
lamps' shaders without the code of the ones a scene does not use (halos have since left that shader for a pass of
their own, ADR 1729) (`Scene.lit_extras`, `spirv.lit_fragment_words`'s
`extras`), a set of pipelines for each combination, made when a frame first asks for it; a frame with none runs the
shader as it was before them. `Renderer.prepare` builds a combination ahead (std.gfx3d.63); unprepared, its first frames draw with the full shader while its own is made one pipeline a frame. Metal's one
shader skips each effect behind a branch.

Not measured here: Metal, integrated GPUs, and a large scene (see `tools/job3d/world.ail`).

## A GPU's idle clock

A desktop graphics card with little to do drops to an idle clock. In the first run of this tool the RTX 3070 went
from 1725 MHz to about 405 MHz three seconds in, and the same frame went from 1.6 ms to 9.3 ms with nothing changed,
which looked like every later effect costing 7.8 ms.

- To measure: draw without gaps, measure in turns with the base scene between the lines, and distrust a run whose
  base moves. `showcase.ail` does this and prints `UNSTEADY` when the base moves by more than a tenth.
- For a game: `Timings.gpu_ms` (std.gfx3d.29) is the time at the clock of the moment. A game that finishes each frame
  early and waits for the next can be at the idle clock, so a `gpu_ms` of 9 ms there does not mean the frame would
  miss 16 ms under load; the card speeds up when it has more to do. Budget from frames drawn back to back.

## Cut-outs on Metal

A cut-out's pixel is thrown away at the end of the lit shader, after every texture sample, so that its neighbours'
samples stay right. Until 2026-12-25 it was also lit first: every layer of leaves paid for the lamps, the shadows
and the mirrored sky, holes included, and each lighting feature added cost cut-outs several times what it cost solid
items, which the chip hides before shading (on an M2, cut-outs were 4.6 to 10.5 ms of a 9 to 17 ms frame of The
Living Chronicle). A hole now skips that arithmetic; the samples stay where they were, so the picture is the same.
Hidden layers that are not holes are still lit.
