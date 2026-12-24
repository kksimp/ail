# 1736. New meshes reach the GPU within a time limit a frame

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.73 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

A game that walks through a large world adds land chunks while it plays. The frame after `add_mesh` handed the whole
mesh to the GPU: on software Vulkan 41 ms for 524,000 triangles and 160 ms for 2.1 million, after preparation was
made 2.3 times faster. The Living Chronicle measured 45 to 49 ms frames on a real card while walking, and had begun to
cut its meshes into pieces by hand.

## Decision

`renderer.set_load_limit(ms)`. With a limit, each frame writes the waiting meshes to a staging buffer in pieces of
64 KB, looking at the clock after each, and copies what it wrote to the GPU's memory before the frame is drawn. It
stops when the time spent plus the time the copy is expected to take (from the last copy) reaches the limit; what a
frame went over is taken off the next. A mesh joins the drawn ones when its last byte is copied. At least one piece is
written a frame, so loading always ends. `renderer.ready(handle)` and `renderer.loading()` tell the game where it is.

No limit is the default, so programs that exist behave as before. No new syntax.

Measured on software Vulkan with a 4 ms frame and a 2 ms limit: 524,000 triangles arrive over 28 frames whose middle
is 6.4 ms (50 ms in one frame without the limit); 2.1 million over 110 frames.

## Alternatives

- **Prepare on a worker task inside the renderer.** Tasks are bound to a scope (ADR 0095), so a task cannot outlive
  the call that started it; the renderer would need a thread of its own for good. Rejected for now; a game can
  prepare on its own task and hand over the prepared bytes (`gfx3d.prepared`, std.gfx3d.75): the bytes ride on the
  `Mesh` itself, so no call takes a new type and a mesh not prepared works as before.
- **A limit in bytes.** Simple and exact, but the right number differs by machine and by what else the frame does.
  A time is what the game knows. Rejected.
- **Draw a mesh that is partly there.** Its indices arrive last, and a hole in the land is worse than a late chunk.
  Rejected.
- **Copy in the frame's own command buffer, without waiting.** Saves one wait a frame, but a mesh would be drawn in
  the frame that copies it, and an error would leave half a frame recorded. Left for when a real card shows the wait
  matters.
- **Limit on by default.** Would change when a mesh first shows in programs that exist, and off-screen renders
  would need several frames. Rejected.

## Consequences

Pictures follow (std.gfx3d.74): whole ones, as their bytes go to the GPU in one copy already and a picture in
parts would need its sizes shown one at a time; that is left until a game's pictures are measured to stall a frame. On Metal a mesh's buffers are shared with the GPU, so the pieces are
written straight into them and no copy follows. The writer (`gfx3d.mesh_shape`, `gfx3d.feed`) is shared by the two.
