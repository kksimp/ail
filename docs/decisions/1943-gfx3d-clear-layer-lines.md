# ADR 1943: a material has a clear layer and brushed lines

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.167, std.gfx3d.168 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1939](1939-gfx3d-materials.md), [ADR 1777](1777-gfx3d-materials.md)

## Context

Lacquered wood has two highlights, a broad one of the wood and a small one of the lacquer. Brushed steel has one, drawn
out across its lines. The one round highlight of std.gfx3d.81 gives neither, and a program cannot add them from outside.

## Decision

- **Three numbers of `Material`:** `clear`, `clear_rough` and `brush`. Nothing new on an item: what wears them is in a
  material, so a scene without materials runs the same shader as before.
- **One rule for each part, in AIL:** `material.glint` for a light, `cover` for the share the layer mirrors, `bent` for
  the normal a brushed surface mirrors its surroundings by. The GPUs run the same functions (`gfx3d.gpu_code`,
  ADR 1939). With `clear` and `brush` 0, `glint` is `gfx3d.material_light`.
- **The layer mirrors 0.04 head on**, more at the edge, by the mesh's normal without the picture's bumps, and what it
  mirrors is taken from everything under it. So it never gives more light than it gets.
- **`brush` has a sign.** Above 0 the lines run along the picture's u, below 0 along its v. One number says how much and
  which way, and no second picture is needed.
- **Worked out only where there is one.** A pixel whose layer and lines are 0 takes one branch.
- **Snow covers both**, grime and damp take the lines away, and wear takes the layer off.

## Limits

- The layer mirrors the surroundings, the sky, lamps and the sun. It does not take part in screen reflections
  (std.gfx3d.84), which stay the base's.
- The lines follow the picture's u on each triangle. On a ball of few triangles they turn a little from one to the next,
  which shows under a sharp highlight; flat sheets, boxes and cylinders have none of it.

## Alternatives

- **A second item just over the first.** Twice the draws, and it cannot take light from what is under it.
- **A picture of directions**, as some engines have. One more texture for every material, and wood and steel run one way.
- **Tangents in the vertices.** They would cure the second limit, and cost every mesh 8 to 16 bytes a vertex.
- **Several samples of the surroundings along the lines.** Closer to the truth, at 8 or more reads a pixel. Turning the
  normal is one.
