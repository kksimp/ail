# ADR 1824: draws that spare effects

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.117

## Context

The lit shaders of a frame hold the code of the effects its scene uses. One
item with a finish ([ADR 1800](1800-gfx3d-finishes.md)) put the code of skin
and cloth into the shaders of every draw. Far away a finish changes no pixel,
yet at 1920 by 1080 skin or cloth on everything cost as much far away as
close by: 0.16 ms on an RTX 3070 (2.55 against 2.38) and about 0.65 ms on an
M2. The M2 has real branches round that work already, and skips it: it pays
for the larger shader. A trial with branches in the Vulkan shader too won
nothing on the RTX 3070.

## Decision

1. **A choice for each draw.** `Scene.spared` says for the items of a draw
   whether none shows a finish, by the ball around each item's box, so that
   the answer is never wrong for a pixel. Such a draw takes the
   pipelines without the effect (`Run.spares`).
2. **Two sets, not one for each mix.** The scene's set, and the same without
   all of `SPARABLE`. Another effect joins by adding its bit to `SPARABLE`
   and its test to `Scene.spared`; a draw then spares when it needs none of
   them.
3. **Draws stay whole.** Items of one mesh and the same pictures are one
   draw, and one of them close by gives all the whole shaders. The number of
   draws is as before.
4. **The records follow.** A record of a spared draw holds its metal or shine
   without the finishes' numbers, which the smaller shaders do not take off.
5. **Made ahead.** `Renderer.prepare` makes both sets and the soft edges'
   pipelines, and on Metal the pipelines of bending meshes when an item has a
   pose. Without `prepare` the second set comes after the first, a pipeline a
   frame, and until it is whole the draws take the first.
6. **The close items are found, not the far ones.** `Scene.ask_spared` keeps
   the few items that are at most 64 metres further away than a finish shows
   and asks only those in every frame. Each other item has its turn once in
   32 metres of the eye's way, so nothing can come close unseen and no frame
   looks at all. An item placed anew joins the list. A draw then looks at its
   items only when one with its mesh is close.
7. **`Run.fringed`.** Whether a draw has a soft edge was asked of its first
   item alone; a draw whose first item names no finish lost the edges of the
   others. The plan now asks every item.

Found on the way: on Vulkan, in a scene with the sun's shadows and no lamp,
fog or other effect, an item with a finish but no shine and no maps was drawn
by the plain shaders, which know no finish. It now takes the lit ones while
its finish shows.

## Rejected alternatives

- **Split a draw into near and far items.** A crowd of one mesh would become
  two draws or more, and which ones would change as the camera moves; the
  processor's time for a draw is the scarcer one in large scenes.
- **Ask every item in sight in every frame.** The first form of this. With
  finishes on 20,000 items it cost 0.8 ms of the program's time on the RTX
  3070's PC and won 0.1 ms on the card.
- **Look at a `near` of 0 item by item.** Such a finish shows on everything
  that names it, so everything would have to be asked in every frame.
- **Judge by the item's place, as `Scene.fringe_gone` does.** A wide item's
  near end could show its finish while its place is far.
- **Branches in the shader.** Measured on both cards: no gain.
- **A set for each combination of effects spared.** The number of pipelines
  doubles with each effect, and `prepare` would have to make them all.

## Consequences

- A scene with finishes has up to twice the pipelines of the lamps, made by
  `prepare`, or in the first frames of play without it.
- A plan's cost with no finishes in the scene is one test a draw.
