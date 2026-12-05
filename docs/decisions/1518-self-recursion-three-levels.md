# 1518. Self-recursion unrolled up to three levels, leaf tests at the remaining calls

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, ADR 0076; criterion: speed, no cost to understanding or readability)
- **Topic:** 23 — Implementation (native optimizer)
- **Spec rules:** none (results, traps and trap stacks are unchanged, trace.frame.2)
- **Amends:** [0890](0890-optimizer-roadmap-to-match-c.md) pass 3

## Context

Pass 3 of ADR 0890 (`compiler/mir/opt_unroll.ail`) copies a small self-recursive function's body into
each of its own calls once. binarytrees was still 1.10-1.15x gcc -O2 on x86-64 Linux. gcc -O3 runs it
in 0.58x the -O2 time, almost all from inlining `make` and `check` into themselves several levels deep:
the leaves of the recursion, half the calls, are then reached with no call.

## Decision

The copies are unrolled again, up to three levels in all, while the grown function stays within 480
MIR instructions. A function of `n` instructions and `c` self calls grows by `n * c^k` at level `k`;
the first level is unchanged (any function pass 3 took before still gets it). Each level inlines the
original body, so traps in a copy name every source frame as before.

Unrolling never removes the calls at the bottom of the copies, and in a tree half of those reach a
leaf. So each self call left over gets the callee's entry test in front of it, when the entry block
only reads and compares (`get`, `len`, `bounds`, comparisons) and one side of its branch returns at
once with no call: that side's value is used in place, and the call is made only on the other side.
When the entry block has effects (`make` pushes before it tests `depth`), the test is the constants and
comparisons the condition needs, which read no memory, run ahead of the block; the leaf side then
runs the whole entry block as it was, and the other side calls.
The test is copied as an inlined frame of the call, and the call keeps its own position, so a trap in
the test or below the call prints the same stack. `AIL_OPT_OFF=peel` keeps the plain calls.

## Measurements

Cloud x86-64 (Xeon 2.3 GHz), AIL_THREADS=1, depth 20, min of 11 interleaved runs:

| | wall s | instructions (depth 16) |
|---|---:|---:|
| main 5f23fc97 | 1.284 | 845 M |
| three levels | 1.075 | 751 M |
| three levels and leaf tests of `check` | 1.067 (vs 1.098 for three levels in the same run) | 706 M (`check` 277 M to 232 M) |
| and the leaf test ahead of `make`'s pushes | 0.960 (gcc -O2 1.164 in the same run: 0.82x) | 667 M (`make` 471 M to 432 M) |
| gcc -O2 | 1.139 | 544 M |

Two levels gave -3%, four levels the same as three with 25% more code; three is the knee. The other
perfbench programs run the same instructions (none has a small self-recursive hot function).

## Amendment (2026-12-05, #2359)

The entry test is found after joining straight-line blocks (`merge_blocks`): a checked
conversion such as `(-1).to_i32()` made the entry block end in a jump, so the binarytrees twin
with `List[i32]` indexes got no peel. Callgrind, depth 16: 864 M -> 779 M instructions
(`List[int]`: 667 M, unchanged).

## Rejected alternatives

- **Four or more levels.** No gain past three (751 M vs 737 M instructions, wall within noise) and the
  code doubles each level.
- **Moving tests that read memory ahead of an entry block's effects.** A `get` run before a push could
  read what the push changes; only constants and comparisons move.
- **Turning `1 + f(a) + f(b)` into an accumulator loop.** gcc -O3 on the C written like AIL's lowering
  runs more instructions with the loop (298 M) than with deep inlining (190 M), and the loop reorders
  checked additions, so an overflow could trap at another place.
- **4-byte list elements where values fit.** Worth ~0.1 s on this program but changes `List[int]`'s
  layout for the runtime and collector; a design question, not an optimizer pass.
