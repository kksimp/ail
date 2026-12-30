# ADR 1881: on Metal a field of grass is a few draws, not one a square

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.95 (no change: the picture is the same)
- Amends: [ADR 1807](1807-gfx3d-grass.md)

## Context

Each square of grass was a draw of its own, with its numbers handed over
before it: about 170 draws in The Living Chronicle's village and 210 in
`tools/job3d/grass.ail`. In the village handing a picture over took 1.18 ms
without grass and 1.98 with it. An instance a blade is out: on Apple's chips
tiny instances cost ten times as much (ADR 1807).

## Decision

An instance is up to 256 blades of one square. Eight bytes tell the shader
which: the square, the first blade, the step to the next and how many there
are. Squares of a field that follow each other with the same number of points
are one draw of instances, or one for each 512 of them, since they go with the
commands, which take 4,096 bytes. The squares keep their order, so the picture
is the same to the bit. `grass.ail`'s field comes to about 25 draws. On an M2
recording its picture takes 0.30 ms with shadows, 0.55 before.

## Consequences

- The last instance of a square has blades to spare, 4% of all at 256; they
  end at the shader's first test.
- The list of triangles is that of 256 blades, for each number of points,
  made once. It was as long as the largest square's.
- A draw ends where the points of a blade change, which is often only at the
  squares nearest to the camera.

## Rejected alternatives

- **All blades of nine points first, then those of five, then of three**: 7
  draws and 0.05 ms less, but of two equally far blades the first drawn is
  seen, so one pixel in two million changed, by up to 5 of 255.
- **Instances of 128 or 512 blades**: 1.8% and 8% to spare, for twice or half
  the instances.
- **One draw of all blades, each looking for its square**: a search of
  about eight steps for each of three million points.
- **Indirect commands written once and kept**: the squares in view change with
  every turn of the camera.
- **The same on Vulkan**: a draw there costs far less to record, and nothing
  showed it as a cost.
