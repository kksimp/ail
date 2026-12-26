# ADR 1806: light probes that walls stop

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.94

## Context

A room with a window was dark wherever the sun did not reach: the only light
there was the flat ambient value, the same on every face, or black where a game
turned it down (issue #3463, #3297). Kaleb asked for real 3D equal on all
platforms; a user game must run it at 60 frames a second on an RTX 3070 and at
30 on an M1.

## Decision

A game places boxes of evenly spaced probes (`std.gfx3d.probes`, at most 4).
Each holds the light that reaches it from six sides and, for 64 directions, the
mean and mean square of how far it sees. The CPU traces them against the still,
solid items with its own rays, so the same probes work on every machine and in
the software renderer. A surface reads the eight probes around it, weighted by
how near each is, whether the surface faces it and whether something stands
between (the visibility test of the DDGI paper). The graphics cards read the
same floats in one buffer with the same sums. Probes are off unless a scene
names them.

- A cell whose eight probes are traced and see one another is *clean*: the eight
  are blended by nearness alone, which a card's sampler does from a 3D texture
  of 16-bit floats in three reads. The other cells weigh each probe by facing
  and by what stands between, and do not read a probe behind the surface. The
  two ways differ by at most 3 of 255 in the test room.
  A flat wall, floor or ceiling along the grid, with the probes on its far side
  well behind it and the four in front seeing one another, is sampled the same
  way from those four.
- `probes.inside(lo, hi, spacing)` lays the grid inside a room, which leaves
  most cells clean (91 pixels in 100 of the test room, against 40 with the outer
  probes past its walls).

## Cost

`tools/job3d/bounce.ail`, added time between frames drawn as a window's, test
room with about 500 probes, 2026-12-26:

| | 1080p | 1440p |
|---|---|---|
| Apple M2, grid inside the room | 0.86 ms | 1.50 ms |
| Apple M2, grid through the walls | 1.63 ms | 2.87 ms |
| RTX 3070 (card time), either grid | 0.2 to 0.4 ms | 0.4 to 0.7 ms |

So a game should lay the grid inside its rooms where it can. Scenes without
probes run none of the code.

- A probe traced only a few times is mixed with the ambient light it takes the
  place of, so a loading level shows no patches. `ready()` is the share shown.
- Each pass turns the rays and is averaged with the newer half of those before;
  what comes by way of other probes is taken from the newest pass alone, or a
  room would take very long to reach its light.
- A probe traced 32 times rests until something near it changes (`changed`),
  and `order` puts those the camera sees first.
- Probes can be saved as bytes and loaded.

## Rejected alternatives

- Ray tracing per pixel on the card: needs hardware not every target has.
- Light baked into textures: moving sun, lamps and doors would not change it.
- Screen-space bounce alone: light from off screen is missing (it is added on
  top of probes as the near bounce, ADR 1805).
- Keeping the sky's and the sun's shares apart, to recolour without new rays: a
  moving sun needs the same rays cast again anyway.
