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
   needs nothing new to shine. Sheets of hair have their roots at the
   picture's top.
4. **A mesh may say it for each vertex.** A direction from the picture's place
   is the same over a whole triangle. On a game's hair it jumped by 4 degrees
   at half of the edges inside a lock and by 9 at a tenth, about as much as
   the white band is wide, and the shine broke into hard patches.
   `Mesh.combed()` works out a smooth direction for each vertex. It is kept
   where the colors of the vertices are, 16 added to tell it from a color, so
   the mesh's buffer, the vertex layout and what goes from the vertex to the
   pixel shader stay as they are. Every vertex pays one comparison for it.
5. **The normal is used too.** The band's sine is worked out from the
   strand and the normal together with the two tips, each made of length 1,
   so a tip moves the band and does not weaken it.
6. **The green of the roughness picture moves the bands**, 0.5 not at all.
   Without it the bands are one clean line round a head.
   **Its alpha says how strong the shine is**, so that strands can differ, and
   short hairs at the brow stay dull, without a change of roughness. A picture
   with no alpha shines everywhere.
7. **Fair hair keeps less of the band in its own color** (`strand_kept`). The
   band is light on the hair, and hair of a light color already gives most of
   its light back: at a strength that suits dark hair whole sides of a fair
   head turned a flat pale yellow. The factor `(1 - c^2)^2` leaves dark hair
   as it was (0.96 at 0.14).
8. **An effect of its own.** The code is in the shaders only when a finish has
   a `strand` (`EXTRA_STRAND`). Skin and cloth alone pay nothing for it.

The shares 0.2 and 2, the tips 0.1 and -0.18 and the widths were chosen on
a game's head of hair of crossing sheets, lit from the front, the side,
behind and by a lamp. With 0.35 and 1.4 dark hair shone grey.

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
- **The blue of the roughness picture for the strength.** It is the metal's
  share (std.gfx3d.81), and most pictures hold 0 there, so their hair would
  not shine and nothing would say why.
- **Taking what the shine gives from the diffuse light**, as cloth does. Not
  tried: the own band is more than the light it would be taken from.
- **Always there under the finishes' bit.** Every scene with skin would pay
  for a larger shader.

- **`combed` for every mesh as it is added.** The renderer does not know then
  whether an item will shine, and a large world would pay for it at loading.
- **A stream of its own for the direction.** 12 bytes more for a vertex, a
  binding more and one more value to interpolate for every item, on chips
  where that is dear.

## Consequences

- A mesh cannot have both `colors` and `strands`.

- A sheet whose picture is turned shines the wrong way, and one whose picture
  has no size at a place does not shine there.
- Each light costs two more powers a pixel, only where a finish has a
  `strand` and is close.
- Moving the camera a part of a pixel at a time makes hair no more restless
  than it is without the shine, at 1.5 and at 3.7 metres.
- Sheets do not dim each other's shine beyond the light's shadow map.
