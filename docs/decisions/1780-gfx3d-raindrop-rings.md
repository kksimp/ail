# ADR 1780: raindrop rings in std.gfx3d are one drop a square, placed by the puddles' whole numbers

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.83

## Context

Puddles (ADR 1778) lie still, and so does rain on a pond. A game asked for
the rings drops make where they land (issue 3416, part 3 of its list), only
in water, the same on the three renderers, off by default and free for a
scene without them.

## Decision

`Puddles.rings` (how steep, 0 for none) and `Puddles.ring_size`. The water's
normal is tilted by a slope worked out at each pixel from the world's `x`
and `z` and `Scene.time`.

- **One drop a square, two layers.** The plane is cut into squares; each
  has one drop at a time whose ring stays inside it, so a pixel looks at
  one square a layer and never at its neighbours. A second layer of another
  size, moved aside, hides the grid.
- **Placed by `puddle_hash`.** Where a drop lands and when come from the
  whole-number hash of the puddles, so the renderers agree on every drop.
  Each new drop in a square lands in a new place.
- **Time is `Scene.time`.** No state is kept between frames: a frame at the
  same time is the same picture, and a paused game has still rings.
- **In puddles and on rippled water.** In a puddle by its share; on a veil
  whose `waves` is not 0 in full. Smoke and glass get none.
- **Faded by distance and angle**, where a ring would be under about two
  pixels wide, or far water sparkles. The measure is the distance over the
  cosine to the eye, which every renderer has, not the screen's
  derivatives, which the CPU's renderer has not.
- **One more effect bit**, `EXTRA_RINGS`. The numbers travel in floats of
  the veils' part of the frame's block that no veil uses, and on Vulkan
  also beside the puddles' two.

## Rejected alternatives

- **A flip-book of ring pictures** scrolled over the water. Common, but it
  needs a picture set made, loaded and bound, repeats visibly, and gives
  the CPU's renderer more to sample.
- **Rings as items** (a mesh for each drop). Thousands of see-through items
  in rain, each drawn and sorted, and they could not follow puddle edges.
- **Fading by the screen's derivatives.** Exact, but the CPU's renderer has
  none and the pictures would part.
- **Tying the rings to `wetness`.** Ground stays wet after rain stops; the
  program sets `rings` to 0 then.
- **A field on `Scene` of its own.** Rings belong to the standing water the
  puddles describe.

## Consequences

- A program that draws falling rain sets `rings` with it.
- Rings on a slope's wet film do not exist; they need standing water.
- The cost is two squares' worth of hashing and a sine a layer for each
  wet pixel, in scenes that ask for it.
