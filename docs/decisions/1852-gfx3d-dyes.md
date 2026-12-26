# ADR 1852: Cloth is dyed while it is drawn, and from half its size down beforehand

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)

## Context
A game with 7 cuts of clothes and 19 outfits keeps 19 dyed pictures, and a draw
call for each. It wants one cut in many colors, with cut-outs, maps, relief, wetness and a
tint for each item. A shader of its own (ADR 1709) cannot do it: it has no
second picture, no number for each item and no table.

## Decision
`Renderer.add_dyes`, `gfx3d.dyed`, `Texture.dyes` and `Instance.dye_row`
(std.gfx3d.142).

- **The row is on the item, the dyes on its texture.** `texture` stays an
  ordinary picture, so cut-offs, shadows and wetness read it as they did.
- **Exactly a picture with its sizes.** Slot numbers cannot be blended, so the
  shader blends the colors of four of them, at the full size only; every smaller
  size is an ordinary picture made at full size and shrunk. Thin trim fades as it
  does in a dyed picture, and there is no distance at which the look changes.
- **The small pictures are layers of one texture**, so items in different rows
  still draw with one call.
- **The row rides in the record's blue** (`blue + 2 * row`): the record is no
  larger, and an item without dyes writes what it wrote.
- **No effect bit.** Dyed items have pipelines of their own, made for the first
  scene with such an item (`prepare`, or a frame), with the dyes in the place of the emissive map (Vulkan) or at three
  texture slots only that copy of the shader has (Metal). Nobody else pays.
- **Fixed colors far away** (`over`) are laid on the small pictures alone. The
  slot `DYE_FIXED` shows those at every size: a far body whose hand reads one spot
  of the cloth asks for the full size, where `over` is not laid.
- **The dirt lies in the cloth's light**, so a dirty fold stays a fold.

- **An outfit made in play goes to the card alone.** `Texture.dye_row` works it
  out in a task, `Renderer.add_dye_row` writes one layer and one line of colors into
  places kept free (`room`). No frame reads that layer yet, so nothing waits: on software
  Vulkan with 1024 pictures the call takes 0.3 ms, and handing the whole
  texture over again 7 to 9 ms and a wait for the frame under way.
- **The small pictures are made from a table**: every slot in each of the 256
  lights, once a row, and lines shared among the cores. 7 cuts and 19 rows are
  dyed and packed in 0.25 s on four cores, to the same bytes as pixel by pixel.

With 1024 pictures in BC7 (`tools/job3d/dyes.ail`): 7 cuts and 19 rows are
22.7 MB and 19 dyed pictures 25.3 MB. The gain is in draws (a mesh and cut once, not once
an outfit) and in more outfits: 0.33 MB for one in place of 1.33.

## Rejected
- **`over` on the full size too:** a third full picture, for one corner of it.
- **The commonest slot of each block as the slots' smaller sizes:** at half the
  width a trim one or two pixels wide loses 95 % of its pixels.
- **Slots at half the width:** the same loss up close.
- **The far pictures from a quarter of the width:** saves 0.25 MB an outfit, and
  needs a second picture of slots for the size between.
- **A handle for the dyes beside `texture`:** two that must fit each other.
- **Room that grows by itself:** a card's array cannot grow, so the first outfit
  past it would copy the whole texture, a pause nobody asked for. An error says so.
- **An effect bit:** every item of a scene with one dyed coat would pay, and one
  bit is left.
- **Four reads as one gather:** the card rounds the place its own way, and on the
  border between two pixels the weights would then be of other pixels.
