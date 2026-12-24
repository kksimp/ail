# ADR 1753: halos, shafts and bloom are laid over the frame, not summed

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.46, std.gfx3d.59, std.gfx3d.62

## Context

Bloom (ADR 1714), lamp halos (ADR 1729) and shafts of light add light to the
frame after tone mapping, so the frame holds screen values from 0 to 1. They
were summed: `d + a`, cut at 1. With all three on, a lamp before a bright
sky got a halo, a shaft and a glow on top of each other, and the sum was a
flat white patch with a hard rim where the cut began. Each effect alone
looked right; together they washed the picture out.

## Decision

Light added to the finished frame is laid over it: `d + (1 - d) * a`, with
`a` held to between 0 and 1. On dark ground this is the sum as before. On
bright ground the light counts by what the channel lacks of white, so it
nears white and never passes it, and the shape behind stays visible.

The CPU renderer does it in one function, `lit_over`. The GPU renderers do
it with the blend factors of the three add passes (source times one minus
the destination color, plus the destination), so there is no extra read, no
extra pass and no cost.

## Rejected alternatives

- **Add before tone mapping, in light values.** The right physical order,
  and it needs a frame of floats that the renderers do not keep (the frame
  is 8 bits a channel after the lit shader, ADR 1713). It would cost memory
  and bandwidth with every effect off.
- **Lower the default strengths.** A lamp before a dark wall then has a weak
  halo, and three effects on a bright sky still clip.
- **Cut the sum softly in each shader.** Needs the frame's color in the add
  shaders: a second read a pixel, where the blend unit has it for nothing.

## Consequences

Pictures with these effects over bright ground are darker there than
before; over dark ground they differ by under one step of 255. No golden of
the test suite changed. The three renderers keep agreeing within their
limits (`tools/job3d/gpu.ail`).
