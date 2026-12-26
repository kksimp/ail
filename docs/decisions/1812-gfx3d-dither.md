# ADR 1812: `Grade.dither` breaks up bands with a fixed fine pattern

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.101, std.gfx3d.39

## Context

A frame has 8 bits a channel. In a dark sky, in fog or on a wall far from its
lamp one level is many pixels wide, and the eye sees the steps (issue 3461).

## Decision

`Grade.dither`, off by default: the surface shader adds interleaved gradient
noise (Jimenez, "Next Generation Post Processing in Call of Duty", 2014; one
line of arithmetic) of up to half a level each way as the last thing before
its color is written. One effect bit, `EXTRA_DITHER`; the tone the frame
block holds is a quarter higher, so the shaders that hold every effect and
draw until a set is made know it too, with no new number in the block.

## Rejected alternatives

- **Dither in the last pass over the frame.** The frame is 8 bits before the
  first pass, so the bands are in it already; noise on top hides nothing.
- **A pattern that changes each frame.** It shimmers without smoothing over
  frames, and a still picture would no longer be the same twice.
- **The 4 by 4 pattern of `shaft_start`.** 16 values show as a grid on a
  large even surface.
- **On by default.** Every graded picture would change.

## Consequences

Passes after it round once more, so some of the smoothness is lost under
ambient occlusion or bloom. Enlarging 1.5 times and sharpening (ADR 1810) make
the pattern larger: on a dark sky it is then 3 levels off its mean at most and
one on average, faint even at four times the brightness.
