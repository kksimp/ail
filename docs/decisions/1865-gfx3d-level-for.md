# 1865. A game's level is chosen by drawing its own view

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.147 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

[ADR 1864](1864-gfx3d-quality-levels.md) gives a game four levels. On its first start something must pick one. What a
level costs depends on the card, the window's size and the game: the same card may draw one game at `ultra` and another
at `medium`.

## Decision

`renderer.level_for(scenes, w, h, ms)` draws the game's own view at each level, the best first, and returns the first
whose frames come in time. It runs behind the loading screen, once: the game saves the level with `renderer.card()` and
the window's size and measures again when one of them changes.

- **In time is nine frames in ten under 0.7 of `ms`.** A frame now and then is late for reasons outside the program. The
  0.3 left is for busier views, the game's own work and laptops that slow down when warm.
- **The first 0.2 s do not count.** An idle card runs at a low clock: the RTX 3070 at about a quarter.
- **It stops at the fourth late frame**, so a level far too heavy costs a few frames, not thirty.
- **The last level is not measured**: there is nothing below it to choose.

## Rejected alternatives

- **A list of cards.** It is out of date with the next card, and knows neither the game nor the window.
- **A fixed test scene.** It is quicker to write once, but a game with much grass and one with many lamps differ most in
  what the levels take away.
- **`level_for` making the scenes from one scene.** Clouds, probes and surroundings are the game's to set up, and the
  scenes are needed for `prepare_all` before it in any case.
- **Measuring during the first minute of play.** A level changes shaders and the look, in view of the player.
- **`ms` with the 0.3 taken off by the game.** Every game would forget it.
