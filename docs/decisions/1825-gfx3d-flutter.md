# ADR 1825: leaves shake by a number for each vertex

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.118
- Amends: [ADR 1692](1692-std-gfx3d.md)

## Context

A swaying plant leans as one piece in a gust. Leaves also shake on their own,
and a still crown in a wind looks like plastic. The Living Chronicle asked for
it as an option that costs nothing when unused.

## Decision

- **`Mesh.flutter`, a number for each vertex** of a mesh with `Mesh.sway`, so
  a merged tree shakes its leaves and not its trunk. Empty by default.
- **Done in the vertex shader,** from the clock and the vertex's place. The
  number is packed with the blue of the vertex's color, so no buffer or item
  record grows, and other vertices skip the work by one test.
- **Full up to 20 units along the view, gone at 40:** far off, a few
  centimetres are less than a pixel and only flicker.
- **Not in the shadow map:** shaking shadows cost the map's vertices for a
  motion that is hard to see.

## Rejected

- **A strength for each item:** an item's record has no room, and a merged
  tree could not keep its trunk still.
- **Shaking every swaying item:** a change to pictures drawn today.
- **A second list in the GPU's buffers:** memory for every mesh, used by few.
