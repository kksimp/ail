# ADR 1841: a smaller picture in fast turns

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.133

## Context

A fast turn hides detail, so a game can draw those frames with fewer pixels and
spend the time saved elsewhere (issue 3515). ADR 1810's enlarger made this
possible, but a change of drawn size freed and made the frame's pictures again,
which is a hitch in the very frames that should be quickest.

## Decision

- The game decides, frame by frame, with `scene.shrink`: it knows a turn from
  its input before the camera moves, and a turn from a cut. The renderer has no
  rule of its own.
- `prepare_shrinks` names the factors, and `prepare` makes a set of pictures for
  each. A factor not named is drawn as the nearest named, so no frame in play
  makes pictures. With none named nothing changes and nothing is kept.
- A shrunk frame mirrors the full frame before it. Smoothing over frames starts
  again at a change, which the turn hides.

## Cost

A named factor keeps one more set of the frame's pictures, at its own size: at
1080p drawn and 1.25, about the memory of a 1536 by 864 frame's color, depth,
effect and enlarging pictures, which depends on the effects in use. Nothing is
shared between sets.

## Rejected

- Drawing into a part of the full-size pictures: no memory, but every pass that
  reads a picture would need its edges, on two GPU APIs.
- A rule in the renderer that watches the camera: it cannot tell a cut from a
  turn, and sees the turn a frame late.
