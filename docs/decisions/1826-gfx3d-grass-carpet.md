# ADR 1826: grass closes to a carpet at the camera at the cost of a thin field

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.95
- Amends: [ADR 1807](1807-gfx3d-grass.md)

## Context

The Living Chronicle wants lush grass to read as one carpet with no soil
between the blades. In its trial faint tufts (`tufts` 0.3) and 1200 blades a
square unit did, 450 in full tufts did not. Drawn as ADR 1807 thins a field,
1200 sends 2.7 times the blades of 450, most of them where nobody can tell
how many there are. (That trial drew 1024: a square held at most 65,536
blades, so any `density` over that was the same field.)

## Decision

- **`density` is the number close by.** The defaults are `density` 1200,
  `near` 5 and `thin_from` 15 (they were 300, 10 and 25). From 15 units on
  that is 90,000 blades over the distance squared, where 450 thinned from
  10 and 25 on kept 112,500, so the carpet is paid for by the near ground
  only.
- **Blades widen by less than the share left out.** At the share `s` a blade
  is `s^-0.75` as wide (`grass_widen`), not `1 / s`. By the old rule a blade
  50 units off would be a strip 0.4 wide, as wide as it is tall; now it is
  0.17, near the 0.12 it was in the old field. The grass covers `s^0.25` of what
  it does at the camera, and since ADR 1822 the ground there has its colour.
  `Blade.even` counts with that cover, so the mean colour still holds.
- **Near squares are drawn in parts.** A square of 8 units near the camera
  sent all its blades when one corner was near. The blade's number now
  says which part it stands in: every fourth blade in the same quarter,
  every sixteenth in the same quarter of that (`grass_place`). A square
  within 16 units is drawn as quarters and those within 8 as quarters again,
  each culled and thinned by its own distance, with the same blades as the
  whole. The first blades of any count are spread evenly over the parts.
- **Nine points within 5 units and three from 15 on** (they were 12 and 40).
  Side by side at 1080p the pictures cannot be told apart (blocks of 4 by 4
  pixels differ by 0.3 of 255 levels); it is a fifth of the points, and on an
  RTX 3070 points are the larger part of what grass costs.
- **The nearest squares are sent first,** along every line of sight, so a
  card can leave out what they hide, and the sides of the view are worked
  out once a frame: half the program's time for choosing squares.
- **`tufts` is 0.3 by default**; 0.6 and more is for dry, rough places.
- **A square holds up to 262,144 blades**, 4096 a square unit. Their places
  no longer repeat after 65,536.
- **Rain darkens blades and the ground under them alike** (std.gfx3d.115),
  half as much as bare ground, with no shine and no puddle, after
  [ADR 1831](1831-gfx3d-wet-leaves.md). Blades took no part in rain before,
  while the ground under them darkened, shone and held puddles, so a wet
  field ended in a line. Blades under a roof darken too: they do not read
  the rain's map.

Blades and points sent, the meadow of `tools/job3d/grass.ail`, camera 5, 30
and 90 units from its middle:

| field | 5 | 30 | 90 |
|---|---|---|---|
| 450 as before | 638,000 / 3.50 M | 661,000 / 3.60 M | 714,000 / 4.07 M |
| 1200, this decision | 632,000 / 2.66 M | 641,000 / 2.65 M | 634,000 / 2.63 M |

The Vulkan shader draws the CPU renderer's picture (`tools/job3d/gpu.ail`,
0 of 256 blocks differ).

## Consequences

- A thin field (`density` 100, say) is thinned from 5 units on as well. A
  program that wants its few blades to stay raises `near`.
- More draws close by: about 40 parts where there were some 10 squares.

## Rejected alternatives

- **1200 thinned as before.** 1.7 million blades sent for a picture that
  cannot be told from this one.
- **Smaller squares everywhere.** Four or sixteen times the draws out to
  `reach`; only the near ones gain.
- **A limit on blades by distance, whatever the density.** One curve for all
  fields is simpler to state, but then `density` does nothing far off, and
  a thin field of tall straws would not thin as it should.
