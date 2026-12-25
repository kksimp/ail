# 1706. The std decoders bound what a hostile file can cost

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** standard library: file decoders
- **Spec rules:** std.avif.10, std.jpeg.1, std.gfx3d.16, std.vpx.2, std.gif.3, std.compress.5, std.mysql.2, std.postgres.4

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

## Amendment 2026-12-24: limits on the total

A limit on each part does not bound many parts, so three limits are on the sum. *(Decided by: AI, delegated, ADR 0076)*

- JPEG: the scans of a file code at most `image.MAX_PIXELS / 2` blocks, 32 times the largest picture. A progressive
  file of that size codes about 13 times its blocks; a smaller one may still have 1000 scans.
- GIF: a frame counts at the larger of its own size and the canvas's in the total of `image.MAX_PIXELS`.
- `compress.unzip`: the entries' data together fits the archive. No tool that writes one copy per entry makes others.

The rule that a fault in the data is the reader's own error holds for the MySQL and PostgreSQL clients too: a message
cut short is kind `Protocol`, and the connection is closed. Rejected: filling in zeros for the missing bytes, which
would return made-up rows.
