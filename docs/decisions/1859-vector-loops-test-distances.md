# 1859. A vector loop may read and write one list at different places when they are far enough apart

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); found in Lyric Studio's effects and Ail-LLM's
  loops; not syntax
- **Topic:** 7 — Optimisation
- **Spec rules:** [native.vec.8](../spec/23-native.md)
- **Extends:** [ADR 1329](1329-vector-offsets-fma-dot-rows.md) (indexes at an offset)

## Context

Half the time of most of Lyric Studio's effects goes to the Fourier transform of `std.audio`, whose inner loop reads
four places of one list and writes four places of another. It ran one number at a time: the pass that puts four
iterations into one (native.vec.8) refused it, since its four stores go to one list at different offsets and an earlier
one could be the element a later iteration touches. The same reason kept 87 loops of Lyric Studio and 227 of Ail-LLM
scalar.

Every index in such a loop is a counter that steps by 1 plus a value fixed in the loop. So the distance between two
accesses is one number for the whole loop, and that number says whether the order of any two of them can change.

## Decision

- With `d` = the place of the access that comes first in the body minus the place of the later one, in elements, a pass
  of `n` elements gives what the loop as written gives when `d >= 0` or `d <= -n`. `compiler/mir/vecdist.ail` takes the
  loop then, whether the accesses are stores or a load and a store.
- The distance is known when compiling where it is a constant, or a multiple of the loop's bound: `y[o + k]` and
  `y[o + 2 * s + k]` for `k in 0..s` are at least `s` apart and never meet.
- Otherwise the block in front of the loop computes it once from the two addresses and picks the loop as written when
  it is not safe. At most four different distances are tested. This also covers two lists that may be the same one.
- An `int` or `i32` loop keeps its overflow trap as before: a pass tests all its lanes before its first store.
- A loop of this kind with a small body (at most 24 operations) runs as written when fewer than 4 iterations are left.
  Many of them move a few elements within one list again and again, and getting into the lanes costs about 5 iterations.
- `AIL_OPT_OFF=vdist` turns it off.

## Measured

Cloud Linux x86-64, one core, the compiler with and without this change:

| Work | Before | After |
|---|---|---|
| Real transform of 256 numbers (`std.audio.fft`) | 2,075 ns | 1,372 ns |
| 480 numbers | 3,879 ns | 2,696 ns |
| 1,024 numbers | 8,304 ns | 5,445 ns |
| 4,096 numbers | 32,316 ns | 21,108 ns |
| 11 of 18 Lyric Studio effects, instructions of the whole command | | 4% to 19% fewer |
| The other 7 | | the same (within 0.2%) |
| fannkuch 9 (rotations of 1 to 8 numbers), instructions | 150.6 M | 159.8 M |
| fannkuch 10, time | 172 ms | 173 ms |

A second run of the transforms gave 12% to 39% less time. The box is shared: on a 3-minute song an effect whose code did
not change varied by 8% to 13% between runs, so the times of single effects say little; all fifteen together took about 5%
less processor time.

Every effect wrote the same sound file, byte for byte.

## Rejected alternatives

- **Compare the two ranges for overlap, as C compilers do.** It refuses `a[i] = a[i + 1]` and every shift inside one
  list, which are safe, and takes two comparisons for each pair instead of one.
- **Lanes that check each other for a conflict on every pass** (AVX-512CD). Not on the x86-64-v3 baseline or ARM64, and
  the distance never changes, so once is enough.
- **Write the transform with `Vec4` in `std.audio`.** It would help one loop, and make it harder to read.
- **More than four tests.** A loop of a few passes would pay more for the tests than the lanes give back.
