# 1815. `std.gfx3d.detail`: the level of each thing by its size on the screen

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076), on the designer's direction of 2026-12-25
- **Topic:** graphics
- **Spec rules:** std.gfx3d.106, std.gfx3d.107 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1800](1800-gfx3d-finishes.md) (pixels a metre), [ADR 1692](1692-std-gfx3d.md) (levels by distance)

## Context

The designer: more is drawn the closer a thing is to the view. "A character that is 1 meter away should have really
nice hair. But a character off in the distance? Their hair should be visible but doesn't need every strand perfect."

`renderer.set_detail` (std.gfx3d.52) swaps a mesh by distance alone. A game written in AIL had a rule in metres
of its own for every sort of thing, which misses zoom and the size of the picture (a face 11 m away is 20 pixels
tall when walking and 49 in a talk), lets only one person at a time be at their best, and changes every level
with a jump (issue 3455).

## Decision

A module of plain AIL, `std.gfx3d.detail`, that a program asks; the renderer is unchanged. It knows sizes, numbers
and time, and nothing of what a level is. No new syntax; a program that does not call it draws the same picture.

- **One number decides:** a thing's size times `Scene.detail_at` (std.gfx3d.89), pixels tall on the screen, with
  zoom, the picture's height and `Scene.quality` in it. It is the number the shaders fade finishes by, so a mesh
  and its finish change at the same place. By distance, not depth, so turning the head changes nothing.
- **A `Kind`** for each sort of thing: the pixels from which each level is worth drawing, how many may be at a
  level at once (`slots`), and how much of the quality it feels (`weight`), so that a budget takes from leaves
  before faces.
- **Calm:** 15% past a limit to change, half a second at a level, at most 10 changes given out a frame and 16 fades
  at once, both largest thing first; a finer level only when the program says it is loaded. A camera put elsewhere
  settles everything in that frame, and the slots in the next.
- **A fade of 0.3 s**, set by a walk at 1.4 m/s past each change, a picture a frame at 1440p, on software Vulkan
  (`tools/job3d/seen.ail`): what a change adds to a frame over 8 by 8 pixels, against the most the coarser level
  flickers by itself before it. With levels off by 2 pixels, at once: a villager 2.5 to 3.5 times that flicker, a tree
  13, a house whose timbers come back 35. A fade of 0.15 s or more brings the villager level with it; the tree is at
  1.8 and the house at 2.8 with 0.3 s. A quarter second was as good but for the house (4.5): its 15 frames give two of
  the sixteen steps in one frame. 0.5 s is no better and draws both levels for longer. At once with levels off by 1
  pixel is still seen (villager 1.3 to 1.5, tree 7), so a fade is not left out.
- **Slots** go to the largest in view, a newcomer needing to be a quarter larger. They are given once a frame
  from the sizes of the frame before, so `pick` needs no order. First they went by size alone, and in a trial twelve
  people just behind the player kept the six in front from ever being at their best. One out of view now holds its
  place for 0.2 s, so a glance aside passes nothing to and fro, and after that only while nobody in view wants it.
- **Coming into view** a thing starts at the level its size asks for, or the finest that is loaded and has a place
  free. It used to start at the coarsest and was at its best 17 frames later, in plain view. There is no fade, since
  there is nothing on the screen to fade from, and it does not count among the 10 changes. No "soon in view" answer is
  needed: a program may say `seen` a little early.
- **Out of view** a thing keeps its level for a second, for a player who turns back, and its shadow's level goes on
  by its size. The shadow's level changes less often than the thing's, since a changed shadow flickers on the
  ground.
- **A thing not picked** counts as out of view and is forgotten after two seconds.
- **`Choice`** carries `level`, `was` and `mix`, so a program draws two levels across a fade, and hands `mix` to
  what else follows the choice (`gfx3d.pose_chains`, `Chains.fade`).
- **Far things are not picked one by one:** `reach(kind, level, size)` is the same limit in metres, to compare with
  the distance of a cell or a merged mesh.
- **State is flat lists** and one map a kind. 2,000 things with slots cost 0.09 ms a frame on a cloud x86-64 core.
- **The budget goes by the time between frames against a wanted pace** that the program gives, and by the work's
  own time when the program knows it. It never asks a GPU for its time: on Apple chips a window's frames overlap
  and the report covers parts of two (7.6 ms reported at 4.7 ms a frame), and a card with little to do slows its
  clock and reports more. Down by a tenth at once, up by 3% after 3 calm seconds, judged on the nine tenths
  longest frame of half a second, so one long frame changes nothing. With frames in step with the screen there is
  no telling how much room is left, so a rise is a try: one that fails is taken back and not tried again for 30
  seconds, then 60, up to 300.
- **Lowering that does not help is given back.** In The Living Chronicle, with a pace out of reach, the quality went
  to 0.5 and saved 0.3 ms of 9: the time was the game's own. So the budget compares the frames with those from
  before it began to lower and, when even the lowest quality would save less than a tenth, puts the quality back
  and waits 30 seconds, doubled each time. The first second and frames that load are left out, since the same game
  started at 0.90 with frames of 9 ms, and with much room the quality climbs a tenth each half second.
- **The pace (30 or 60) stays the program's.** `cost_at` says what a frame would take at another quality, so a
  program at 30 can see whether 60 would fit.

### `renderer.set_detail` follows the same number

The many fixed things of a world (rocks, fences, far ground) take their meshes by distance through
`renderer.set_detail` (std.gfx3d.52) and are never picked one by one. Their distances are now multiplied by
`scene.quality`, so the budget moves them with everything else, and by the camera's zoom over the zoom they were
chosen at when the call names one (`zoom:`). With quality 1 and no zoom named nothing changes. The zoom is asked for
and not assumed, because the distances of programs written before this were chosen at whatever angle of view they
had. No `Scene.detail_scale`: it would be a second number saying what `quality` says.

### Which items were hidden

`renderer.hidden_items()` lists the items the hider left out of the last frame (std.gfx3d.78), where
`renderer.hidden()` only counted them. A game passes `seen: false` to `pick` for those, a frame late, which the
second a thing keeps its level out of sight covers. While the hider rests the list is empty and everything counts
as seen: finer than needed, never coarser. The hider keeps the list as it goes, a push for each hidden item.

The list is for spending less on a thing (chains, animation, a finer level) and never for leaving it or its shadow
out of the scene: it is a frame old, and the hider does that itself with this frame's view. At a cover's edge the
list changes from frame to frame and the level does not: a crate in and out of cover on each of 300 frames, or half a
second each way, kept its level throughout, and one that shows for a single frame every two seconds changes level
twice in that time, once each way (`tests/cases/std_gfx3d_detail_cover`).

## Alternatives

- **The budget by GPU milliseconds.** What the issue first had. Wrong on both machines for the reasons above.
  Rejected.
- **Steering every frame.** Quicker, but one long frame (a mesh drawn for the first time, a collector pause) would
  lower the quality of the whole scene. Rejected for half-second judgements.

- **In the renderer, by item.** The renderer would have to know which meshes are levels of one thing, what is
  loaded, and what a game thinks matters; and two views of one scene would need two states. ADR 1692 turned size on
  screen down for the second reason. Here each view has its own `Detail`. Rejected.
- **Distance with a scale for zoom.** Is what the game had: every kind needs its own table in metres, and the
  size of the picture is still missing. Rejected.
- **Projecting a thing's box.** Exact for wide things, but corners beside or behind the camera blow up, and the
  size changes as the head turns, which makes levels flicker at the edge of the view. Rejected for the height times
  pixels a metre.
- **Slots decided inside `pick`.** No frame's delay, but the answer would depend on the order of the picks.
  Rejected.
- **No limit on changes a frame.** A mesh drawn for the first time costs its frame (63 at once took 30 to 41 ms on
  an M2). Rejected.
