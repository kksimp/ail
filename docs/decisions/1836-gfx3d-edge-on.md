# 1836. `Instance.edge_on`: cut-out cards seen almost edge-on are left out

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.128 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1816](1816-gfx3d-shows-and-fade.md) (what an item leaves out)

## Context

Leaves are drawn as pictures on flat cards. A card seen almost edge-on squeezes its picture into a few pixels one way
and not the other, and shows as a bright or dark streak through the crown. A game written in AIL left such cards out in
a trial of its own by the stretch of the picture, about 4 to 1, and wanted it from the renderer.

## Decision

- **A number for each item,** the sine under which nothing is drawn, 0 for off. 0.25 is a stretch of 4 to 1.
  Tried in a game on oaks, firs, saplings, bushes and ferns at 0.19, 0.25 and 0.38: the first leaves streaks, the last
  opens holes in the firs, 0.25 suits all.
- **Decided in the pixel,** from how the place in the world changes to the next pixel. That is the plane of the
  triangle as it is drawn, right for cards that sway, shake or bend, whatever normals the leaves are lit by, and one end
  of a near card can go while the other stays.
- **Softly, by the cut-off.** Up to one and a half times the number the cut-off rises to 1 and the pixel is covered in
  proportion, so leaves shrink away and no card switches off. At the end the pixel is left out whatever the alpha
  says, or the smooth edge of std.gfx3d.47 would leave half a streak.
- **The pass that draws the cut-outs' depth first** (Vulkan, std.gfx3d.25) makes the same test, or a card left out
  would hide what is behind it.
- **Shadows stay.** A card edge-on to the eye is not edge-on to the sun.
- **An effect bit, and no new bytes.** An item's record holds the cut-off, 4 times the fade's code and now 256 times a
  step of 0 to 15 in one number. The test asks how a pixel's place changes to the next one, so its code is in the
  shaders of the cut-outs and of their depth pass only for a scene with such an item (`EXTRA_EDGE`, the 32nd and last
  bit of Metal's `int`). At first every cut-out did the sum: with the setting off that cost a wood 0.07 ms of 2.55 on
  an RTX 3070 at 2560x1440. Now such a scene's shaders are the ones without it, instruction for instruction.
- **For what stands near.** Timed in a wood (`tools/job3d/wood.ail`), ten runs each with the order swapped: off, 3.21 ms
  between frames on an M2 at 1920x1080 and 2.48 ms on an RTX 3070 at 2560x1440, as without the change. At 0.25 for every
  tree, 4.01 and 2.61 ms. The streaks show on large cards, so a game gives it to
  the near ones. Making it cheaper on the M2 is open.
- **Off by default,** as cards that all face one way (a hedge, a banner) would be gone from their edge.

Measured with the software renderer at 0.25, once round a crown in steps of one degree, against the same crown at 0:

| Crown | Cover lost on the way round | At worst | Most from one step to the next |
|---|---|---|---|
| 500 cards all ways | 0.31 of 100 | 0.93 | 0.42 |
| 80 cards all ways | 4.02 | 6.86 | 1.41 |
| 500 cards in a wind, swaying and shaking | 0.39 | 1.13 | 0.36 |
| 80 cards in a wind | 4.85 | 8.74 | 1.36 |

The turning alone changes the cover by 1 to 2 of 100 a step, so no step stands out.

## Alternatives

- **By the stretch of the picture's coordinates,** as the game's trial did. Wrong for a picture that is laid on
  stretched, and the same place for one that is not. Rejected.
- **By the normal.** Leaves are lit with normals bent out of the crown. Rejected.
- **A pattern of dots, as `Instance.fade`.** Shows as a pattern on large near cards. Rejected.
- **In the vertex shader alone.** A card would go all at once. As an addition it could spare the pixels of cards that
  are certainly gone; those cover few, so it comes only if it is measured to pay.
- **On for every cut-out.** Would make holes in what is drawn as cards that face one way. Rejected.
