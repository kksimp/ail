# ADR 1756: soaked ground that faces up is nearly a mirror

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.49
- Amends: [ADR 1719](1719-gfx3d-sky-mirror-wetness.md)

## Context

Rain (ADR 1719) gives a surface at least shine 0.5 and gloss 48, by how wet
it is and how far it faces up. A gloss of 48 is a wide highlight. With a low
sun before the camera, every lit piece of wet ground near the sun's mirror
direction took the highlight at nearly full strength: an evenly pale sheet
with the hard edge of the sun's shadow, which hid the reflections under it.
In the showcase scene the pixel was 0.4 of the sun's light from the
highlight alone, against 0.02 from everything else. Standing water does not
look like that: it shows the sun as a small glint and the sky around it.

## Decision

The least gloss rises with the fourth power of `w = wetness * n.y`:
`g = 48 + (512 - 48) * w⁴`, and the gloss is `gloss + max(g - gloss, 0) * w`.
Under about half wet the result is as before to within a few units (a film
on the surface). Soaked ground that faces up has a gloss of up to 512
(`WET_POOL`): the sun's highlight is a glint a few degrees wide, broken up
by the surface's normal map, and the mirrored sky and surroundings
(std.gfx3d.48, .50), which use the same gloss, are sharper.

The highlight's peak is unchanged: a highlight in this renderer is
`shine * facing^gloss` for every surface (std.gfx3d.21), so no surface
reflects more than `shine` of a light, wet or dry. A narrower highlight
therefore sends less light in all, as it does for any item whose `gloss` a
program raises.

## Rejected alternatives

- **Raise the peak as the highlight narrows (a normalised highlight).**
  Right for energy, and it would make wet ground the only surface with that
  rule: a glint many times brighter than the same gloss set on an item.
- **A fixed higher `WET_GLOSS`.** A damp wall-foot or light rain (low `w`)
  would turn glassy; the fourth power leaves them as they were.
- **Use the roughness map to find puddles.** A scene without one has
  puddles too, and the map already scales the item's own gloss.
- **Fix it in the showcase scene only.** Any game with rain and a low sun
  gets the sheet.

## Consequences

Pictures of soaked scenes change where the sun or a lamp is mirrored: a
glint in place of a sheet, sharper reflections. `gfx3d.soaked(1, 1, 0, 1)`
gives a gloss of 512, not 48. No cost: the same arithmetic plus three
multiplies a pixel, only with `wetness` above 0.
