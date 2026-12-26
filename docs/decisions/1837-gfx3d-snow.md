# ADR 1837: falling snow is drawn with the rain

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.129
- Amends: [ADR 1823](1823-gfx3d-rain.md)

## Context

The wind and weather ask (issue 3506) has snow after rain.

## Decision

- **`Scene.snow`, 0 to 1, 0 by default,** apart from how much lies on the
  ground.
- **The rain's path and draw:** a flake is a streak's instance after the
  streaks, with its own fall, drift, wandering and a round shape. No new
  pipeline and no effect bit.
- **Many sizes, out of focus near the eye, none within half a unit,** so that
  one flake never fills the screen.
- **A dense fine veil far off, few large flakes near,** soft spots stretched a
  little along their way.
- **A heavy fall thickens the fog,** so that full strength hides the end of a
  street: flakes alone cannot without costing far more.

## Rejected

- **A pipeline of its own:** the same light, cover and fog written twice.
- **Flakes as particles of the game:** it would pay for each on the processor.
- **Square flakes with soft edges:** they read as squares.
- **Discs with a clear rim:** they read as dots on the lens.
