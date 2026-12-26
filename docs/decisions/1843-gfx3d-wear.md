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
    after places between neighbours. With 3 of them, nothing is in a straight leg up to 34 degrees.
- **`bend` pushes once more, on what is drawn.** The solver looks after points and the way between them at one height,
  so a raised knee stood in the middle of the lowest link in front: 10 mm deep at a walk, 30 at a jog and 61 at a run,
  with a thigh and a shin on each side, and up to 55 in the game. The middle and the end of each link, at the places
  between chains too, now leave the limbs. The chains do not feel it. A node beside the knee is as near the shin as
  the thigh; that no longer counts as midway between two legs, which had let the shin throw the hem to its other side.
  After both: 0, 1 and 0 mm. Two passes, three places along a link, or straight out of the limb instead of to its own
  side were no better.
- **A joint turns with the cloth's tilt, not only with its link.** With the shortest turn of the link alone, a knee
  that lifts one chain far above the next left the joints upright while the cloth lay over, and its lining came out on
  top (The Living Chronicle's coats; their cure: turn from the link and the way across at rest to the two as drawn).
  Here it is a second turn about the link, which fades with `mix`. Triangles turned over at a run: 1.0% to none.
- **`past` for open coats.** The cloth past the outer chain swings stiffly with it, and nothing looked after it: at a
  run 2.5% of an open coat's vertices were over 3 mm in a leg, and 0.1% are with it. The places are tried where the
  chain's joint takes them. On along the last two chains, or by a curve through three, missed the cloth by 2 cm and
  more.
- **A plane first.** `hang`, the solver's `between` and `bend` leave out a limb when a plane parts it from the cloth in
  question, which is most of them. With all of the above a coat takes 251,000 instructions a frame with four limbs;
  it took 281,000 with neither the last push nor the tilt.
- **A place goes no farther out of a limb than it was made,** by its own distance at rest. The blend of its corners'
  distances, used first, is too large on a curve: a sleeve made inside a capsule was pushed 41 mm off, now under 1.
- Off unless used: `between` is 0, and with it 0 a garment moves as before to the last bit.

Cost on one cloud core for 6 x 3 with two legs, a frame at 60: `hang` 4.3, step 5.8, `bend` 0.9 microseconds; with
`between` 0 it is 2.6, 2.6 and 0.9.

`worn` looks for the nearest triangle of `mesh` for every place of the chains, once. It reads a box around each 16
triangles first, so a skirt of 5,400 triangles takes 0.13 ms and one of 21,600 takes 0.44 (2.3 and 8.8 without the
boxes, a hitch in The Living Chronicle when someone walked up). The triangle found is the same one.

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
