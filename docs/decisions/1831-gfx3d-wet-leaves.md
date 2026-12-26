# ADR 1831: rain leaves a cut-out without wet shine

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.123
- Amends: [ADR 1692](1692-std-gfx3d.md)

## Context

`Scene.wetness` made every surface that faces up shiny (std.gfx3d.49). Grass
and leaf cards have normals that point up, so in rain they mirrored the sun
and lamps: white tufts by day, and a lawn that looked snowed on under a
street lamp. A game building its rain found it.

## Decision

- **An item with a `cutoff` and no `layers` gets no wet shine and no puddle,**
  by default, on every renderer and with or without `Scene.puddles`. It is a
  fault in the pictures, so it is not an option.
- **It still darkens, half as much,** as wet leaves do.

## Rejected

- **No change at all for cut-outs in rain:** wet plants are darker.
- **A normal of their own for leaf cards:** it changes their dry light too.

## Not yet

A field on an item for how much rain it takes, for land that holds turf and
bare earth in one picture.
