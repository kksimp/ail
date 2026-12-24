# ADR 1747: eye adapting

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.77

## Context

With linear light and tone mapping (std.gfx3d.39) a scene has one exposure.
A world with a noon street and a cellar needs two, and a program has no way
to know how bright its frames come out. Games let the exposure follow the
picture, slowly, as an eye does.

## Decision

`Grade.adapt` is an `Adapt`: the brightness to aim at, the limits, and how
fast. Each renderer keeps an eye, a multiplier on the exposure. After a
frame it measures 16 by 16 pixels of the finished picture (`metered`) and
moves the eye by `eye_next`, both plain functions in `std.gfx3d` that all
three renderers call, so they take the same steps. The eye works on what
came out of tone mapping, so it is a feedback loop and needs no picture in
linear light.

Reading 256 pixels costs one small copy a frame: Vulkan copies them with a
nearest blit into a 16 by 16 picture and from there into a buffer it reads
before the next frame; Metal draws them into a 16 by 16 texture and reads it
when the frame is done; the CPU renderer reads its own frame. Nothing is
made or copied when the grade does not adapt.

Speed is per frame, not per second, like `Smoothing.keep`: a renderer does
not know the time, and a program that wants seconds can set `speed` from its
frame time.

## Rejected alternatives

- **The mean of the whole frame through smaller and smaller copies.** Exact,
  but a chain of passes on each GPU for a number that 256 samples give to
  within a few percent, and three renderers that would no longer measure the
  same pixels.
- **A histogram, dropping the brightest and darkest shares.** Steadier when
  a lamp fills part of the view; needs compute shaders or a larger readback.
  It can replace `metered` later without changing `Adapt`.
- **Measuring before tone mapping, in linear light.** The usual way where
  the frame is kept in floats. Here tone mapping is done per fragment and
  the frame holds 8 bits, so only the finished picture is there to read.
- **Leaving it to the program**, which can call `render` at a small size
  and set the exposure itself. That draws the scene twice.

## Consequences

The eye is one frame late (two in a window that does not wait for the GPU).
Sixteen places a side can miss a small bright thing, so the measure can
flicker by a little as such a thing moves; `speed` smooths it.
