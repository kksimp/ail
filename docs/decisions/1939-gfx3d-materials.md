# ADR 1939: a material is one thing, and its rule is written once

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.163 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1777](1777-gfx3d-materials.md), [ADR 1709](1709-gfx3d-shader-functions.md)

## Context

An item names its pictures, roughness, metal, relief and finish one by one, so nothing says that they belong together,
and every new surface effect is written three times: in AIL for the CPU, in Metal's language and as SPIR-V. The Living
Chronicle asked for brick, asphalt or painted metal as one thing that differs from place to place, gets wet and ages.

## Decision

`material.Material` holds what belongs together. `Renderer.add_material` keeps its numbers in a table of the renderer's,
and `item` and `dress` put it on items, which keep only their color, `seed` and `age`.

- **One rule.** What a material makes of a pixel is the AIL function `material.settle`. The CPU calls it. The compiler
  turns it into the list of operations that shaders of ADR 1709 already use (`gfx3d.gpu_code`), and both GPU renderers
  write their shader code from that list, so a change to the rule is one edit and the three pictures agree.
- **The color is `picture * mul + add`.** The rule needs no texel, so it can run before or after the pictures are read.
- **No cost without one.** The code is an effect of its own (`EXTRA_MADE`), in the shaders of the items that wear a finish
  or a material (std.gfx3d.117). A frame without materials has the shaders it had. The record of an item does not grow:
  the material's number, seed and age take the place of the metal and the finishes, which the table has, and the item's
  height that of what its finishes drink.
- **A material of numbers alone stays a plain item**, with the old shaders.
- **Dressing writes the item's fields**, so a scene is still a plain value and a frame looks nothing up.

## Alternatives

- **Only a material handle on the item.** Every frame would look up each item's pictures, and each place that reads an
  item's fields would have two sources for them.
- **Three hand-written rules.** That is how the finishes are done. Each later piece (clear layer, drying) would again be
  three edits that can drift apart.
- **A game's own shader (ADR 1709) for each material.** It gives a color only, and each has pipelines of its own, so a
  street of forty materials would compile forty of them and change pipeline between them.
- **The numbers in each item's record.** 36 numbers more for every item of every frame.
