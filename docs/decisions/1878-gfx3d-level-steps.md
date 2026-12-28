# 1878. A smaller picture of a better level is tried before a lower level

- **Status:** Accepted
- **Date:** 2026-12-28
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** graphics
- **Spec rules:** std.gfx3d.150 ([std-gfx3d.md](../spec/std-gfx3d.md))

## Context

`level_for` ([ADR 1865](1865-gfx3d-level-for.md)) chose among four levels. The first run on an M2 (1920x1080, the
village street of `tools/job3d/levels.ail`, before the two shader sets of ADR 1824) showed the gap between them:

| | low | medium | high | ultra |
|---|---|---|---|---|
| ms a frame in a window | 5.5 | 16.2 | 25.3 | 25.9 |

At 60 frames a second a level may take 11.7 ms, so the M2 got `low` and used half of what it has. At 30, with 23.3 ms,
it missed `high` by 2 ms and got `medium`. The same run drew `ultra` in 19.8 ms at 1/1.25 of the size each way and in
16.4 ms at 1/1.5.

## Decision

`gfx3d.level_steps()` gives what a game should try, the best first: `ultra`, `high`, `high` drawn 1.25 times smaller,
`medium`, `medium` at 1.25 and at 1.5, and `low`. A step is a `Level` with another `drawn`, so nothing else is new:
the scenes for `level_for` and `prepare_all` are made from the steps as they were from `levels()`. The game saves the
name and `drawn`.

A step too slow is dropped at its fourth late frame, so the longer list costs a slow card little.

## Measured

2026-12-28, the same street, with the two shader sets. An M2 at 1920x1080, ms a frame in a window: `low` 5.2, `medium`
at 1.5 9.6, at 1.25 11.8, whole 15.0, `high` at 1.25 17.8, whole 23.0, `ultra` 23.6. At 60 frames a second it now gets
`medium` at 1.5 where it got `low`, and misses `medium` at 1.25 by 0.1 ms; at 30 it gets `high` whole. `level_for` took
1.4 s. An RTX 3070 at 2560x1440 gets `ultra` for both.

## Rejected alternatives

- **`level_for` turning the size by itself.** Its answer would be two values, and the scenes `prepare_all` was given
  would not be those it draws.
- **Leaving it to the late-frame budget** ([ADR 1867](1867-gfx3d-size-in-the-budget.md)). The budget can only make the
  chosen level smaller. It never moves to a better level.
- **More levels with names of their own.** The four names are the player's menu. How sharp the picture is belongs in a
  second line there.
- **`medium` drawn smaller for everyone.** A GTX 1660 should manage it at full size by the estimate in ADR 1864.
- **`high` at 1.5 before `medium`.** The two cost about the same on the M2, and at 1920x1080 it is a picture of 1280x720,
  where thin things are lost that `medium` shows.
