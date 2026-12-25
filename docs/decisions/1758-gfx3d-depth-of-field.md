# ADR 1758: depth of field blurs what is behind a distance, and only that

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.79

## Context

A game asked for a blurred background in close-up talks, on Macs of the M1
class at 30 frames a second. The requirements: off by default at no cost and
with the same bytes, a sharp person in front must not bleed into the blur,
the sky and see-through things need a sensible depth, and it is a library
call, not syntax.

## Decision

`Scene.focus Focus?` with `distance`, `range` and `blur`. One pass over the
whole frame after bloom and before smoothing over frames, on the CPU, Vulkan
and Metal alike:

- A pixel's share of the blur grows from 0 at `distance` to 1 at `distance +
  range`, by the depth of the solid surface it shows. The sky counts as far.
- A blurred pixel is the mean of itself and 16 pixels on the ring ambient
  occlusion uses, the radius being its share of the widest. Each of the 16
  counts by its own share, so a sharp pixel counts 0: nothing in front bleeds
  into the blur. A pixel with share 0 is passed through to the bit.
- Only what is behind is blurred. There is no blur before the distance.
- See-through items write no depth, so they blur with the solid surface
  behind them: smoke before a far wall blurs, a window pane before a near
  face does not.
- The radius is a share of the frame's height, at most 24 pixels, so a look
  set once holds at any size and 16 pixels never spread too thin.

## Rejected alternatives

- **Blur before the distance too.** A near blur must spread over sharp
  pixels behind it, which needs a second pass and layers. The request was a
  background blur; a near blur can be added as another field.
- **Blur at half size, then enlarge.** A quarter of the reads, but the
  enlarging mixes blurred and sharp pixels at every edge of the sharp thing
  unless a full-size pass sorts them again, and the pass through "to the
  bit" for sharp pixels is lost. The full-size pass leaves sharp pixels at
  two reads each. To be reconsidered with a measured cost on an M1.
- **A blur in two passes, across then down.** Cheaper for wide blurs, but a
  radius that changes from pixel to pixel does not split that way without
  smears at depth edges.
- **Give see-through items a depth.** They would cut holes in the depths
  that ambient occlusion and smoothing read.
- **A new keyword or block.** Nothing here needs syntax.

## Consequences

A scene without `focus` takes no new branch in any shader and draws the same
bytes. With it, Vulkan and Metal resolve the solid items' depths as for
ambient occlusion, and draw one more pass of at most 34 reads a blurred
pixel. The 16 places show as a faint pattern in a blur wider than about 20
pixels; smoothing over frames does not hide it, since the ring does not turn.
