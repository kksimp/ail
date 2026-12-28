# ADR 1824: items without a finish are drawn without the finishes' code

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Spec rules:** std.gfx3d.117
- **Builds on:** [ADR 1800](1800-gfx3d-finishes.md), [ADR 1819](1819-gfx3d-soft-edges.md)

## Context

The lit shaders of a frame hold the code of the effects its scene uses. One
item with a finish put the code of skin, cloth, hair, fine relief and drops
into the shaders of every draw. A GPU pays for a larger shader even where it
skips the code: a street of a game with finishes on its people took 20.8 ms a
frame on an M2 at 1920 by 1080, and 16.6 ms with no finish.

## Decision

1. **Two sets of pipelines.** The frame's set, for what wears a finish that
   the scene holds (`Scene.finished`), and the same without `EXTRA_FINISH`,
   `EXTRA_STRAND`, `EXTRA_FINE` and `EXTRA_BEADS` for everything else. The
   picture is the same to the bit.
2. **A draw is of one kind.** `Scene.batches` parts items with a finish from
   those without, also when they share a mesh and pictures. The shadow map's
   draws stay whole.
3. **A soft edge parts them too.** Whether a draw has a soft edge is asked of
   its first item, so an item with a `fringe` never shares a draw with one
   that has none. Before, a draw whose first item had none lost the others'.
4. **Made ahead.** `Renderer.prepare` makes both sets. Without it a frame that
   lacks one takes another set that has the effects, as before.

Measured in that game, milliseconds a frame (the card's time, middle frame),
1920 by 1080 on an M2:

| Scene | Two sets | One set | No finishes |
|---|---|---|---|
| Street | 16.5 | 20.8 | 16.6 |
| Feast | 11.4 | 13.2 | 11.0 |

The same on an RTX 3070 at 2560x1440:

| Scene | Two sets | One set | No finishes |
|---|---|---|---|
| Walk | 3.96 | 4.36 | 3.95 |
| Feast, 112 people | 4.57 | 4.67 | 4.26 |
| Handover | 0.96 | 0.99 | 0.99 |

## Rejected alternatives

- **Choose by distance** (`Scene.ask_spared`, PR 3518): a draw does without
  the code when none of its items is close enough to show a finish. It also
  helps a crowd far away, but it asks items every frame, which cost the
  program 0.13 to 0.25 ms, and one close item kept its whole draw on the
  larger shaders. What the two sets leave to win is only the far wearers.
- **A set for each mix of finishes.** The number of pipelines doubles with
  each, and `prepare` would have to make them all.
- **Branches in the shader.** Metal has them; the M2 pays for the size.

## Consequences

- A scene with finishes has up to twice the lit pipelines, and a draw more
  for each mesh that is worn both with a finish and without.
- On Vulkan the cut-outs with a finish have a second color pipeline too, for
  the frames that draw the depth of cut-outs first (std.gfx3d.25). The trial
  left them out, which made hair cards in a crowd dearer.
- A finish still costs its shader far away.
