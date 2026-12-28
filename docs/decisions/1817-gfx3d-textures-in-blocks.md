# ADR 1817: textures in blocks, BC7 and BC5

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.110, std.gfx3d.111

## Context

kksimp/ail#3480: a game's pictures were kept at four bytes a pixel on the
card. Every Apple silicon Mac and desktop card reads BC7 and BC5, which take
one byte a pixel and are read directly by the sampler.

## Decision

- **`Texture.blocks`** names the form; `gfx3d.packed` and `gfx3d.unpacked`
  convert, and `add_prepared` takes either. `add_texture` is unchanged, so no
  program's pictures change unless it asks.
- **BC7 for color with alpha, BC5 for normal maps.** BC5 keeps the normal's x
  and y; the shaders and the CPU's renderer work out z where blue is exactly 0,
  which no plain normal map has.
- **The codec is AIL** (`std.gfx3d.bc`), the decoder after bc7enc_rdo's
  `bc7decomp.cpp` (MIT, notice kept). The packer fits a line through each
  block's colors and refines it by least squares in modes 6, 1 and 5.
- **Packing belongs to the build.** A 2048 by 2048 picture with its sizes packs
  in 1.3 s on 4 cores of an x86-64 box and 4.7 s on one (BC5: 0.08 and 0.26 s);
  `texture_bytes` writes the result and `texture_from` loads it
  (`tools/job3d/pack.ail`).
- **A GPU without BC** (or `AIL_3D_BC=0`) gets the pictures unpacked, as the
  CPU's renderer does.

Checked on lavapipe: 16,384 random BC7 blocks, a ninth of them of each mode,
read by the driver and by `gfx3d.unpacked` give the same bytes; BC5 differs by
at most 2, which the format leaves to the device. A plain picture of 2048 by
2048 with its sizes is 22.4 MB, in blocks 5.6 MB.

## Timed

RTX 3070, `tools/job3d/maps.ail` 1024 at 2560x1440, 64 pictures and 64 normal
maps: in blocks 179 MB against 716 MB. Once settled the frames are as fast
(card 0.91 to 0.92 ms against 0.93, frame 1.82 to 1.83 ms on both) and the
first frame, which puts the pictures on the card, is 0.22 to 0.26 s against
1.05 to 1.15 s. Frames of about 11 ms come in the first half second when the
card takes blocks.

## Limits

A block's colors lie on a line (two lines in mode 1), so a block whose colors
spread two ways at once, mostly in the small sizes of a picture with strong
gradients, loses more than the rest. A BC5 map whose neighbours turn sharply
apart lights differently at those edges, as z is worked out after blending.
Surroundings stay plain.

## Rejected

- **Packing at load without being asked:** slow, and changes every picture.
- **Calling an outside packer** (bc7enc, ispc_texcomp): a second toolchain for
  users, against ADR 0009.
- **ASTC:** Apple's cards read it and desktop cards mostly do not; one format
  for both halves the work.
