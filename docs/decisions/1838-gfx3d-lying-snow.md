# ADR 1838: snow that lies

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.130

## Context

A game with a winter wants roofs, roads and leaves to whiten without new
meshes or textures, and to see the cover grow and thaw. The rain work already
knows which way a surface faces, what a roof shelters (std.gfx3d.85) and how
much each item takes of the weather (std.gfx3d.123).

## Decision

`Scene.snow_cover`, 0 to 1. The shaders whiten what faces up and is open to
the sky: patches of the puddles' noise at two sizes, their threshold lowered
where the normal map turns the surface away from itself, so joints fill
first. Walls are bare by the face's own normal. The color is 0.80, 0.82, 0.86:
short of white so that sun and tone curves do not clip it, and a little blue,
which the sky's light in shade makes more so. It is matte, and it wins over
water, soak (ADR 1834) and puddles. A cut-out takes 0.6, as its normals all
say up.

It shares the wet effect bit: the shaders that read it are those of a wet
scene, and the number rides in a float of the frame block that the shafts of
light leave unused. No effect bit is spent.

## Rejected

- A snow texture and ground layer: the game would have to supply and place it
  on every mesh.
- Thickness (moving vertices out): costs vertex work, and needs smooth
  meshes to look right.
- A separate effect bit: only two are left. To be revisited if wet scenes
  without snow pay more than 0.05 ms for the float read and branch-free work.
- Sparkle: too small to see at 1080p and it shimmers in motion.
