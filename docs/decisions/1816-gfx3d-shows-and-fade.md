# 1816. `Instance.shows` and `Instance.fade`: an item for the eye or the shadow alone, and one that fades

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.108, std.gfx3d.109 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1815](1815-gfx3d-detail.md)

## Context

When a thing changes its level of detail, its shadow changes with it, and a shadow that changes flickers on the
ground under near trees and people. `std.gfx3d.detail` therefore gives a level for the shadow that changes less
often than the one that is seen (`Choice.shadow`), which needs an item drawn into the shadow map and not into the
picture, and one drawn into the picture that casts nothing. The second existed (`casts: false`), the first did not.
A mirror drawn live from the scene (issue 3458) needs the same for its own picture.

## Decision

`Instance.shows int = 7`, the sum of `SHOWS_EYE` (1), `SHOWS_SHADOW` (2) and `SHOWS_MIRROR` (4). An item is drawn
into the camera's picture with the eye bit and into the sun's and the lamps' shadow maps with the shadow bit;
`casts` false still means no shadow. The mirror bit is for surroundings drawn from the scene, which no renderer
does yet; issue 3458 will read it. The hider and picking look at the eye bit. All three renderers; no new syntax;
an item with the default is drawn as before, and the cost is one compare for each item in sight.

A cheaper item for a mirror or a shadow is two items: one with the eye bit and a simpler one with the other. So
the field needs no level number.

Agreed with the thread that owns issue 3458.

### `Instance.fade`

A level that changes at once pops. `Instance.fade float = 0.0` leaves a share of the item's pixels out of the
camera's picture, in sixteenths, by a fixed pattern four pixels each way; under 0 the pattern is taken from the
other end, so the level going at `f` and the level coming at `f - 1` fill every pixel once. A game sets
`mix` and `mix - 1` from `detail.Choice`. Nothing is blended or sorted, depth is written as for any solid item, and
it works the same for cut-outs and for meshes that bend.

- **No new pipeline and no room in the record.** The code (0 to 32) rides in the number the record already holds
  for the cut-off, as `cutoff + 4 x code`, and a fading item is drawn by the shaders that may throw a pixel away,
  which a scene with cut-outs has built anyway. Items that do not fade take the shaders they took before and pay
  nothing. A fading cut-out is kept out of the cut-outs' depth pass.
- **Shadows change at once.** The shadow map ignores `fade`: a pattern in a shadow map shimmers, and a soft shadow
  hides a change of level better than a pattern does. Of two levels one casts, by `casts` or `shows`.
- **What reads the frame's depth.** While two levels fade into each other every pixel has one of them, so the
  creases and the mirrored frame see depths a few millimetres apart at most. A thing that fades to nothing leaves
  holes for the length of the fade; `detail` only does that under the size where it is not worth drawing.
  Measured on puddles that mirror the frame before (`tools/job3d/fades.ail mirror`): two levels half way give the
  very picture of the whole thing, 0 of 61,440 floor pixels differ; a thing fading alone is mirrored as a broken
  pattern, up to 21 of 255 off, for the quarter second of the fade.
- **Cost.** A shader that may throw a pixel away can lose the early depth test, so a frame full of large fading
  things costs more than the same things plain; `tools/job3d/fades.ail cost` measures 16 of them. `detail` lets at
  most 16 fade at once.
- **At 1 and -1** the item is taken out before drawing (`Instance.eyed`), and its shadow stays.

Rejected for the fade: **blending by alpha** (needs sorting, writes no depth, and breaks the creases and the
mirror for as long as it lasts); **a pattern that changes each frame** (finer with a temporal scaler, noise without
one, and the pictures of the three renderers could not be compared); **a pipeline of its own for fading items**
(one more pipeline for every set of effects, built in the middle of play, which is the stutter of issue 3493);
**fading in the shadow map too** (above).

## Alternatives

- **Three bools** (`in_picture`, `in_shadow`, `in_mirror`). Reads well, but three fields on every item for something
  few items set, beside `casts`. Rejected.
- **`shadow_only: true`.** Serves the shadow and not the mirror, which would then add a second field. Rejected.
- **A second list of items for the shadow map** (`Scene.casters`). Every renderer keeps state by an item's number;
  a second list would double that. Rejected.
- **Folding `casts` into the bits.** One field fewer, but every program that sets `casts` would change. Rejected.
