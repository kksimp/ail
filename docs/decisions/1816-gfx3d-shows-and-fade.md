# 1816. `Instance.shows`: an item for the eye, the shadow or the mirror alone

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.109 ([std-gfx3d.md](../spec/std-gfx3d.md)); std.gfx3d.108 (items that fade) is to follow under this ADR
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

## Alternatives

- **Three bools** (`in_picture`, `in_shadow`, `in_mirror`). Reads well, but three fields on every item for something
  few items set, beside `casts`. Rejected.
- **`shadow_only: true`.** Serves the shadow and not the mirror, which would then add a second field. Rejected.
- **A second list of items for the shadow map** (`Scene.casters`). Every renderer keeps state by an item's number;
  a second list would double that. Rejected.
- **Folding `casts` into the bits.** One field fewer, but every program that sets `casts` would change. Rejected.
