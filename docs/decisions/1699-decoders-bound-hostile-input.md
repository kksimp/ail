# 1699. The std decoders bound what a hostile file can cost

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** standard library: file decoders
- **Spec rules:** std.avif.10, std.jpeg.1, std.gfx3d.16, std.vpx.2

## Context

A decoder's caller expects a damaged file to give an error. Fuzzing (`tools/fuzz/decoders/`) found traps, endless
loops, and well-formed headers that made a tiny file cost minutes or gigabytes: 41 glTF nodes with 2^40 paths through
them, a 200 KB JPEG of 20,000 scans (a minute of work), and AV1 and VP9 frame headers asking for 65536 x 65536.

## Decision

Every fault in the data is the decoder's own error. Where a format allows a size no real file has, the decoder refuses
it:

- JPEG: at most 1000 scans (a progressive file has about ten).
- VP9: at most 35,651,584 luma samples a frame, level 6.2's.
- AV1 and AVIF grids: at most `image.MAX_PIXELS` pixels, as the other image decoders.
- glTF: a scene reaches each node once, as the format requires.

## Rejected alternatives

- **Leave it to the caller (run the decoder in a task).** A task catches a trap, not a hang or an out-of-memory end.
- **A limit argument on every decoder.** More surface for a case no real file meets; one can be added without changing
  these defaults.
