# 1915. The edge of a lamp's shadow runs evenly

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gfx3d
- **Spec rules:** std.gfx3d.58 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Amends:** [ADR 1725](1725-gfx3d-lamp-shadows.md)

## Context

A lamp's shadow counted the 9 texels around a place whole, so its soft edge was a stair of four levels, each as wide as
a texel: 2 to 5 cm on the ground under a street lamp. On a round bin it drew light and dark stripes (issue 3697, from
The Living Chronicle). The sun's squares already count each texel by how much of it a square of two texels around the
place covers.

## Decision

The lamps' squares do the same in all three renderers: of the texel before the place's own `1 - part` counts, of its own
all, of the one after `part`, across and down, over 4. The same nine texels are read as before.

On the software renderer the largest step between two pixels across such an edge, close up, falls from 50 levels of 255
to 6 (`tests/cases/std_gfx3d_lamp_edge.ail`).

## Rejected alternatives

- **Four blended reads on Metal.** They look as soft, and The Living Chronicle's own timing on an M2 has them no faster
  than nine plain ones. The renderers would differ at every edge.
- **More texels.** A wider edge hides the stairs too, for 16 or more reads a pixel for each lamp.

## Consequences

A lamp's shadow edge is two texels wide where it was three, and has no levels in it. The single texel that lamps' halos
ask for (`lamp_open`) stays as it is.
