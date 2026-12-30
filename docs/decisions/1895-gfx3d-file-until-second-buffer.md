# 1895. A 3-D view keeps its copied frames' file until the second buffer is shown

- **Status:** Accepted
- **Date:** 2026-12-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.35 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

A view that copies its frames gives the host a file with two buffers by its path, and removes the file at the first
`vsync`, as `std.gfx.8` says. A resize makes a new file. The host sends a `vsync` at every redraw, with the number of
the buffer it drew and nothing about whose. So a redraw of the old surface, between the last answer the view waited for
and the host's reading of the new lines, says buffer 0, and the new surface's first frame is buffer 0 too. The view took
it as the answer, removed the new file, and the host could then not open it: no picture, and no further `vsync`, until
something made another surface.

On a virtual screen with a view of about 540 by 370 that changes its size every three frames, while the window is pulled:
19 of 26 runs of a few seconds stopped.

## Decision

The view removes the file when the host answers buffer 1. The old surface stays at the buffer it last showed. If that was
buffer 1, its late redraws are not what the view waits for at first, and they are over when the new buffer 0 is answered.
If it was buffer 0, it can never say 1. So the answer comes from the new surface, which the host has then opened.

A late redraw is still taken as the answer to the new buffer 0. That starts the second frame early, in the other
buffer, and does no harm.

`std.gfx.host` has one surface for its whole run and keeps removing the file at the first `vsync`.

## Rejected alternatives

- **A number for the surface, in the `surface` line and repeated by the `vsync`.** It says the same in three hosts and
  the program, and a program with an older host would keep the fault. This needs no change to a host.
- **Removing the file when the view closes.** A program that is killed would leave the file behind, always.
- **Waiting for a host's answer to `viewoff`.** No host answers it, and it costs a turn at every resize.

## Consequences

The file stays one frame longer. On Windows nothing changes: the mapping has a name and is held while the view uses it.
