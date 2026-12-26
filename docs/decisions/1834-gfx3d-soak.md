# ADR 1834: cloth that drinks the rain

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.126

## Context

`Scene.wetness` puts a film of water on what faces up (std.gfx3d.49). A coat's
shoulders turned into a mirror in rain while its front, its back and trousers
stayed dry. Wet cloth looks the other way round: dark all over, with a broad,
soft highlight.

## Decision

1. **`Finish.soak`, 0 to 1.** Cloth is already told by a finish
   ([ADR 1800](1800-gfx3d-finishes.md)). How wet it is stays with
   `Scene.wetness`, `Instance.rain_take` and `Scene.rain_cover`, so one coat
   is dry indoors and wet outside with nothing more to set.
2. **What drinks is wet on every side,** `up + soak * (1 - up)` in place of
   `up`: water spreads in cloth, and a coat is soaked from the shoulders down.
3. **Darker and never a mirror:** up to half the color goes in place of 0.3,
   the roughness stays at 0.35 or more in place of 0.1, and no standing water
   counts. The sheen of cloth fades, since wet fibres lie flat.
4. **It shows at any distance,** unlike the rest of a finish: a coat that dried
   as it walked away would be seen. So it cannot be code of `EXTRA_FINISH`,
   which far draws may leave out (ADR 1824).
5. **It rides in the item's record,** 2 for each of 255 steps added to the
   color's red (`finish`) and green (`finish_over`), which are never above 1.
   The record does not grow, no frame data and no effect bit is used, and
   the code sits with the rest of the rain (`EXTRA_WET`). In a dry scene
   nothing is added, so dry pictures keep every bit.

## Rejected

- **An effect of its own.** One more set of shaders for each scene with rain,
  to save about ten sums a pixel in scenes that are wet.
- **`soak` in the finishes' block.** All twelve floats of a finish are used,
  and the far shaders do not read the block.
- **More steps in the joints' start,** beside `rain_take`: three bits would
  cut the joints of a frame from 262,144 to 32,768.
- **A field on the item.** One mesh with skin and a coat would then soak both;
  a finish follows the red of the roughness picture.
- **Wetness that rises from the hem or dries from the top.** It needs time for
  each item. A game can move `rain_take`.

## Consequences

- Every wet scene pays for a few more sums a pixel, and every lit item's
  vertices for two more floors.
- A color of an item that drinks is rounded to about 1 / 30,000 while it rains.
