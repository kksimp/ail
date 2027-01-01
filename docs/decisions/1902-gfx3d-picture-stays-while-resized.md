# 1902. A 3-D view's picture stays on screen while the view is resized

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.35 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

After `view.resize` the next `show` sends `viewoff`, makes what the new size needs and draws. Every host took the old
picture away at `viewoff`, and the first one of the new size came later: at once with the other lines where frames are
copied, a turn or more later where the program draws into a window of the host's. Between the two the canvas was empty.
A game saw its map missing for one picture in 7 of 36 quick pulls on macOS. Filmed on a virtual screen on Linux, 60
pictures a second during 70 quick resizes: no 3-D picture in about 40 of 720 pictures with copied frames and in about 130
with the GPU's own window.

The Windows host had a worse fault in the same place. It opens the mapping of a `surface` line on the thread that reads
the lines, and does a `viewoff` later, on the window's thread. The two come together, so the late `viewoff` threw away the
new mapping: no picture and no further `vsync`, so the view stayed empty for good. On real Windows that happened in 60 of 60
rounds of resizes (`tools/app-host/windows/KeepCheck.cs`), with the repaired host in none. It is as old as `view.resize`
(seed 2026.12.23b), wherever frames are copied, which on Windows is the default.

## Decision

A `viewoff` that belongs to a resize says `"keep":true`. The host then leaves the old picture where it is, and the line
that brings the new one replaces it: `gpu` (macOS), `surface` (copied frames, all hosts) or `gpuwin` (Linux, and Windows
when asked for), which keeps the child window and changes only its overlay. `view.close`, and a view that goes over to
copied frames, take the picture away at once as before.

The Windows host takes away at a `viewoff` only the mapping that was there when the line was read.

A host or a program from before this works with a new one of the other, as it did before.

## Rejected alternatives

- **No `viewoff` at a resize.** The macOS host would never let go of the old IOSurfaces, and older hosts would keep a
  window the program no longer draws in.
- **A copy of the last picture in the host, drawn stretched until the next.** It costs a copy of the picture at each
  resize, and the old picture is still there anyway.

## Consequences

The macOS host and, for copied frames, every host show the old picture stretched over the canvas. Where the GPU draws
into a window of its own it is not stretched: room the window gains shows the app's background (std.app.57) until the next
frame. The old picture's memory goes some milliseconds later than before.
