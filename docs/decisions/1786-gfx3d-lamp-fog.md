# ADR 1786: halos of lamps with shadows or a cone are marched in pieces of equal angle

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.88

## Context

`PointLight.halo` makes the air around a lamp glow by a formula that is
exact and free of grain, and that knows no walls: a lamp behind a corner
lights the air in front of the corner. A game asked for fog that lamps
light with shadows in it, and for cone lamps to glow as cones (issue 3418).

## Decision

The halo of a lamp that casts shadows, or that is a cone, is marched along
the sight line; all other halos keep the formula.

- **In the halos' own pass**, at a quarter of the size, spread and joined
  back as before. One more shader for it on each GPU, made for the first
  scene that needs it; a scene without such a lamp uses the shader it had.
- **Pieces of equal angle around the lamp, not of equal length.** The glow
  falls with the square of the distance to the lamp, so equal lengths put
  most places where there is little light. Equal angles of
  `atan(t / hh)` put them where the air is bright, and the glow's main part
  is the same for each piece.
- **Each piece carries its exact share.** The formula's sum over a piece is
  known in closed form; the piece is that sum times what one place in it
  sees of the lamp. With nothing in the way the pieces add up to the
  formula, so a lamp does not change brightness as it gains or loses its
  shadow, and no step count shows.
- **One texel of the lamp's square a piece**, not nine: the dithered start
  (`shaft_start`) and the spread of the small picture soften it.
- **8 pieces.** Four lamps cast at most; with the small picture that is two
  looks into the map for each pixel of the frame.
- **No new field.** `halo` with `lamp_shadows`, or with `towards`, says it.

## Rejected alternatives

- **Steps of equal length with the glow sampled at each (the issue's
  plan, as one engine does):** needs more steps for the same grain near
  the lamp, and its sum differs from the formula, so a lamp would jump in
  brightness when it starts to cast.
- **Marching every halo:** the formula is exact and cheaper where nothing
  can be in the way.
- **A box of fog marched for all lamps at each step (another engine's
  way):** fuller, and many times the cost.
- **Nine texels a piece:** nine times the looks for an edge the spread
  already softens.
- **A forward glare for lamps:** not asked for; left out.

## Consequences

- A cone lamp with a halo now glows as a cone on every renderer (ADR 1783
  left it round).
- The marched shader has the code for all 32 lamps unrolled; lamps that are
  not marched skip it behind a branch.
- The formulas are textbook ones; no code was ported.
