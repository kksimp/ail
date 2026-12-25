# ADR 1792: ambient occlusion counts places from the eye

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.45

## Context

Ambient occlusion rebuilds each pixel's place from its depth with the matrix
of `Scene.occlusion_block`, which led back to world coordinates. A GPU does
that in 32-bit floats. In the large world of `tools/job3d/world.ail` the
camera is some 400 units from the origin, where such a float steps by 0.00003;
a prop 3 units from the camera has pixels 0.003 apart. The surface's normal,
taken from neighbouring pixels, was then wrong by percents, in bands, and a
flat face close to the camera came out striped and grainy. On the RTX 3070 a
change of the last bit of the vertex positions (the `Invariant` decoration of
the cut-outs' depth pass, batch 209) moved that grain in 907,110 of 2,073,600
pixels, by up to 90 of 255, which is how it was found. The processor renderer
works in 64 bits and never showed it.

## Decision

The matrix of `occlusion_block` leads to places counted from the eye: the
inverse of the camera's matrix with the eye's place taken off, worked out in
64 bits. The shade only compares places with one another, so the shaders do
not change, and their floats are now as fine as the distance from the camera
needs. The same picture anywhere in the world.

## Rejected alternatives

- **A wider dead zone in the comparison** (a larger bias): hides the grain at
  one distance from the origin and weakens real creases everywhere.
- **Places in the camera's own axes** (the inverse projection alone): as
  exact, but turns the vectors too, and the contact shade's line of sight and
  the processor renderer would have to follow; the eye as origin needs one
  loop in one function.
- **Keeping the world and moving it with the camera in the game:** every
  game would have to do it.

## Consequences

The shafts of light and the halos rebuild places the same way but need them in
the world (they compare with the lamps' and the eye's places); their steps
are coarse beside a float's and they show no grain. A check in
`tools/job3d/gpu.ail` draws a close flat face 400 units from the origin.
