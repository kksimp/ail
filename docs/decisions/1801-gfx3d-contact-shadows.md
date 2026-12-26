# ADR 1801: the sun's contact shadows in std.gfx3d walk the frame before, in the main pass

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.90

## Context

The sun's shadow map cannot hold small things: a blade of grass, a stone, a
collar, a cup on a table. A meadow and the people in it read flat for that
reason. A game asked for the screen-space shadows of Bend Studio's "Days
Gone" (issue 3460): off by default, free for a scene without them, the same
on the three renderers, and cheap enough for an M1.

## Decision

`Light.contact`, a length in world units. While a surface is shaded, a pixel
that faces the sun and that the map leaves lit walks that far towards the
sun through the depths of the frame before, and is in shadow where
something that frame showed stood in the way.

- **In the main pass, not a pass over the screen.** Only the sun's light is
  taken away, and that light is added while the surface is shaded. A pass
  over the finished frame no longer knows which part of a color the sun
  gave. Bend's pass runs before lighting, on depths drawn ahead; std.gfx3d
  draws no depths ahead of its solid items, and a second pass over a huge
  world's geometry costs more than the shadows are worth.
- **The frame before**, found with the camera matrix it was drawn with, as
  the mirrored frame is (ADR 1781): its depths are whole when the walk
  needs them. A turning camera still finds the right pixel of a still
  world.
- **Only where that frame showed the place itself.** Where its depth at the
  pixel's own place is another, the place was hidden or outside the frame,
  and the walk would read something else's depths: no shadow there.
- **A length in world units, one place a pixel.** The walk shrinks on the
  screen with distance, so a near surface asks up to `contact_steps` places
  and a far one fewer; under 1.5 pixels it asks none, and the shadow fades
  in between 1.5 and 3. Detail follows distance with no setting, which is
  what weaker hardware needs.
- **Places closest at the start**, at the square of their share of the
  walk, each pixel from its own offset. What stands on the ground is found
  by every pixel beside it; further along a thin thing is found by some
  pixels only, which shows as a shadow that thins out, not as bands.
- **A thickness**, a quarter of the length: a walk that passes well behind
  what the frame showed passes behind it.
- **One more effect bit**, `EXTRA_CONTACT`, the block of the mirrored frame
  with one more number, and no picture of its own: the depths are those a
  scene with ambient occlusion already keeps.

The method is Bend Studio's (SIGGRAPH 2023, code under Apache 2.0); none of
its code is used, since that is a compute pass over depths drawn ahead.

## Rejected alternatives

- **Bend's compute pass as published** (the issue's proposal): 60 reads a
  pixel in waves, on this frame's depths, before lighting. Needs the depths
  drawn ahead (see above), compute shaders on three renderers, and a
  software twin; its strength, exact thin shadows over a long walk, is more
  than a contact shadow needs.
- **A pass after the frame that darkens the color.** It would also darken
  ambient light and lamps, and shade twice what the map already shades.
- **A length as a share of the picture's height** (the issue's form). A far
  hill would then walk as many pixels as a near stone, and pay as much.
- **Even steps.** With fewer places than pixels, thin things near the
  surface are missed by most pixels and the shadow at their foot, the part
  that matters, turns to noise.
- **This frame's depths where cut-outs are drawn depth first.** Right for
  those items only; two answers in one picture. Left until solid items
  have such a pass.

## Consequences

- The shadows lag one frame. Behind something that moves fast across the
  screen they trail by one frame's movement: 5 cm for a foot at 1.5 m a
  second and 30 frames a second. A turning camera has none in the strip it
  has just brought in.
- Only what the frame before showed casts them: nothing off the screen,
  nothing hidden, and nothing thicker than a quarter of the walk behind its
  front. The shadow map keeps the large shadows.
- The first frame, and the first after a change of size, have none.
- A scene with `contact` is drawn in parts with its depths kept, as one
  with ambient occlusion is; on Metal those depths are copied once more a
  frame. Cut-outs get their exact depth.
- The cost is one read for the own place and at most `contact_steps` reads
  of the depths for each lit pixel that faces the sun and is near enough;
  other pixels pay a test.
