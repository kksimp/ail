# ADR 1813: cloth, a sheen added to the material

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.102

## Context

Wool, velvet and felt lit as a rough material look like dry clay: a rough
highlight is strongest head on, and fibres do the opposite, catching light
along the rim. Issue 3298 asks for cloth as the second finish
([ADR 1800](1800-gfx3d-finishes.md)), after skin
([ADR 1804](1804-gfx3d-skin.md)), with a far form that costs what the plain
material does.

## Decision

1. **A lobe on top.** `Finish.sheen` is the color of one more highlight,
   added to the material's light for the sun and every lamp: the sheen
   distribution of Estevez and Kulla (2017) with the visibility of Neubelt
   and Pettineo (2013). `Finish.sheen_rough` sets its width. The base stays
   the material the item already is, so the far form is reached by letting
   the sheen go to 0, a pixel at a time, with no second way of lighting to
   blend.
2. **No line at the edge of the light, and no light from nowhere.** The
   lobe is strongest where light grazes the surface, so by itself it rises
   steeply from the edge of the light and draws a line there; it is
   multiplied by `min(4 * nl, 1)` and starts flat. The surface's own color
   keeps `1 - sheen * sheen_loss` of the sun's and the lamps' light (not of
   the sky's, from which no sheen comes, or cloth in shade had dark rims), where `sheen_loss` is the
   lobe's total over every direction of light for the angle of view, worked
   out by summing over the hemisphere and fitted with one power (within
   0.07). Cloth is then no brighter overall than the material under it.
3. **Written from the papers.** The two formulas are a line each and are
   written from their papers; no code is ported and no notice is owed.
4. **Close only, shadowed, masked.** The sheen is multiplied by the
   finish's share of the place and `finish_share`, and by the light's
   shadow share.
5. **Four more floats a finish.** A finish has 12 floats in the frame's
   block (the sheen's color and `sheen_nap`); the three spare ones wait for
   hair. The effect is the finishes' bit, 131072.

## Rejected alternatives

- **Replace the material's highlight** (a cloth model of its own, as
  Filament has). Two ways of lighting would meet where close turns to far
  and where cloth meets skin in one mesh, and each needs a mix of two
  results; adding a lobe needs none.
- **A table of the lobe's total by angle and roughness** (as the glTF
  sheen extension's renderers keep). One more picture and one more read a
  pixel; the fit costs one `pow`.
- **Nothing taken from the material.** Cheaper by that `pow`, but pale
  cloth under strong light came out brighter than the light on it.
- **Sheen from a mirrored environment.** The light around the place stands
  for it (see the amendment).
- **Cloth's own scatter colour** (light inside the fibres). `scatter`
  from skin already wraps light for a finish that sets both.

## Consequences

- One `pow` for each light on a pixel with sheen, and one more a pixel. Metal branches round it
  for pixels without; the SPIR-V shader does it for every material pixel of
  a scene with finishes.
- The frame's block grows by 128 bytes over skin's in both graphics
  renderers.

## Amendment, 2027-01-01: the light around the place (kksimp/ail#3662)

Cloth in shade looked flat in a game: a finish's `sheen` did nothing without
the sun or a lamp. The surface now also gains the light around the place (the
two-color sky's or the probes') times the sheen times `sheen_loss`, which the
shader has already. The surface's own color keeps all of that light, so
shaded cloth gets no dark rim.
