# ADR 1941: pictures of materials made from a description

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.165 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1939](1939-gfx3d-materials.md)

## Context

A game that makes its own pictures paints the color and guesses the heights from light and dark, which is wrong for a dark
burnt brick or pale mortar. Each game also writes the seams, the cores and the files on disk again.

## Decision

`std.gfx3d.pattern` takes a description in metres and colors, as `Bricks`, `Boards`, `Ground` or `Paint`, and makes
color, heights, normals, roughness and metal from one function of the place.

- **One function gives all of a place at once**, so a joint is low, pale and rough in the same pixel.
- **No seam by construction.** Chance repeats with the picture, or belongs to one brick or board, which ends.
- **Each place alone**, so rows run on all cores and the same description gives the same bytes.
- **The pieces are the material's.** The picture uses the `Cells` it hands to the material (std.gfx3d.164), so brick by
  brick variation meets the painted joints.
- **The file on disk is named by the description** and a form number, so nothing has to say when it is out of date.
- **How dark rain makes each is tuned by eye**, not measured on samples. The numbers of a game that matched photographs of
  its own streets gave brick 0.63 of its dry light, asphalt 0.53, a concrete slab 0.40 and painted walls 0.82. Brick and
  asphalt were there already; concrete and paint were set by them (`Ground.darkens`).
- **Four kinds, not a language.** They cover what was asked for. A game with its own pictures gives them to a `Material`.

## Alternatives

- **A graph of noise nodes, as material editors have.** It makes anything, but a wall takes dozens of nodes, and nothing
  ties them to the pieces. It can come later over the same `make`.
- **Made on the GPU.** Faster, but three ways to write and bytes that differ by card. A quarter of a second of four cores for
  1024 by 1024 is a loading cost, and the file saves it from the second start on.
- **Made in the shader at each pixel.** No memory, but the cost is in every frame.
- **Heights from the color.** Wrong, as above.
