# 1474. `List[u8]` word reads keep the list in registers; `common_prefix` compares its first word inline

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [native.bce.11, native.bce.21](../spec/23-native.md), [type.bytes.15, type.bytes.46](../spec/04-types.md)
- **Amends:** [ADR 1330](1330-vector-exp-and-vector-registers.md) (its native.bce.21 part), [ADR 1382](1382-list-u8-reads-and-common-prefix.md)

## Context

Issues #2024 and #2030 (Clove). A word read on a `List[u8]` (`d.u32_le(c)`, ADR 1382) cost about 9 instructions where
`w[c]` on a `List[u32]` cost 2 or 3: the read loaded the list's length and data pointer from its header every time,
through a raw address (`list_addr` and `load64`) that the header passes do not know, so a loop could neither keep them in
registers (native.bce.11) nor move the range test to its guard (native.bce.21 covered `bytes` only). Its failure path
calls `rt.note_len`, so no function with a word read was a leaf for inlining (ADR 0391). `xs.common_prefix(a, b, limit)`
was a runtime call of 60 to 80 instructions with five range tests, and a match finder's calls mostly end in the first
8 bytes, so Clove wrote the xor and `trailing_zeros` by hand.

## Decision

- The binary reads (`type.bytes.15`) and `set_` stores (`type.bytes.53`) of a `List[u8]` take the list's `len` and
  `data` as `xs[i]` does. A loop that only reads the list keeps both in registers (native.bce.11); in a counted loop
  the range test is one more access the guard covers (native.bce.21), when the loop does not hand the list to a call
  or push to it (`lower_bytelist.ail`, `lower_bytesint.ail`, `bce.ail`).
- The `rt.note_len` call of a failed range test does not stop a function from being a leaf (`inline.ail`).
- `xs.common_prefix(a, b, limit)` tests its ranges inline (a failure calls the runtime's trap message, unchanged),
  then, for `limit >= 8`, xors the two words at `a` and `b`: a difference gives the length as `ctz64(x) >> 3`.
  Equal words, or a `limit` under 8, call `rt.bytelist_prefix_from`, which reads through the two data pointers, not
  the list, so the loop around it may still keep the list in registers. The runtime finds the first differing byte by
  `trailing_zeros` instead of a shift loop.

Measured with callgrind on Linux x86-64 (cloud container), repros in the PR, setup of the lists subtracted:

| Loop | Before | After |
|---|---:|---:|
| `s += d.u32_le(c)` beside `w[c]`, `d` a parameter, per pass | 16.7 | 9.7 |
| `ext`: `d.i64_le(a + k).bit_xor(d.i64_le(b + k))` match extension, per call | 362 | 274 |
| `d.common_prefix(p, p + 5, 64)` (differs in the first word), per call | 62 | 17 |
| `d.common_prefix(p, p + 13, 64)` (all 64 bytes equal), per call | 167 | 126 |

ARM64 (qemu, same programs at a tenth of the size) is in the PR.

## Rejected alternatives

- One unsigned compare for the range of a read (#2024, ask 2): `at <=u len - w` is wrong when `len < w`, and a
  second test for that costs what it saves. In loops the lower test is already gone where the counter is known not
  negative, and native.bce.21 now removes both.
- Keeping `common_prefix` out of line with only the `tzcnt` change (#2030 option B): the call and its five tests are
  most of the cost of a short match.
- Leaving it and documenting the `i64_le` xor idiom (option C): a hand-written idiom in every match finder costs
  readability, the second criterion of ADR 1077.
- `bit_xor` and kin on `u64` (#2030, item 3) are new API on the sized integers and wait for their own decision.
