# ADR 1848: snow on grass

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.130

## Context

`Scene.snow_cover` (ADR 1838) whitens the items of a scene. Grass
(std.gfx3d.95) is no item: its blades stayed green on white land, and its
ground, which takes the grass's color (std.gfx3d.115), hid the snow.

## Decision

Under the cover `c` a blade is `1 - 0.7c` as tall, and white from the tip
down. The low blades at the feet are gone at half a cover. Snow on the ground
under grass is the ground's own color there, so what grass keeps and lays
goes with the rest.

Close by the snow on blades is even, and on the ground it lies in patches. Far
off a whole blade takes on the snow of the ground it stands on, all of it by
the distance where blades sink away, so the field ends in no line.

A root reads one texel of the rain's square, so grass under a roof or a tree
stays green, and now also stays dry in rain.

The GPUs do this in a second copy of each blade shader (ADR 1840 has two),
made with the first scene that has snow or a cover over wet grass, or by
`Renderer.prepare`. A scene without weather runs the shaders it ran before.

## Rejected

- One shader that skips the snow by a test: the M2 pays for a longer shader
  even when it skips the work.
- Snow in the ground's patches on near blades too: a blade's tip is high above
  the ground's snow, and patches of green blades in a white field look mown.
- Even snow at any distance: past the last blades the land is white and in
  patches, and the field ended in a clear line.
- Fewer blades under snow: they would vanish one by one as the cover grows.
