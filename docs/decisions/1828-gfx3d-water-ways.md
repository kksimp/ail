# ADR 1828: water mirrors its shore, foams there, and runs with the wind

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.120, std.gfx3d.69, std.gfx3d.84, std.gfx3d.42

## Context

Water (ADR 1741) mirrored only the sky, so a house by a lake had no image in
it; it met the land in a plain fade, and its ripples took no notice of the
wind (issue 3462). Mirroring the frame before (ADR 1781) left veils out.

## Decision

Three fields of `Veil`: `mirror`, `foam` and `by_wind`, in one effect bit
that only the veils' shaders look at. A solid item's shader is the same with
and without them, and on Vulkan a scene without them builds and draws the
veils it always did.

**The mirror walks this frame's depths.** When water is drawn the opaque items
of the frame are done and their depths are already there to be read, for
`deep` and `meet`. The line is followed through them, so what is found
belongs to this frame; only the color comes from the frame before, looked up
where that place was then. No second picture of depths has to be kept or
bound.

**Foam is made of threads.** Two smooth patterns drift past each other, and
foam is white where they are alike: thin lines that join and part, as foam
does, for two reads of a pattern that is arithmetic. Depth is measured
straight down, so the foam is as wide seen from above as along the water.

**The wind turns the four ripples that exist**, and gusts make them steeper
as they pass, with the numbers grass and cloth already sway by.

**Every pixel of water asks at the same places.** Solid items ask a little
further along in one pixel than in the next, which hides that there are only
twelve; on ripples it broke what is thin, a roof's edge or a post, into dark
specks. Water asks at twice as many places instead, and fades out where a line
goes by behind something.

**It asks no more than it must.** A line that is short in the picture, as all
far ones are, asks at fewer places; the walk stops where the line meets
something or leaves the picture; and water looked down at, which mirrors about
a twentieth of the light, does not ask.

**Solid surfaces need not mirror too.** Keeping a frame also gives every solid
item the shader that mirrors it (std.gfx3d.84), and shiny ones walk a line of
their own. `MirrorFrame.solids` false leaves that out for a scene whose only
mirror is its water. Measured with 20,000 items at 1920x1080 on an RTX 3070:
the water's own mirroring costs 0.11 ms, the solid items' another 0.55.
The default stays true: a scene that sets `mirror_frame` without such water
does so for its floors and puddles (std.gfx3d.84), and would lose them.

## Rejected alternatives

- **Following the line through the frame before**, as solid items do. It needs
  the older depths beside this frame's: one more binding and, on Vulkan, a
  copy of the depths in every frame.
- **Drawing the scene a second time, upside down.** Exact, but it costs a
  second frame. Issue 3458 looks at it for mirrors.
- **Mirroring only above a gloss**, as std.gfx3d.84 does. Water is smooth;
  its ripples blur the image, and a second condition would only be a way to
  see nothing.
- **Foam from a picture.** One more binding and a file each game must bring.
- **The wind as it is at each moment in the ripples' speed.** Their phase
  would jump whenever the wind changes. Only how steep they are follows it.
- **Waves that lift the surface.** Vertex work, for a plan of its own.

## Consequences

What lies outside the frame, or behind something in it, is not mirrored and
the sky shows there. A wind that turns turns the ripples about the world's
origin, so far from it they slide while it turns: turn it slowly. The frame
block of the shaders is 14 vectors longer.
