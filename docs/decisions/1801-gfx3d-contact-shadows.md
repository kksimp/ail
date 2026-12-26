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
- **A length in world units, places two pixels apart.** The walk shrinks
  on the screen with distance, so a near surface asks up to `contact_steps`
  places and a far one fewer; under 1.5 pixels it asks none, and the shadow
  fades in between 1.5 and 3. The places lie `CONTACT_STRIDE` (2) pixels
  apart from the walk's start, each pixel from its own offset, and a walk
  that is longer on the screen than they cover is cut short: at most 16
  pixels of shadow with 8 places and 32 with 16, however near the eye. So
  nothing a pixel wide slips between two places and the shadow is a solid
  rim. Detail follows distance with no setting, which is what weaker
  hardware needs.
- **Cut-outs take none.** Blades of grass, leaves and cards of hair are
  many thin edges with no thickness in the depths: walked through, they
  speckle. Their pixels are not shaded; what stands on the ground beside
  them still is.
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
- **Places spread over the whole walk, closest at the start** (the first
  form of this decision). A walk that covers 60 pixels with 8 places leaves
  gaps of 10 pixels and more; a thin thing is then found by some pixels
  only, and with each pixel's own offset its shadow came out as dots: a
  dotted line beside a cart's shaft, speckles in grass. A walk as long on
  the screen as its places can cover has no gaps.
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
- A far view, where no walk is long enough to ask anything, still costs about
  0.2 ms on an RTX 3070 and 0.35 ms on an M2 at 1920x1080 (2.37 to 2.55 ms and
  4.77 to 5.11 ms with the lit world of `tools/job3d/world.ail`). Leaving
  before the first read of the depths, tried on both cards, gained nothing: the
  cost is the kept depths and the larger shader. So the docs advise leaving
  `contact` 0 in far views and where a frame's time is tight.
