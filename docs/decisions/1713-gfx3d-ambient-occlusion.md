# 1713. Ambient occlusion from the frame's depth, the same on the CPU and the GPUs

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.45 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

With one ambient term a crate does not sit on the floor it stands on, and the corner of a room is as bright as its
middle. Games want contact shade without baking it. The CPU rasteriser and the GPUs must keep drawing the same
picture, it must run on an integrated GPU, and a scene that does not ask for it must cost nothing.

## Decision

`Scene.occlusion = Occlusion(radius:, strength:)` turns it on. After the solid items, each pixel's color is multiplied
by the share of light it keeps:

- The pixel's place in the world and its surface normal come from the depth alone (the inverse of the camera's
  matrix, and the nearer neighbor each way), so no renderer keeps a picture of normals.
- 16 places on a spiral of `radius` world units, at most 48 pixels wide, each darkening by `max(v.n - bias, 0) /
  (v.v + small)` times a fade to nothing at `radius`. The spiral is turned by one of 16 angles, each once in any 4 by
  4 pixels, and the mean of the 4 by 4 shares around a pixel removes the pattern exactly.
- The shares are bytes on all three renderers. See-through items and particles are drawn afterwards, so glass is not
  darkened by what is behind it.

On Vulkan and Metal the frame becomes five render passes: the solid items, the depth at each pixel's middle (R32
float), the shares (R8), the frame times the shares (multiply blending over all four samples), and the rest. The
frame has four samples for each pixel and the CPU one at its middle; the four standard sample places lie in two pairs
about the middle, so where the two pairs' depths have the same sum the pixel is one flat surface and the mean is the
middle's depth exactly. Elsewhere the first sample is used. Reading only the first sample left 1,350 more pixels of
65,536 unlike the CPU's in the test scene; this leaves about 420, all on edges.

`gfx3d.occlusion_ring`, `occlusion_turn` and `Scene.occlusion_block` are shared by the three renderers, and
`Mat4.inverse` is new.

## Alternatives

- **A half-size pass.** A quarter of the work, but an upsampling that respects depth is another pass and the CPU
  would have to copy its exact arithmetic. Rejected for now; `radius` in pixels is capped instead.
- **Horizon-based or ground-truth occlusion.** Better at thin things, several times the depth reads for each pixel
  and far more arithmetic to keep the same on three renderers. Rejected.
- **A picture of normals written by the main pass.** Smoother normals on curved meshes, but a second color target in
  every pipeline, shader and render pass. Rejected: depth-derived normals are right on flat faces, where the shade
  matters most.
- **Darkening only the ambient term.** More correct, since sunlit creases should stay bright, but the shade would
  have to be known while the items are lit: a depth pass before the main pass, doubling the vertex work. Rejected;
  `strength` is there to turn it down.
- **A random turn for each pixel with a wide blur.** Needs a noise picture or a hash the CPU must match, and blurs
  across edges without a depth test. Rejected for the 4 by 4 pattern, whose mean is exact.

## Consequences

- A scene with `occlusion` costs four more passes and about 25 depth reads for each pixel; one without costs nothing
  but one usage bit on the depth image.
- Metal reports no separate time for it; on Vulkan it is in `opaque_ms`.
- The Metal code is checked by type only until it runs on a Mac (`tools/job3d/job.sh mac`).
