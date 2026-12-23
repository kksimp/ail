# 1715. Cut-out edges are smoothed by coverage on the GPUs

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.47 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

Leaves, grass and fences are cut-outs (std.gfx3d.25): a pixel is drawn or not by its texture's alpha. The frame has
four samples for each pixel, but they only smooth the edges of triangles. A hole's edge inside a triangle was all or
nothing for each pixel, so foliage shimmered as it moved (issue 3048, item 2).

## Decision

The fragment shader of solid items writes, as its alpha, the share of the pixel inside the cut-out's edge: `(alpha -
cutoff) / fwidth(alpha) + 0.5`, held to 0 to 1, and 1 for an item that is no cut-out. The pipelines of solid items
turn that alpha into samples (alpha to coverage) and do not write alpha to the frame, whose alpha stays as cleared.
A share of 0 discards the pixel as before. It costs one derivative and is always on: there is nothing to choose.

The CPU rasteriser is unchanged, with one sample a pixel as for the edges of triangles. See-through cut-outs keep the
plain test, because their alpha is the blend's, and so does the shadow map, which has one sample.

## Alternatives

- **A smoothing pass over the finished frame (FXAA, SMAA).** Would also let a program draw with one sample. It blurs
  text in a window's overlay unless the overlay moves to its own pass, needs every pipeline in a one-sample form, and
  the CPU would need the same filter to keep the pictures alike. Rejected here; it remains open for the "draw below
  window size" work of issue 3048.
- **Temporal smoothing.** Needs the last frame, motion for each pixel and jitter; ghosting on swaying leaves is its
  known fault. Rejected.
- **An opt-in field.** Nothing is worse with it on, and a field would be one more thing to keep the same on three
  renderers. Rejected.
- **Running the shader for every sample.** Exact, four times the fragment work. Rejected.

## Consequences

- GPU pictures of cut-outs differ from the CPU's on the holes' edges as they already did on triangles' edges
  (`tools/job3d/gpu.ail`: 1,545 pixels of 65,536 against 793, all within the test's bound).
- Drivers place the chosen samples differently, so edges are not the same to the bit between GPUs.
