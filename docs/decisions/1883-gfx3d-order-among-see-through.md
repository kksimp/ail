# ADR 1883: particles and soft hair edges among see-through things

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.152 (amends std.gfx3d.11, .34, .40, .78 and .113)

## Context

Particles ([ADR 1692](1692-std-gfx3d.md)) and the soft edges of cut-outs
([ADR 1819](1819-gfx3d-soft-edges.md)) were drawn after every see-through item,
wherever they stood. Smoke behind a window lay over the glass at full strength,
and so did the ends of the hair of someone behind it (issue 3210, point 6).
Every frame also laid the particles out in new lists and sorted them through a
closure (point 7).

## Decision

1. **By distance, among the see-through items.** A particle, by its `at`, and a
   soft edge, by its item's `at`, are drawn before the first see-through item
   nearer than they are. Distance is the camera's depth, which `draw_order`
   already sorts by, so there is one idea of near and far.
2. **At one distance they come after the item.** Glasses and a veil share the
   place of the head that wears them; its hair then stays as it was.
3. **A group of particles is cut, never sorted against items one by one.** A
   group is in order already, farthest first, so what goes between two items is
   a stretch of its records, found by halving. No record is written twice.
4. **When many particles are inside or across one pane** the pane counts as
   standing at its `at`: the group is cut once there, the farther part is drawn
   before the pane and the nearer part after it. A particle that touches the
   pane is wholly on one side of it, by its center. That is one draw more for
   the group, however many particles there are.
5. **At most 16 places a frame** (`CUTS_MOST`), each at most one draw a group.
   The 16 nearest the eye are kept and all farther particles are drawn in the
   farthest of them, over see-through items that may be before them: an error
   the smaller the farther it is. So the changes of pipeline are bounded: with
   `g` groups at most `16 * g` draws of particles, each with one change to the
   particles' pipeline and one back.
6. **Only where something is drawn between them, see-through items of one mesh
   stop sharing a draw** (`Scene.batches(apart:)`).
7. **A picture with neither see-through items nor soft edges stays the same to
   the bit and costs nothing more**: its particles are one stretch at the end,
   as many draws as groups, as before. A frame with no particles and no soft
   edges has no places, and its draws are planned as before. Nothing in a shader
   changes and no effect bit is used.
8. **Rain and falling snow stay after the items.** They fill the whole view and
   have no place. Particles nearer than every see-through item and soft edge
   are drawn after them, as before.
9. **The particles' records stay in lists of the renderer** (`Swarm`), filled
   in place each frame, and are sorted by one whole number each: 39 bits of
   depth above 24 of place. The order of equals is the list's.

On one core of a cloud machine laying out and sorting takes 0.044 ms for 500
particles (0.070 before), 0.15 for 2,000 (0.29), 0.34 for 5,000 (0.80) and 1.9
for 20,000 (4.6). Finding the places takes 2 microseconds with 10 panes and
4,000 particles, 46 with 2,000 panes.

Two faults of veiled items with `alpha` 1 came out and are mended with it: on
Vulkan the sky was painted over one with nothing solid behind it, and a veiled
item whose mesh has a `solid` box hid what was behind it.

## Rejected alternatives

- **Each group as a whole, by its middle.** One draw a group, but smoke that
  drifts through a window would jump from one side to the other at once.
- **Every particle an item of the see-through order.** Right for each, at a
  draw and a pipeline change for nearly every particle.
- **Sorting per pixel** (lists of layers, or weights by depth). Right also for
  panes that cross, but it needs more pictures to draw into and to read, and the
  M2 is the machine to plan for.
- **No limit on places.** A greenhouse of 200 panes with smoke in it would cost
  400 changes of pipeline for differences far away.
- **The farthest places kept, the rest merged near the eye.** The error would be
  where it is seen best.
- **Rain and snow in layers between items.** Two to four full-screen draws in
  place of one, for a difference seen only through a pane close by.

## Consequences

- A long pane or a lake counts as standing at its `at`: smoke before its near
  end can still be drawn as if behind it. A game says the order itself with
  `Instance.order` ([ADR 1886](1886-gfx3d-order-set-by-the-game.md)).
- Each item with a soft edge close enough to show is a draw of its own, where
  items of one mesh shared one before: their order would else be the mesh's.
- Pictures with see-through things and particles, or see-through things and
  soft hair, are drawn differently from before: that is the point.
- `Timings.draws` counts each stretch of particles as a draw.
