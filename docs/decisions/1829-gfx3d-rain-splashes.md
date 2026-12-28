# ADR 1829: splashes are placed by the rain's cover

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.121
- Amends: [ADR 1823](1823-gfx3d-rain.md)

## Context

Rain (ADR 1823) fell without landing. A game drew up to 200 splashes of its
own and could not tell where the ground was.

## Decision

- **`Scene.splashes`, 0 to 1, 0 by default.** A game that draws its own keeps
  them.
- **The height comes from the rain's square of the shadow map,** which holds
  the highest caster at every place, so splashes land on ground, roofs and
  tables with no list from the game. Without `rain_cover` there are none.
- **Only on flat ground** (the neighbouring texels within 7 cm), so that no
  ring hangs on a leaf card or past a roof's edge. The map does not say which
  item is a cut-out; a level leaf card wider than three texels still gets one.
- **A flat ring of 9 cm for 0.18 s,** 800 at full strength within 10 units:
  farther off they are under a few pixels.
- **No two alike:** size, strength and outline (whole, open, broken) by hash,
  and three drops thrown up by a hit close by. Clean equal circles read as
  stickers.
- Made in the vertex shader like the streaks, one more draw.

## Rejected

- **A ground height given by the game:** it would miss roofs and steps.
- **A crown mesh that stands up:** a second shape for something a few pixels
  high; the drops give the upward motion.
