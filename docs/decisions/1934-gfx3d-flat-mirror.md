# ADR 1934: flat live mirrors

- Status: Accepted
- Date: 2027-01-01
- Decided by: AI (delegated, ADR 0076)
- Topic: graphics
- Spec: std.gfx3d.160 ([std-gfx3d.md](../spec/std-gfx3d.md))
- Extends: [ADR 1845](1845-gfx3d-live-environment.md)

## Context

A shop window faced head on mirrors what is behind the eye, which neither the mirrored frame (std.gfx3d.84) nor one
live environment seen from one point (std.gfx3d.136) shows at its place (kksimp/ail#3458).

## Decision

`Scene.mirror` names a pane, and `Renderer.refresh_mirror`, one call a frame, draws its picture.

- **One camera, not a cube.** It stands as far behind the pane as the eye is before it, looks straight out, and its
  frustum is just the pane with the near plane on the glass. A surface at a place on the pane then takes the texel at
  that place: exact, every pixel of the picture used, no matrix in a shader, and nothing behind the glass drawn.
- **Found by place, not by item.** A pixel on the pane and facing its way takes the picture where it would take the
  surroundings, so `Instance` has no new field, its record does not grow, and the material's own share of mirrored
  light applies: glass mirrors more at a flat angle.
- **Drawn as a side of a live environment is:** the same command buffer, shadow map and effects, light past white kept
  (`LIVE_RANGE`), graded once by the frame that shows it.
- **An effect bit** (`EXTRA_PANE`): a scene without a mirror has shaders without the code.
- **One mirror** for now.

## Alternatives

- **A live cube seen from the mirrored eye.** No new shader code for the lookup, but it holds the surroundings of every
  shiny thing, so a second set of surroundings would have to be bound for the pane's items alone, and a side 512 pixels
  wide covers 90 degrees, of which a window is a part.
- **The picture as an emissive map of the pane.** An emissive map has no range past white, so lamps in a window would
  be as dim as a white wall.
- **A list of mirrors.** Each adds a picture to every shader's set. Not until a game shows it needs two at once.
