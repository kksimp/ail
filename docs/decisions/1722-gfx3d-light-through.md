# 1722. Thin surfaces can let light through

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.55 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

A cut-out's normal already faces the viewer on both sides (std.gfx3d.25), so a leaf seen with the sun is lit. Seen
against the sun it got the ambient light alone and was the darkest thing in the picture, where a real leaf or blade
of grass is at its brightest: light comes through it. Trees and meadows looked wrong from half of all directions.

## Decision

`Instance.through`, 0 by default. A light behind the surface adds `through` times what it would add from the front,
with the same shadow and no highlight; the sun and the point lights both. It is one more term in the lighting the
three renderers share, and no new syntax.

The value rides in the instance record's number of maps, from 16 up, in 255ths: the record has no free place and a
float holds the sum exactly. So the renderers use `through` in 256 steps, which `Instance.let_through()` gives.

## Alternatives

- **Tie it to `cutoff`** (every cut-out lets a fixed share through). No field, but fences and grates are cut-outs
  too and let nothing through. Rejected.
- **A color for the light that comes through** (leaves turn it yellow-green). The surface's own color already
  tints it, which is most of the look; a second color is one more vector in a full record. Left out until asked for.
- **A thickness map and a wrap term** (subsurface scattering as skin needs). For closed meshes, not cards; much more
  to keep the same on three renderers. Rejected here.
- **A wider instance record** for the one float. 16 more bytes for every instance of every scene. Rejected.

## Consequences

- A scene with any `through` above 0 draws with the lamps' pipelines, as one with a cut-out already does.
- On a closed solid mesh `through` lights its shaded side; that is the program's choice to make.
