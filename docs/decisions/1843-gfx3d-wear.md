# 1843. `std.gfx3d.wear`: a coat on a body that moves its joints

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.134 ([std-gfx3d.md](../spec/std-gfx3d.md)), std.chains.13 ([std-chains.md](../spec/std-chains.md))

## Context

`gfx3d.pose_chains` (ADR 1803) writes the joints of a garment on an item that moves as one piece. The first game to put
coats on walking characters, The Living Chronicle, had to work out more itself: each joint of the coat must first blend
the body's joints as the cloth does, and then take the chain's shift and turn, or creases show at the hips. That was
most of its 35 microseconds a coat a frame. Its cloth also went into a leg that stepped forward.

## Decision

- **A module of its own, `std.gfx3d.wear`,** with one struct for a garment on a body and two calls a frame: `hang`
  before the chains' step, `bend` after it. The renderer and `std.chains` do not know of it.
- **The blends come from the cloth's own mesh**, as the body alone bends it: the weights at the nearest point of the
  nearest triangle, found once. No second table of weights to keep in step.
- **The place at the top of a link has the blend of that link's joint**, so a vertex on a row of joints is exactly
  where the chain has it, and the top row exactly where the body has it.
- **Limbs are capsules that name a joint.** Two things were wrong with capsules as they were, both seen by measuring
  a skirt on a walker at 1.4 m/s (vertices in the leg, 26 degrees of stride):
  - Places at rest follow the legs only in part, so a leg steps through them, and a body never pushes a point farther
    out than its place at rest (std.chains.6). `hang` takes the places at rest out of the limbs first, towards the
    side they were made on.
  - The chains stayed out, and the cloth between two of them was still 62 mm in the leg. `Garment.between` looks
    after places between neighbours. With 3 of them, nothing is in the leg up to 34 degrees; at 57 some is.
- Off unless used: `between` is 0, and with it 0 a garment moves as before to the last bit.

Cost on one cloud core for 6 x 3 with two legs, a frame at 60: `hang` 4.3, step 5.8, `bend` 0.9 microseconds; with
`between` 0 it is 2.6, 2.6 and 0.9.

## Alternatives

- **More chains instead of places between them.** With `between` 0 and a shorter capsule the cloth was 49 mm in the
  leg with 6 chains, 58 with 8 and 46 with 12, for up to twice the cost. Rejected.
- **Thicker capsules alone.** 6 cm more still left 19 of those 49 mm, and the coat stands off the body. Rejected.
- **A limit on the side of the leg for each point** (a wall that touches the leg where the place at rest is). Points
  slid round the leg less, but the cloth between them was the larger part: 62 to 45 mm. With `between` it changed
  nothing. Rejected.
- **Weighting the mesh to the chains as well.** Only the game knows where its cloth is stiff; the how-to shows the
  weights. Left out.
- **In `pose_chains`, by a flag.** It has neither the body's weights nor a place to keep them. Rejected.
