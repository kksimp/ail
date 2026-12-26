# 1850. A shop window shows the house across the street in its place

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.140 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1845](1845-gfx3d-live-environment.md)

## Context

A live environment is seen from one place. Every window along the street looked up its picture by direction alone, as
if the houses were endlessly far away, so a window ten steps on showed the same door in the same corner, too large,
and it slid along with the eye (#3458).

## Decision

`refresh_environment` takes `walls`, two corners of the box between the house fronts. The mirrored line is followed to
the box, and the picture is asked for that point. No new syntax, no field of the scene and no effect bit.

- **What it costs.** With walls, about 30 operations a pixel that mirrors the surroundings. Without, one compare on
  such a pixel and nothing on any other: on Vulkan only the shaders that mirror surroundings have the code.
  They have one branch more each, which `std_gfx3d_lean` counts.
- **The windows themselves stand on the box or a little behind it.** So a place outside is first moved to the nearest
  place on it, in full up to 1 outside and fading to none at 3. A house in the next street keeps its plain mirror
  with no edge where the box ends.
- **The place the pictures were drawn from moves with the fade.** Taking the new place at once would shift the whole
  mirrored street six times a second while the game's own place walks along.
- **The box is an argument of each call**, beside `at`, since a game that turns a corner changes both together.

## Alternatives

- **An effect bit.** Nothing at all for a car's paint without walls, but one bit is left, and one compare is under
  what can be timed. Rejected.
- **A turned box.** A street at a slant would need three more numbers and a turn of two directions a pixel. Left out
  until a game has such a street; the box grows by three numbers then, with nothing changed for callers.
- **A box for each house**, or depth beside the pictures. Puts a parked car in its place too, at several times the
  cost a pixel. The flat mirror for one large window is the better use of that time (#3458).
- **Follow the line only for windows.** Car paint gains as much, since a car's side is flat too.

## Consequences

- House fronts and the road are where a true mirror has them. A car or a person between them is shown as if painted on
  the far wall: too large, and moved sideways the more, the nearer it stands to the window.
- The frame block grows by 48 bytes on Vulkan, which moves the lamps' part from 2336 to 2384, and by 48 on Metal.
