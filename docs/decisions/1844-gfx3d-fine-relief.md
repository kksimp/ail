# ADR 1844: a fine relief that repeats, close to the eye

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.135
- Issue: #3474

## Context

An item's picture is stretched over the whole of it. From half a metre a pixel
of it is as large as a pore or a thread, so skin, cloth and stone look smooth
and soft close by. Larger pictures cost memory for every item, near or far.

## Decision

1. **`Instance.fine`: a small normal map that repeats over the item,** on top
   of its own `normals`. One picture of 256 by 256 serves every wall of a town.
2. **How often and how strongly is the finish's** (`Finish.fine_tile`,
   `Finish.fine`). A finish already says what a surface is made of, parts an
   item by a picture's red, and has a close and a far form.
3. **It fades with the finish** by `finish_share`, and the picture's smaller
   sizes flatten it, so it does not glitter at a distance. The picture is not
   read where the share is 0.
4. **It only tips the normal.** Color and roughness stay the item's.
5. **It comes before puddles and drops,** which lie on top of it. Soaked cloth
   keeps its weave.
6. **One effect bit** (`EXTRA_FINE`, 268435456): frames without it run shaders
   without its code, and bind no picture for it.

## Rejected

- **A picture for each finish.** Two finishes of an item would then each have
  theirs, and items would need no field. But a finish is data in the frame's
  block, and the shaders cannot pick one of eight pictures by a number without
  binding all eight for every item.
- **Two pictures an item.** One more read for a rare case: a coat with skin in
  the same mesh. Give the two their own items, or one picture that suits both.
- **The place in the world or in the item's space.** It needs no `uvs`, but
  three reads instead of one, and slides over an item that bends.
- **Heights instead of normals.** Four reads for a slope.
- **With `layers`.** The ground's layers already repeat, and a layer may hold
  such grit itself.

## Consequences

- An item needs `uvs`, and where its picture is stretched so is the relief.
- The frame's block grows by 64 bytes. On Vulkan the picture has a sixth
  descriptor set. A device with fewer draws without it.
