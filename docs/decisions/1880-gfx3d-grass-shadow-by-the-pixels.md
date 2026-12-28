# ADR 1880: on Metal the pixels of a blade look up its shadow, not its points

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.95 (no change: the picture is the same)
- Amends: [ADR 1807](1807-gfx3d-grass.md)

## Context

A blade takes the sun's shadow from one texel of the shadow map, at its root.
Its points read that texel, so the main pass bound the map of the same
picture to its vertex stage. Metal keeps the order of a texture that is
written and read: all points of the pass, those of the ground and the houses
too, then start only when the map is drawn, and the map is drawn behind the
pixels of the picture before. Apple's chips otherwise run the points of one
picture beside the pixels of another, which is what a picture recorded ahead
lives on.

The Living Chronicle saw it on an M2 at 1080p, on a walk through its village:
6.8 ms a picture without grass and 11.4 with it, while the card's time for one
picture did not change (16.7 and 16.5 ms) and its shadow map took 5.2 ms.
That fits the wait; how much of it goes with the wait is for the M2 to say.

## Decision

In a scene with the sun's shadows, `grass_late_v` hands on both colours of
each point, in the sun and out of it, with the root's texel and depth, and
`grass_late_f` reads the texel and takes one of the two. All points of a
blade have the same root, so this is the colour the point would have had. No
other point of a picture in clear weather reads a texture that it draws;
`tools/check-msl.py` fails for a new one.

Under snow or a cover (`Scene.grass_weathered`) the map also says how tall a
blade is, so there the points read it as before, and so do falling rain and
its rings (changed by
[ADR 1882](1882-gfx3d-rain-cover-a-picture-late.md)). Vulkan and the processor's renderer stay as they are: a card that
draws whole pictures at a time gains nothing from it.

## Consequences

- A point hands on 8 numbers in place of 3, and its colour is worked out
  twice from where the sun comes in; what goes before, most of the work, is
  shared.
- Each pixel of a blade reads one texel. The chip shades each pixel once.
- Two more pipelines, made with the first scene that has grass and shadows, or
  in `Renderer.prepare`.
- Every point of 26 scenes has the same place and colour to the last bit when
  the shader is run on the processor.

## Rejected alternatives

- **The points read the map of the picture before**: also no wait, but a
  shadow comes one picture late, and the squares of a map kept in turns
  (std.gfx3d.104) would need their old places as well.
- **The points' colour without the sun, and the sun's part beside it**: the
  tone's curve and the screen's gamma are worked out by point, and are not a
  sum of the two.
- **All of a blade's light by the pixel**: more numbers to hand on, and a
  field covers most of a picture.
