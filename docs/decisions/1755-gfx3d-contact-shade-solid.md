# ADR 1755: the contact shade counts what is seen as solid behind

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.61
- Amends: [ADR 1731](1731-gfx3d-contact-shade.md)

## Context

The contact shade (ADR 1731) is a second, tighter ring of ambient occlusion.
It works from the frame's depths, so it knows only what the camera sees. A
ball on a floor hides its own underside: the floor next to its foot saw
nothing within the tight radius, and the first shade appeared where the
ball's visible front came within reach. The result was a dark ring with a
gap between it and the ball, an outline and not a shadow. The sum also had
no upper bound for one place, so two surfaces that all but touch gave grain.

## Decision

For the contact ring only, a place the picture shows counts as solid for
`radius` behind it along the pixel's line from the eye. Each place is moved
back along that line, by at most `radius`, to where it is nearest the pixel's
own place, and the ring's sum is taken with that place. One place's part is
held to `1 / r` (`r` the ring's radius) and multiplied once more by its
`1 - far / r²`, so the shade falls off smoothly and has no grain.

The cost is one dot product, one clamp and one multiply-add for each of the
ring's 16 places, and one line direction a pixel. The wide ring is unchanged,
so a scene with no contact shade draws as before, to the bit.

## Rejected alternatives

- **A thickness for the wide ring too.** It darkens the wall behind every
  post and railing, which the wide ring's softness does not hide.
- **March the sight line through the depths (screen-space shadows).** Finds
  the same hidden underside only when a light's direction is given, and the
  contact shade is the shade of the sky, which has none.
- **Draw the depths from below as well.** A second depth pass for one effect.
- **Leave the sum unbounded and blur wider.** The blur is 4 by 4 and shared
  with the wide ring; a wider one softens every crease.

## Consequences

The shade under a ball or a barrel starts at its foot. In a square crease
(wall on floor) the contact shade is a little weaker than before at the same
`contact`, because of the bound; `contact` can be raised. Pictures with a
contact shade change; `tests/cases/std_gfx3d_contact` checks the same facts,
with the rows it reads moved by two.
