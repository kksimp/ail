# ADR 1751: colour grading of the finished frame

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.76

## Context

Tone mapping (std.gfx3d.39) fits the light to the screen, but a game then
sets a mood: a warm evening, a washed-out memory, a harsh noon, darker
corners that draw the eye in. That was not possible without a program
changing every color and light of its scene.

## Decision

`Scene.look` is a `Look`: a tint, a saturation, a contrast and a vignette,
applied to every pixel of the finished frame in one pass, after bloom and
smoothing and before a window's overlay. The arithmetic is on screen values
and is one short function, `gfx3d.looked`, which the CPU renderer calls and
the two GPU shaders repeat, so the three agree to within one step of 255. A
look with the default values makes no pass at all.

It is a pass of its own and not part of the lit shader because the
background, the sky, fog, particles, veils and bloom must be graded alike,
and they come from many shaders.

## Rejected alternatives

- **A lookup cube (a 3D texture of colors), as film tools export.** The most
  general, and the usual choice of large engines. It needs a file format and
  a 3D texture on three renderers for what four numbers do in most scenes.
  It can be added to `Look` later without changing these fields.
- **Grading in linear light before tone mapping.** More exact for the tint,
  but tone mapping is done per fragment in the lit shaders, not on the frame,
  so the background, fog and bloom would be left out.
- **Lift, gamma and gain per channel.** Nine numbers that few can set by
  hand; tint, saturation and contrast cover the common wishes.

## Consequences

One more full-frame pass and a frame-sized picture when a look is set. The
frame holds 8 bits a channel, so a strong contrast can show steps in a
smooth sky.

## Amendment, 2027-01-01: split and fringe (kksimp/ail#3660)

`Look.split` and `Look.fringe` were carried as a patch by a game and are
offered by it for the std. Both are 0 by default, need no new pass, and cost a
few instructions (`split`) or two reads (`fringe`) a pixel in the look's pass.

`shadows_tint` and `highlights_tint` (kksimp/ail#3284) are two colors mixed by
the pixel's brightness, for a game whose shade and sun need hues that `split`'s
blue and amber do not give.
