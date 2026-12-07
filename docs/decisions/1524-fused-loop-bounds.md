# 1524. Two bounds on one loop counter become one test

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 23 Native code generation
- **Spec rules:** [native.bce.23](../spec/23-native.md)
- **Extends:** [ADR 0890](0890-optimizer-roadmap-to-match-c.md) (native.bce.11)

## Context

lzr's match compare, `while l < 66 and i + l < n and data[cand + l] == data[i + l]`, ran 11 instructions a turn
on x86-64 against gcc's 8: the header tested `l < 66`, then the next block added `i + l` and compared it with `n`.
The bounds-check pass already proves `i + l` does not overflow there (the add is unchecked), so the second test
is a second upper bound on the same counter.

## Decision

A pass (`compiler/mir/boundfuse.ail`, after every other loop pass and before the stop points of mem.gc.2) finds a
counted loop with one counter `p` from a constant start, stepping by 1, whose header tests `p < k` (`k` fixed in the
loop) and whose only successor in the loop tests `x + p < b` with `x` and `b` fixed in the loop, the add unchecked,
and the same exit and exit arguments as the header. The header then tests `p < lim`, `lim = min(k, b - x)`, and the
second test goes. `b - x` saturates at the ends of `int` (it overflows only when `b` and `x` differ in sign), so the
test is exact for any values. `lim` is computed once, in front of the outermost enclosing loop in which `x`, `b` and
`k` don't change. The stop-point pass reads `min(d, k)` with a constant `k` as a bound of at most `k`
(`fuse_most`), so a loop it had no stop point in still has none. `AIL_OPT_OFF=fuse` turns it off.

Measured: lzr 13.0 G instructions instead of 14.2 G (-8.4%, callgrind, x86-64); its inner loop is 9 instructions.
Wall time on the M2 1.210 to 1.184 s (-2.1%, `ab.sh 7` medians); flat within noise on the cloud Xeon. No other
program of `tools/perfbench` changes.

## Rejected alternatives

- Rewriting only the compare (`x + p < b` as `p < b - x`): the same number of instructions a turn.
- Computing `lim` in front of the loop itself: 13 instructions per entry, about as many as the fused test saves
  when the loop runs five or six turns (lzr's chains).
- Requiring `x >= 0` and `b >= 0` instead of saturating: needs facts the pass doesn't have (`i` and `n` are
  parameters); saturation costs a few instructions once per call.
