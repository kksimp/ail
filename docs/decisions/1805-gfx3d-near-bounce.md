# ADR 1805: bounced light from what is on screen

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.93

## Context

kksimp/ail#3463: a room is black wherever the sun and the lamps do not reach.
Probes (ADR 1806) give the far and steady part of bounced light. What is left is
the near part: a sunlit floor that lights the wall at its foot in its color.

## Decision

`Light.near_bounce` and `Light.near_reach`. A half-size pass after the solid
items walks four ways through the depth and gathers the colors of what rises
into each walk's view. The result is not added as light times the surface's own
color, which no picture holds, but multiplies the pixel by
`1 + share * got / max(ambient, own)`. That is exact for a surface that shows only
its ambient light, which is where bounce is seen, and bounded elsewhere.

- The pass reads the frame it lights, so there is no lag of a frame, no history
  and no ghosting, and no surface shader changes.
- The places are a fixed 4 by 4 pattern, averaged over 4 by 4 places at the same
  distance, so the CPU's and the GPUs' pictures agree.
- Off by default; at 0 no pass, picture or pipeline is made.

## Rejected

- **Gather the frame before and apply it in the surface shader** (the first
  plan). It knows the surface's color, so it also lights a surface with no
  ambient light, but it changes every surface shader of three renderers, lags a
  frame and needs a history to hide its noise.
- **A buffer of surface colors.** A second attachment in every surface shader
  and four more samples a pixel to write, for the one case of zero ambient light.

## Costs and limits

- A surface with no ambient light stays black. Give a scene a little.
- On a surface lit brighter than its ambient light the color is taken to be as
  bright as the surface can be, so dark paint in the sun gains a little too much.
- Only what is on screen gives light, and nothing brighter than the picture's
  white.
- Not timed on a card. It reads about 16 places and colors for every fourth
  pixel, and on a tile GPU breaks the main pass once more.
