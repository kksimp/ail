# 1864. A quality level is a value that takes away from a scene

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.146 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

A scene in `std.gfx3d` has some twenty settings that cost a frame time, spread over `Scene`, `Light`, `Grass`,
`Clouds`, `Finish` and `Instance`. A game that is to run on a strong and on a weak computer had to know what each one
costs and set them all. `tools/job3d/levels.ail` times them on one village street, each setting taken away in turn.

## Decision

`gfx3d.Level` is a plain struct of numbers and switches. `gfx3d.low()`, `medium()`, `high()` and `ultra()` give one
each, `levels()` all four, and `level_named` finds one by the name a game saved. `Scene.at_level(level)` applies it to
a scene that was built at its best: it takes away or limits, and turns nothing on.

What tells the player something stays the same at every level: rain, snow, wet ground, puddles, marks, fog and the
number of lamps.

| RTX 3070, the card's ms / the program's ms a frame | low | medium | high | ultra |
|---|---|---|---|---|
| 2560x1440 | 2.41 / 0.91 | 5.40 / 1.13 | 7.73 / 1.90 | 8.16 / 3.04 |

The numbers in the levels are not final: no M2 has run them yet, and what low and medium are meant for (an M1, a GTX
1660) is an estimate. They may change without a new decision until both have been timed.

`live_reach` is in the level though `at_level` cannot apply it: how far a live environment looks is an argument of
`refresh_environment`, which the game calls.

## Rejected alternatives

- **Functions that change the scene, with no value.** A game could not save a level, show it as its settings, or
  change one part of it.
- **Levels that turn effects on.** Clouds need a picture and probes must be made; a level that names what is not there
  can only fail or guess.
- **A level chosen by the card's name.** A list grows old, and says nothing about the game or the window's size.
  [ADR 1865](1865-gfx3d-level-for.md) measures the game's own view.
- **Levels that change while playing.** The look jumps and other shaders are needed at once. Late frames are for the
  budget of `std.gfx3d.detail` ([ADR 1815](1815-gfx3d-detail.md)).
- **Weather, marks or lamps left out on low.** The player would see another world.
