# ADR 1827: the shine of strands, for hair

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.119

## Context

Hair is drawn as sheets with a picture of strands (std.gfx3d.25), with a soft
edge close by ([ADR 1819](1819-gfx3d-soft-edges.md)). Lit as a rough material
it looks like cloth, and with a round highlight like plastic. A lock of real
hair shines in a band across its strands, because each strand is a thin
cylinder. Issue 3210 asks for that band close by, at no cost far away.

## Decision

1. **Two bands, by Scheuermann's form.** A strand shines most where the
   direction halfway between light and eye is square to it (Kajiya and Kay,
   1989). Scheuermann (2004) splits that in two: a narrow white band tipped
   towards the ends and a wide one in the hair's own color tipped towards
   the roots. Both are written from the papers; no code is ported.
2. **Asked for by a finish.** `Finish.strand` is how strong it is and
   `Finish.strand_rough` how wide. They take the last two spare floats of a
   finish; the item's record is as it was. `finish_share` fades it with the
   distance as it does skin and cloth ([ADR 1800](1800-gfx3d-finishes.md)).
3. **The strands' direction comes from the picture's place.** It is the way
   `v` grows, which each pixel already works out for normal maps, so a mesh
   needs nothing new. Sheets of hair have their roots at the picture's top.
4. **The normal is used too.** The band's sine is worked out from the
   strand and the normal together with the two tips, each made of length 1,
   so a tip moves the band and does not weaken it.
5. **The green of the roughness picture moves the bands**, 0.5 not at all.
   Without it the bands are one clean line round a head.
6. **An effect of its own.** The code is in the shaders only when a finish has
   a `strand` (`EXTRA_STRAND`), and draws with nothing close spare it with the
   rest of the finishes ([ADR 1824](1824-gfx3d-spared-effects.md)). Skin and
   cloth alone pay nothing for it.

The shares 0.35 and 1.4, the tips 0.1 and -0.18 and the widths were chosen on
a game's head of hair of crossing sheets, lit from the front, the side,
behind and by a lamp.

## Rejected alternatives

- **A full model of a hair fibre** (Marschner and others, 2003), with light
  that goes through the strand and comes out behind. Three lobes and tables
  or many more powers for each light. The light from behind is the one part
  that may be added later.
- **A stretched highlight on the material** (a distribution with two
  roughnesses). It is made for brushed metal: the band stays centred on the
  mirror direction and has no second color.
- **A field that says whether strands run along `u` or `v`.** Nobody needs
  `u` yet, and a picture can be turned.
- **The hair's color for both bands.** Dark hair then has no visible shine
  at all.
- **Always there under the finishes' bit.** Every scene with skin would pay
  for a larger shader.

## Consequences

- A sheet whose picture is turned shines the wrong way, and one whose picture
  has no size at a place does not shine there.
- Each light costs two more powers a pixel, only where a finish has a
  `strand` and is close.
- Moving the camera a part of a pixel at a time makes hair no more restless
  than it is without the shine, at 1.5 and at 3.7 metres.
- Sheets do not dim each other's shine beyond the light's shadow map.
