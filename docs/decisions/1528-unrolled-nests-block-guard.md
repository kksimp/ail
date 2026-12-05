# 1528. Small counted nests unroll whole; one length test per block; pairs at constant indexes

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); vectoriser lane (Kaleb 2026-12-05: build
  the loop/SLP vectoriser for the float benchmarks); not syntax
- **Topic:** native backend
- **Spec rules:** [native.bce.24](../spec/23-native.md) (new); [native.unroll.1](../spec/23-native.md) and
  [native.vec.3](../spec/23-native.md) (amended)
- **Extends:** [ADR 1066](1066-pair-adjacent-float-operations.md), issue #1598 (native.unroll.1)

## Context

The vectoriser plan (float lane, 2026-12-05) needs straight-line blocks: packing work across the pairs of an n-body
step, or across the passes of a small loop, needs the passes in one block. nbody's pair nest `for i in 0..5`,
`for j in i + 1..5` runs 10 passes per step, each in its own loop turn, and native.unroll.1 took only innermost loops
that carry an accumulator. Unrolled, the nest is one block of about 500 instructions with 170 checked accesses at
constant indexes, and native.vec.3 paired stores only at the same index value plus adjacent offsets, so the pairs the
loop form had (`vx, vy`) were lost.

## Decision

1. **Nests** (`compiler/mir/unrollloop.ail`): a nest whose outer loop counts between constants and whose inner loops
   count from a constant, or from the outer counter plus a constant, to a constant, is unrolled outer loop first when
   all its copies add up to at most 1000 instructions (`UNROLL_NEST_BUDGET`). Once a nest of a function is unrolled,
   innermost loops that carry nothing are taken too (they are the nest's inner copies). Copies are merged into one
   block.
2. **One length test per block** (`compiler/mir/blockbce.ail`, native.bce.24): a block indexing one list at three or
   more constant indexes, with no call and the list used only by those accesses and `len`, is versioned: a guard
   tests the length against the largest index once; the copy runs those accesses unchecked; the original block runs
   when the test fails, so traps are unchanged. `AIL_OPT_OFF=blockbce`.
3. **Pairs at constant indexes** (`compiler/mir/slp.ail`, native.vec.3): two accesses at constant indexes pair when
   their index values plus offsets differ by one. A store pairs only with the next store to the same base, and the
   search stops at any access to its element, so lanes come from the same pass and no paired load partly overlaps an
   earlier store (a failed store forward costs more than the pair saves).

Measured (cloud x86-64 Xeon, nbody 5M steps, 9 runs, median ms; callgrind at 200k steps):

| build | instructions | wall | vs C -O2 |
|---|---:|---:|---:|
| main | 112.7M | 218 | 0.92 |
| nest + guard, no pairs | 108.3M | 236 | 1.00 |
| nest + guard + pairs (this ADR) | 85.5M | 213 | 0.90 |

## Rejected alternatives

- **Forwarding elements at constant indexes across stores (the WIP native.fwd.5).** It keeps the step's 30 positions
  and velocities in registers: 90.9M instructions but 1.10x the wall time on x86-64 (spills), and 1.10-1.28x C in the
  float lane's runs. Left out.
- **Pairing any two adjacent stores in the block (the first try).** It paired `s[4]` of one pass with `s[5]` of the
  previous one; the paired loads then read 16 bytes over two 8-byte stores, and nbody ran 1.7x slower.
- **Unrolling every innermost loop that carries nothing.** Such loops belong to the element-wise vector passes
  (native.vec.4); only an unrolled nest's own inner loops go.
