# 1721. A view's overlay can wait for its frame

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.54 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

On Linux and Windows the GPU presents to a window the app host makes (std.gfx3d.10). The host draws the canvas's ops
into a shared mapping and the program blends them over its frame. The program presents inside `update`, before the
view that holds the frame's ops has even been sent, so the ops over frame N were those of frame N - 1. Measured with
`tools/job3d/overlay.ail` (a square over a background of the same grey, both stepping each frame): one to two frames
apart on that route, none on the copy route, where the host draws the ops over the frame itself. Labels and bars
placed with `camera.project` trail what they name.

`std.app` sends an app's `lines()` before its view, and holds the view back up to 16 ms while events wait
(std.app.54), so a line cannot simply mean "the ops before me".

## Decision

Opt-in, `view.overlay_first`. `show` sends `gpuask` with a number and presents nothing; `node` adds the number to the
ops as a clear `Shade` of no size; the host answers when its canvas holds the ops with that number, having drawn them;
the program calls `show` again when `overlay_ready()`, which blends and presents. No renderer changes. The Linux and
Windows hosts gain the line; the Mac host has no such route.

## Alternatives

- **Present the 3D frame one frame late**, with the ops the host has drawn by then. In step with no new call, but
  every frame reaches the screen 16 ms later, which a game feels more than a late label. Rejected.
- **Send `lines()` after the view in `std.app`.** Changes the order for every app, and the view can still be held
  back while events wait. Rejected.
- **Draw the ops in the program.** The host's text is the system's fonts through Pango and GDI+; a second text
  renderer in the program would not match it. Rejected.
- **Always on.** It needs the second `show`, which programs written before do not make: their frames would never
  present. Rejected; a later change of the default needs every app to adopt the call first.
- **A new field on the canvas node for the number.** Cleaner than a marker op, but a protocol change that three
  hosts and `std.app` must carry for one route. The marker op draws nothing on any host. Rejected for now.

## Consequences

- One more pass through `update` and `view` for each frame with the option on; the view differs each frame by its
  marker, so it is sent each frame.
- A program that sets `overlay_first` and never calls `show` when `overlay_ready()` shows nothing on the window
  route. The spec's example shows the call.
- On a Mac the IOSurface and the view travel in one batch and the host draws both; whether a display refresh can
  fall between them there has not been measured.
