# ADR 1777: materials in std.gfx3d are two numbers on an item, rough and metal

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.81

## Context

Every surface shared one highlight, `shine * cos^gloss` (std.gfx3d.22), so
metal, stone, wood and wet road answered light alike, and a shader
(std.gfx3d.41) only sets the color before light. A game asked for the
standard material of roughness and metalness (issue 3298), for the sun, the
lamps and the mirrored surroundings, on all three renderers, off by default
and free for scenes that do not use it.

## Decision

`Instance.metal float?` and `Instance.rough float?`. Setting either makes
the item a material; `shine` and `gloss` then do not count.

- **The formulas** are the published ones most engines share: the GGX
  distribution, Smith's height-correlated visibility and Schlick's Fresnel
  term with a full mirror at a flat angle. They are written for AIL's
  lights, which carry no `1 / pi`, so a matte material is as bright as a
  plain item.
- **Two sums, not a color a light.** A light's highlight is split into the
  share tinted by what the surface mirrors head on and the share that is
  not (`material_light`). A shader adds both up over the lights and applies
  the color once at the end, after a `Surface` shader and the grade's
  linear light have settled it.
- **Surroundings without a table.** The share of the environment a material
  mirrors is a fit of two numbers from roughness and angle
  (`material_around`), with the factor that gives back light lost between a
  rough surface's bumps (`material_share`), so white metal in white
  surroundings stays white. The lights do not get that factor: with this
  fit it would make rough metal under a lamp too bright.
- **A material always mirrors what is around it.** With `Light.mirror` 0 it
  mirrors the sky's two colors, or the environment, in full. A metal has no
  color of its own under the light, so without this it would be black in
  shade.
- **No larger record.** A material's record holds `metal` where `shine` was
  and `-1 - rough` where `gloss` was; a gloss under 0 marks it. A plain
  item's gloss under 0, which had no meaning, is recorded as 0.
- **One more effect bit**, `EXTRA_MATERIAL`, found in the pass over the
  items that `item_uses` already makes: Vulkan's and Metal's shader sets
  leave the code out of a scene with no material.
- **Maps and rain.** The roughness map's green scales `rough` and its blue
  `metal`, as glTF lays them out. Rain darkens a material as it does other
  surfaces and lowers its roughness where it faces up.

## Rejected alternatives

- **Replace `shine` and `gloss`.** Every existing scene would change.
- **A `Material` struct on the item**, or a table of materials on the scene.
  Two optional numbers say the same with no new type, and the record has no
  room for more.
- **A lookup picture for the surroundings**, as the reference engines offer.
  It costs a texture slot and a read a pixel on every renderer, and the CPU
  renderer a table; the fit is within a few percent with the factor above.
- **The factor for lost light on the lights too.** Measured by adding the
  formulas up, it overshoots by about a fifth with this fit.
- **Reading metalness from a new map.** glTF already keeps it in the blue
  of the roughness picture, which `model.glb` loads.
- **New syntax.** Nothing here needs any.

## Consequences

An item with neither field keeps its picture to the bit, and a scene with no
material runs the shaders it ran. A material costs, a light, a square root
pair and about 25 multiplies in place of one power. `model.glb` does not set
the fields yet: models keep their look until a program asks. Skin, hair and
cloth (issue 3298, steps 2 to 4) are not part of this.
