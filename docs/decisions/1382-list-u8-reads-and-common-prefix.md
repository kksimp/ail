# 1382. Binary reads and the common prefix on a `List[u8]`

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 Types (bytes)
- **Spec rules:** [type.bytes.15, type.bytes.46](../spec/04-types.md)
- **Extends:** [ADR 1215](1215-bytes-binary-reads-and-pushes.md)

## Context

Issue #1734. Compressors keep their buffers as `List[u8]`, since they are built and written, but the binary reads of
`type.bytes.15` were on `bytes` only, so a word read was four indexed reads and shifts. Every LZ match finder extends a
match one byte a step (two loads, two bounds checks, a compare and an overflow check); match finders were a third to a
half of a compressor's instructions.

## Decision

- A `List[u8]` has every fixed-width read of `bytes` (`type.bytes.15` and `type.bytes.20`), same names, results and
  bounds rule, reading its current bytes: one range test and one load (`mir/lower_bytelist.ail`, sharing the load code
  of `lower_bytesint.ail`). `uvarint` and the bulk reads stay on `bytes`.
- `xs.common_prefix(a, b, limit)` is the match length: the largest `n <= limit` with the two ranges equal for `n` bytes.
  Both ranges are tested once; the runtime (`rt/native/bytelist.ail`) compares 8-byte words and searches the first
  differing word by byte.

Measured on Linux x86-64 (cloud container): a match-extension loop over 1 MB of data that repeats with an edit one byte
in 200 (matches of tens to 273 bytes), 500 passes: 0.222 s for the byte loop with byte-assembled reads, 0.096 s with
`common_prefix` and `u32_le`. With an edit one byte in 8 (matches near 8 bytes) the two are within noise (0.20 to
0.26 s): the call costs what the words save.

## Rejected alternatives

- Only `u32_le` and `u64_le`: one vocabulary across `bytes` and `List[u8]` is easier to predict than a subset.
- `common_prefix` on `bytes` too: no user yet; it can follow with the same rule.
- A name like `match_len`: `common_prefix` says what is measured without LZ vocabulary, and `limit` bounds it.
- Returning `none` for a range past the end: a caller computes `limit` from the list length; a wrong one is a bug, and
  every other range error on lists traps.
- Searching the first differing byte with `trailing_zeros` (ADR 1380): this change does not depend on that one; the
  byte search runs once per call and can switch when both have landed.
