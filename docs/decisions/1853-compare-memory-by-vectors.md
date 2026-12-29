# 1853. `==` on bytes and number lists, and the orderings on bytes and strings, compare by vectors and words

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 7 — Optimisation
- **Spec rules:** none new; the results are those of [type.bytes.2](../spec/04-types.md),
  [type.num.6](../spec/04-types.md), [trait.std.1, trait.std.4 and trait.auto.1](../spec/10-traits.md)
- **Extends:** [ADR 0766](0766-native-string-hash-by-words.md)

## Context

`bytes == bytes` ran one byte at a time, and as the small runtime function was copied into the program's code, its loop
also got a stop point for the collector on every byte: about 11 instructions a byte. A crowd in `std.gfx3d` compares
packed poses of 1,472 bytes about twice for each body in each frame, 16,000 instructions each time, more than a
quarter of the frame. Lists of `float` were compared through a call for each element, `List[f32]` was first copied
into two lists of doubles, and integer lists and strings went 8 bytes a turn.

## Decision

`compiler/rt/native/memeq.ail` holds one comparison of two ranges of memory. `==` on `bytes` and on lists of
integers, `bool`, `char`, `float` and `f32`, the prefix and suffix tests of `str`, and `<` and its kin on `bytes` and
`str` use it.

- From 64 bytes, three assembled kernels compare 32 bytes a step (128 a turn on x86-64, 64 on ARM64) and give the
  length of the equal front: `rt.vec_same` for bytes, `rt.vec_samed` and `rt.vec_sames` for doubles and singles. The
  float ones use the ordered float comparison, so a NaN is unequal to itself and `-0.0` equals `0.0`, as the
  element-wise `==` has it.
- The rest, and anything shorter, goes a word at a time, the last word overlapping the one before it. An ordering
  takes the first byte that differs from the lowest set bit of the two words' difference, and compares it unsigned.
- Only bytes of the two ranges are read, never past an end, not even inside the same page.
- `==` on `bytes` and lists looks for a waiting collection after each megabyte (mem.gc.2), some tens of microseconds.
  The orderings do not: the runtime's own sorts use them while elements lie in memory the collector does
  not look at. Ten megabytes compare in about a millisecond.
- `List[f32]` is compared where it lies; the two widened copies are gone.
- `str == str` stays the loop of 8 bytes a turn that is copied into the caller (see the alternatives).

## Alternatives

- **Only words, no kernels.** Removes most of the cost of `bytes`, but 1,472 bytes still take about six times as long
  as with vectors, and lists and strings gain nothing. Rejected.
- **A stop point on each turn of a vector loop, in the program's code.** It puts the loop into every place that
  compares, which is what made the byte loop slow. Rejected.
- **Compare floats as bits and look again only where they differ.** Faster by nothing (the float comparison is one
  instruction too), and a NaN with equal bits on both sides must be unequal, so equal bits prove nothing. Rejected.
- **Vectors for `str == str` too.** From 64 bytes it is 3 to 5 times faster, but with a call in it the comparison is
  no longer copied into its callers, and most strings a program compares are short: 8 bytes went from 1.3 to 1.7 ns, 40
  bytes from 3.7 to 6.2 ns, and checking the compiler's own source took 0.44% more instructions. Rejected.
- **`memcmp`-style page tricks for short ranges** (read 32 bytes when no page ends there). Reads past the end of a
  block, which the runtime's checkers and guard pages must be able to forbid. Rejected.

## Consequences

Times on a cloud x86-64 host, least of 9 runs, nanoseconds a comparison of equal values (before, after):

| | 8 bytes | 40 | 1,472 | 65,536 |
|---|---|---|---|---|
| `bytes ==` | 8.6, 2.3 | 30.2, 6.6 | 759, 29.9 | 33176, 1753 |
| `bytes <` | 7.3, 4.1 | 26.2, 8.4 | 767, 30.2 | 33728, 1757 |
| `List[u8] ==` | 2.7, 2.3 | 6.0, 6.5 | 96.8, 22.8 | 3816, 1094 |
| `List[int] ==` | 2.7, 2.5 | 6.1, 6.3 | 98.2, 23.5 | 3825, 1098 |
| a struct with a `List[int]`, `==` | 1.3, 2.3 | 2.9, 6.0 | 112, 23.5 | 5243, 1106 |
| `List[float] ==` | 6.7, 5.2 | 26.5, 7.7 | 550, 26.6 | 30423, 1162 |
| `List[f32] ==` | 40.3, 7.2 | 76.9, 16.7 | 1518, 26.2 | 82638, 1109 |

A comparison of a struct's short integer list costs about a nanosecond more, for it is a call now and was a loop in
place. `tests/native/run/memeq_edges.ail` compares every length to 200 with a difference in every byte, at any
alignment, with NaNs and signed zeros, against an element-wise comparison.
