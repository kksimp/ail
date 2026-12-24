# ADR 1757: a normal that faces away mirrors the sky as its other side

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.48
- Amends: [ADR 1719](1719-gfx3d-sky-mirror-wetness.md)

## Context

The share of the sky a surface mirrors grows as it is seen at a flatter
angle: `0.25 + 0.75 * (1 - max(n.v, 0))^5`. With `n.v` below 0 that is the
whole of it. On closed shapes `n.v` is never far below 0. A crown's cards
(std.gfx3d.67) show both sides and all take the normal of one round body, so
the cards on the crown's far side, seen through its gaps, have a normal that
faces away from the eye. In rain every such card that faced up mirrored the
sky in full: pale cards scattered through a green crown.

## Decision

The share goes by `|n.v|`: `0.25 + 0.75 * (1 - min(|n.v|, 1))^5`. A normal
that faces away counts as the surface's other side. The height `t` of the
sky that is mirrored needs no change: it is the mirrored direction's, which
is the same for `n` and `-n`.

## Rejected alternatives

- **Turn the normal to the eye in the lit shader for every light.** It
  would undo the crown's shading as one round body (ADR 1739's point).
- **No rain on items with a cut-off.** Leaves are wet in rain; the fault was
  the full mirror, not the wetness.

## Consequences

Closed shapes are drawn as before: their `n.v` is at or above 0 but for a
sliver at a silhouette. Two-sided items lose a mirror they should never have
had. No cost: an absolute value in place of a maximum.
