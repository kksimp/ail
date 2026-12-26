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
- The first frame after a change of size walks the frame before (mirrors and
  contact shadows) too. Vulkan first draws that frame's colors and depths over
  into the pictures of the new size, two copies on the GPU in that frame alone,
  so that every read is at the size being drawn.

## Cost

On Vulkan every size's color, resolved and depth pictures lie in the same
memory, as only one size is drawn at a time. A named factor then adds, counted
from the formats with no effects on and not measured, about 30 MB for 1.25 at
1920 by 1080 and 54 MB at 2560 by 1440 (read-back pictures and the enlarger's),
where separate pictures would take 78 and 138. Effects in use add their own
pictures. Metal shares nothing: its color and depth stay in tile memory where
it has it.

## Rejected

- Drawing into a corner of the full-size pictures: no memory and any factor,
  but every pass that reads a picture (some two dozen shaders in each of SPIR-V
  and Metal) would need the corner's scale and would have to stop at its edge,
  where a filtered read takes in the last full frame. Sharing the large
  pictures' memory gets most of the saving and changes no shader.
- A rule in the renderer that watches the camera: it cannot tell a cut from a
  turn, and sees the turn a frame late.
