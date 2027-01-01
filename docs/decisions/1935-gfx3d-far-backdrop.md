# ADR 1935: far land kept as a picture

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.161 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1845](1845-gfx3d-live-environment.md)

## Context

Hills and woods beyond a few hundred units hardly change between frames, yet are drawn in each one
(kksimp/ail#3515, part 2).

## Decision

`Renderer.refresh_backdrop` draws one side of a live environment from a scene that holds only the far things, and
`Scene.environment` with `Scene.sky` shows it behind the frame.

- **The far things are a scene of the game's own**, not a mark on `Instance`: no record grows, and the game knows
  what is far.
- **The game says when.** A side is shown whole as soon as it is drawn, with no fade, and nothing is drawn unless
  called. The renderer cannot know how far an eye may move before the land shifts visibly.
- **The sky shows a graded live picture at its full light** (before it was dark, as std.gfx3d.136 said).

- **An effect bit** (`EXTRA_BRIGHT_SKY`, 2^35): the code that lifts a graded picture is only in the shaders of a
  scene whose sky shows one.

## Alternatives

- **`Instance.far`, sorted into the cube by the renderer.** One list for the game, but every frame looks through the
  far items, and the renderer would need a rule for when to redraw.
- **A fade between pictures.** Doubles the memory and shows two lands at once; a side that is redrawn after a small
  step differs by little.
