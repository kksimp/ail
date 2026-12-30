# ADR 1886: a game sets when a see-through item is drawn

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.154 (amends std.gfx3d.11 and std.gfx3d.152)

## Context

See-through items are drawn from the farthest `at` to the nearest
([ADR 1692](1692-std-gfx3d.md)), and particles and soft edges between them
([ADR 1883](1883-gfx3d-order-among-see-through.md)). One point says little about
a lake or a long pane: with the middle of the lake near the eye, a window or
smoke at its far end counted as behind the water and was painted over. A game
could only move `at`, and with it the item (issue 3210, point 6).

## Decision

1. **`Instance.order`, a whole number, 0 by default.** The lowest is drawn
   first; items of one number go by distance as before. A lake is -1.
2. **Particles count as 0**, and are not given a number of their own: what is
   under everything (water) and over everything (a glow) are the two cases, and
   both are said by the other item.
3. **A soft edge takes its item's number**, the one thing the number does for a
   solid item. Items laid on others keep their place right after the solid ones.
4. **Depth still decides what is hidden.** The number changes only which
   see-through layer lies over which.
5. **With every number 0 the picture is the same to the bit**; the cost is one
   look at each see-through item.

## Rejected alternatives

- **A number on `Veil`.** A scene has six veils, and items with a plain `alpha`
  have none.
- **Distance to the nearest point of the item's box.** Right for the lake, but
  wrong for a dome of glass around the eye or a long pane beside it, and every
  picture with see-through items would change.
- **A list of numbers in the scene, the order spelled out.** The game would then
  sort by distance itself for all the items it has no wish about.
- **Cutting large items into pieces at load.** Each piece is sorted well, but it
  costs draws, and the game must do it to its own meshes.

## Consequences

- Numbers are for the few items whose `at` says too little. A number on many
  items takes them out of the order by distance.
- `Instance` is one word larger.
