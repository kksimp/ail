# ADR 1788: the cells of many lamps are automatic from 4 lamps

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.87
- Amends: [ADR 1785](1785-gfx3d-many-lamps.md)

## Context

[ADR 1785](1785-gfx3d-many-lamps.md) put lamps into cells only for a scene
that set `Light.many_lamps` and had more than 8 lamps, guessing that with
few lamps the look-up costs more than it saves. Measured on the RTX 3070 in
the large world (20,576 items, 1920 by 1080), milliseconds of the card a
frame, each lamp looked at against cells:

| Lamps | Each | Cells |
|---|---|---|
| 4 | 2.47 | 2.30 |
| 8 | 2.68 | 2.30 |
| 16 | 3.13 | 2.30 |
| 32, a quarter of them moving every frame | 3.78 | 2.32 |

The pictures were the same number for number. Sorting again for lamps that
move cost the processor 0.45 ms a frame at 32 lamps and 1.0 ms at 256,
most of it writing the block to the card one float at a time.

## Decision

- **Cells whenever a scene has `MANY_FROM` (4) lamps or more,** with the
  field or without. The picture is the same and the frame is faster, so
  there is nothing for a game to choose.
- **`Light.many_lamps` only raises the count** from 32 to 256. That changes
  the picture of a scene with more than 32 lamps, so it stays a choice.
- **The block goes to the card in copies, not float by float:** Vulkan
  copies the cells with the lamps and then the lists as far as they go,
  Metal the whole block in one push. `many_block` keeps the cells each lamp
  touches from its count for its lists.
- **`many_block(lamps, most)`** takes how many lamps count, since the
  renderers' list of lamps is not cut to it.

## Rejected alternatives

- **Writing only the cells that changed:** each cell's list follows the one
  before, so a lamp that crosses a cell's edge moves every later list; the
  cells would need lists with room to spare, more to read for every pixel.
  A copy of the whole block is about 0.05 ms.
- **Cells from 2 or 3 lamps:** not measured; the gain at 4 is already
  small (0.17 ms).
- **Keeping the field as the switch:** a game would have to know to set it
  to get the faster frame.
- **Different counts for Vulkan and Metal:** one rule for the three
  renderers keeps their shaders alike; to be looked at again if Metal's
  numbers put the gain elsewhere.

## Consequences

A scene with 4 to 32 lamps is drawn by the shaders with `EXTRA_MANY`. A lamp
that changes makes the block again: about 0.1 ms a frame.
