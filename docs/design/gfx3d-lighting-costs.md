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

## Pipelines made in play (issue 3493)

A driver takes 20 to 60 ms to make a pipeline it has not made before, and a frame that needs one waits.
`tools/job3d/stroll.ail` walks 600 frames through six changes of lighting. RTX 3070 at 2560x1440 (Vulkan) and an M2 at
1920x1080 (Metal), 2026-12-25; "cold" is a store of built shaders with nothing of the program in it. In every run of
one machine the last picture is the same.

| Run | Made before the first frame | Made after it | Slowest frame after the first | Middle frame |
|---|---|---|---|---|
| RTX 3070, cold | 31 in 1.3 s | 115 | 117.4 ms | 6.9 ms |
| RTX 3070, cold, each set given to `prepare` | 147 in 5.3 s | 0 | 16.7 ms | 7.4 ms |
| RTX 3070, warm | 31 in 4.7 ms | 115 | 10.5 ms | 6.2 ms |
| M2, cold | 9 in 217 ms | 48 | 96.5 ms | 8.1 ms |
| M2, warm, each set given to `prepare` | 57 in 5.0 ms | 1 | 15.8 ms | 8.0 ms |
| M2, warm | 9 in 3.0 ms | 48 | 19.0 ms | 8.0 ms |

- A true first run on the M2 (2026-12-26, the shaders' text changed so that the Mac's store misses) waited 2.6 to 3.0 s
  with the sets prepared: 1.0 to 1.3 s to open the GPU and add one shader, 1.7 s for 51 pipelines, one after the other.
  The second run took 0.06 s in all: macOS keeps both the compiled source and the pipelines itself, so a store of the
  program's own would gain nothing on a later run and cannot help the first.
- So on Metal, too, only the pipelines the items need are made, up to 8 at once (`at_once`, on an `NSOperationQueue`),
  and less source is compiled: the meshes' part and the passes' part apart and at once, a game's shader with only the
  first, and the mesh shader of the solid items, which throws no pixel away, is a library compiled beside the one of
  the cut-outs. One shader for both with a function constant was as fast (4K, 115 cut-outs: 3.83 ms between frames
  either way) and opened no sooner. That first run now waits 0.88 s: 0.4 s to open and 0.48 s for 25 pipelines. With nothing prepared a change costs 3 frames, not 8.
- The one pipeline made after the first frame on the M2 empties a single square of the shadow map. It is first needed
  in the second frame in which a lamp casts shadows, when the squares of the first are kept (std.gfx3d.58). `prepare`
  makes it since, and also what it left to the first frame before: the shadow map's own on Metal, and on both
  backends those for posed meshes, particles, depth of field, smoothing, motion blur and colour grading.
- A set of effects has a pipeline for each kind of item, on Vulkan: solid, see-through, layered, posed, with a shader of
  the game's own, each with the cut-outs' code and without. Only those the scene's items need are made: 57 for the
  walk's sets, where all of them were 147. Unprepared, a change of the walk costs 3 or 4 frames that make one
  each, where 9 frames made 11 (counted with the cloud's software driver).
- What a cold RTX 3070 waits for (2026-12-26) is its driver, at about 8 us a word of pixel shader: 20 to 105 ms for a
  set's own, 170 to 200 ms for one with every effect. It pays again for the same pixel shader with another blend or
  depth state, and not for one that differs only in its vertex shader. Those for posed meshes were therefore free one
  after the other. A `VkPipelineCache` of the program's own gained nothing and is not used.
- On Vulkan `prepare` hands the driver up to 8 pipelines at once, one to a task (`PIPE_TASKS`), as its compiler works on
  one core for each. The pipelines and the error of a refused one are the same however many tasks there are. A pipeline
  needed in play is still made on the drawing task. A cold RTX 3070 waited 1.6 to 1.7 s from opening the GPU to the end
  of the walk's first frame, and 5.5 s before (2026-12-26): 0.7 s to open it with the shaders of every effect (1.5
  before), 0.9 s for the sets (4.0 before). The driver's own time, added up over the tasks, rose from 5.2 to 7.1 s.
- The set with every effect was the dearest thing in that start and grew with each effect std.gfx3d gained: left out, the
  RTX 3070's cold wait fell from 1.52 to 0.69 s (45 pipelines for 53, 2026-12-26). A game that calls `prepare` has none
  since. Its stand-in is the set with all the effects the game named, added together, which is often one of the named
  sets and then costs nothing. So a lighting nobody named still waits for nothing if its effects were each named, and
  is drawn with that stand-in for good: no pipeline is made for it in play. Name a lighting that stays on for long, as
  its own shaders hold less code. One with an effect that was never named waits once.
- Rejected: the set with every effect made after the first frame. On Vulkan no task may outlive the call that started
  it, and in play the driver's compiler takes the cores the game needs. `prepare_all` with `any_effect` makes it while
  loading, for a game that cannot name its effects.
- The first 20 to 50 frames after five seconds without drawing take 15 ms instead of 6 on that card, warm or cold: its
  clocks fall while it waits. A shorter wait keeps them up.
- `tools/job3d/ready.ail` prepares and draws each kind of thing in turn and says whether any frame made a pipeline.

What a game does: while it loads, hand `prepare_all` one scene for each set of effects it will turn on, holding one item of
each kind in play. All in one call: each call that adds effects makes another stand-in. Run it once with `AIL_3D_LATE_WARN=1`: a frame that
waited names the effects no scene given to `prepare` had. `Renderer.pipelines_made()` read around a frame says the same
to the program.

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

## Many cut-outs

A cut-out's shader may throw a pixel away, so a card runs it for every pixel of every cut-out, hidden or not. From 16
plain cut-outs in a frame with lamps, Vulkan draws their depth first with a shader that only reads the picture's alpha,
then their colors only where that depth is, without writing depth. On an RTX 3070 at 1920x1080 a village of leaves and
grass went from 4.5 ms of card time to 2.8 ms; a small scene (0.6 ms of card time) gains nothing and pays up to
0.03 ms. `AIL_3D_CUT_DEPTH=0` turns it off, `1` on for any count. Leaves that let the sun through (`Instance.through`) are
among them: in a game's wood at 2560x1440 on that card that took the card's time from 5.31 to 4.11 ms.

The picture is the single pass's, pixel for pixel: the colors are drawn last to first (runs, items, triangles), because
of two cut-outs at exactly one depth the equal test shows the last drawn and a single pass the first. The first depth
pass and the colors are pushed one depth step farther, so that a cut-out in a solid's plane loses to it as in a single
pass. That leaves the cut-outs' depth one step off for what follows (a see-through item at exactly that depth, or a
later reader of the frame's depth). `AIL_3D_CUT_EXACT=1` draws the exact depth once more after the colors; it is off
by default because it cost 0.35 ms of the village's 1.75 ms gain. Also left open (std.gfx3d.25): a plain cut-out and a
bent or custom-shaded one at exactly one depth. `tools/job3d/mix.ail 1920 1080 ties` with `save` and `compare` is
the test. Metal has no such pass yet.

The colors need each cut-out mesh's triangles last to first, copied once on the GPU in the frame that first draws it.
A buffer and an allocation for each took 0.3 to 0.8 ms of that frame on the RTX 3070 (two meshes in one frame 1.4 ms);
the lists now lie one behind the other in buffers of 2 MB, so a new list asks the device for nothing and a world of
many cut-out meshes stays under its limit on allocations.

What is left in that frame grows with the mesh: one piece of the copy for each triangle, 0.6 ms for 11,000 triangles
on the RTX 3070, most of it the driver's. A game that knows a mesh will be drawn with a cut-off takes it out of the
frame with `gfx3d.prepared(mesh, reversed: true)` on a task of its own (std.gfx3d.75): the list is then part of the
mesh's bytes, 12 bytes a triangle more, and the frame makes nothing.

A list made ahead costs memory for every mesh prepared so, drawn or not: 12 bytes a triangle on the GPU, and the
same again in the program for as long as it keeps the prepared mesh (measured 2026-12-25 with 200 meshes of 4
million triangles in all: 46 MB more, 90 MB when the program kept them). The renderer drops its own copy once
the GPU has the mesh, so a game should not keep the prepared one.

## A GPU's idle clock

A desktop graphics card with little to do drops to an idle clock. In the first run of this tool the RTX 3070 went
from 1725 MHz to about 405 MHz three seconds in, and the same frame went from 1.6 ms to 9.3 ms with nothing changed,
which looked like every later effect costing 7.8 ms.

- To measure: draw without gaps, measure in turns with the base scene between the lines, and distrust a run whose
  base moves. `showcase.ail` does this and prints `UNSTEADY` when the base moves by more than a tenth.
- For a game: `Timings.gpu_ms` (std.gfx3d.29) is the time at the clock of the moment. A game that finishes each frame
  early and waits for the next can be at the idle clock, so a `gpu_ms` of 9 ms there does not mean the frame would
  miss 16 ms under load; the card speeds up when it has more to do. Budget from frames drawn back to back.

## One long frame

`AIL_3D_SLOW_MS=10` (Vulkan, a window or off screen) prints one line on stderr for each frame that took 10 ms or more
from the end of the frame before to its own end: the program's own time between the frames, the renderer's copy of the
scene, the draw call in 19 parts (waiting for the frame before, loading meshes and pictures, the plan, recording,
submit, the present call, reading back and the rest), the collector's runs and pauses, and how many meshes were new.
Then what may have made the GPU or its driver slow: the effects the frame was drawn with and those of the frame
before, whether it is the first frame drawn with their pipelines (a driver may finish a pipeline at its first draw),
how many pipelines of effects were made in it, the lamps casting shadows and the squares of the sun's shadow map
against the frame before, and the GPU's time for each pass (in a window that of the frame before).
Off screen, submit lasts until the GPU is done. The parts are the program's time; the GPU's own is in
`Renderer.timings()`. With the switch on each frame reads `gc.stats()`, which ends a sweep the collector had put off;
the line gives that cost as "reading it". It prints nothing when unset.

## Many items: which are in sight

A renderer keeps where every item is (`Places`) and works out again only the items that moved. Whether an item is in
sight depends on the camera, so it is asked every frame, and asking every item was the largest pass over a large
scene. From 128 items `Places` also keeps them in cells of a grid on the ground, about 32 a cell, each with a box
around its items' boxes; `Places.seen_into` asks the cells first. A cell wholly beyond one side of the view answers
"out" for its items and one wholly inside all six "in"; only the cells the view's edge crosses ask their items. A cell
within a hair of a side counts as crossed, so rounding cannot make the answer differ from the items' own:
`tests/cases/std_gfx3d_cells.ail` compares the two item by item. Nothing the camera decides is kept from frame to
frame. Only moved items change cells; a cell's box only grows until the grid is made again (after as many moves as
half the items), and a frame in which most items move has no grid.

Measured 2026-12-25 on a cloud x86-64 CPU, half the items in sight: 0.49 to 0.26 ms a frame at 20,000 items, 2.95 to
1.15 ms at 100,000; the same within noise when every item moves, and `Scene.place` the same within noise.

`Scene.casters` asks the same cells which items lie over a shadow map with a `shadow_reach`: a cell wholly beside the
map's square takes its items out before any is read, with the same hair, and the same test compares it with asking
each item. Measured the same day on the same CPU, about 470 casters within 60 m: 0.26 to 0.10 ms a frame at 20,000
items, 1.24 to 0.30 ms at 100,000 (`tools/job3d/sight.ail`).

`Scene.reach` reads only the items `Scene.place` marked: those it placed anew and those that start or stop casting
(`Places.casting`), and every item when the light turns or a mesh gains or loses its vertices. Before, it read every
item each frame to see whether it still cast. The same test compares the kept numbers with ones worked out anew over
48 frames of such changes. Same CPU: 0.16 to 0.04 ms a frame at 20,000 items, 0.8 to 0.1 ms at 100,000, and the same
when every item moves.

Measured 2026-12-25 on the designer's machines (M2, then a Ryzen 9 5900X), 300 of the items moving, ms a frame:

| Pass | 20,000 items | 100,000 items |
|---|---|---|
| In sight | 0.35 to 0.13, 0.41 to 0.15 | 2.10 to 0.75, 2.46 to 0.98 |
| Casters | 0.15 to 0.03, 0.15 to 0.05 | 0.72 to 0.16, 0.83 to 0.21 |
| Reach, with the mark `Scene.place` makes for it | 0.02 less, 0.02 less | 0.33 less, 0.55 less |

When every item moves nothing gains, and `Scene.place` costs about 2% more on the M2 (0.03 ms at 20,000 items) for
the mark.
