# 1486. SIMD-group row kernels and half-precision reads in offloaded kernels

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the float order chosen by the coordinator (option A, 2026-12-03) under the designer's delegation of non-syntax calls
- **Topic:** GPU
- **Spec rules:** [std.gpu.6](../spec/std-gpu.md) (amended)
- **Amends:** [ADR 1322](1322-accel-capability-offload.md)
- **Relates to:** [ADR 0247](0247-std-tensor-and-accel-capability.md), [ADR 0958](0958-gpu-compute-first.md), [ADR 1417](1417-f32-tree-profile.md); kksimp/ail#1651 parts 1 and 5, #1623 item 4

## Context

An offloaded comprehension `[f(.., r) par for r in 0..n]` ran one thread a row (std.gpu.6). For the usual row kernel (a
dot product, a quantized row) each thread walks its whole row: neighbouring threads read addresses a row apart, so loads
do not coalesce, and the input is reloaded by every row. Kernels elsewhere run a row across a SIMD group and add the lane
sums with `simd_sum` or shuffles. std.gpu.6 also said the GPU adds in the written order, so the emitter could not split a
float sum. Separately, the kernel subset read `bytes` only as integers: ail-llm passed a 65,536-entry table to widen
`f16` scales, one dependent load a group.

## Decision

1. A kernel whose function is `let`s, one counted `for` that only adds into an accumulator (`acc += e`, or
   `acc = acc.wrapping_add(e)`), and then `acc`, is emitted in two forms in one kernel (`compiler/msl/msl_simd.ail`). When
   every row of a SIMD group takes at least 16 steps, the group takes its rows one at a time: lane `l` of the `w` lanes
   adds the steps `lo + l`, `lo + l + w`, ... in order, and the `w` lane sums are added as the tree of std.gpu.42 by
   shuffles. Otherwise each thread takes its row as before. Other `mut` locals the loop changes must be counters
   (`x += step` with a step that is the same every turn, possibly inside counted inner loops); each turn sets them from its
   number. Any other shape keeps one thread a row.
2. `int` sums wrap, so their bits do not change. `float` sums under `--accel` have this defined order (std.gpu.6), which
   depends on `w` (32 on Apple GPUs; fewer for the last rows of a grid that is not a multiple of 32).
3. `b.f16_le(at)` and `b.bf16_le(at)` (type.bytes.20) join the subset's `bytes` reads; both widen exactly to `f32`.
4. `AIL_GPU_SIMD=0` at build keeps every kernel one thread a row, for timing the two forms.

## Rationale

Criterion 1: no new syntax or std name; the order is stated, so a CPU reference can reproduce the bits
(`tools/msl/simd-check/` does, through a C++ stand-in for a SIMD group). Criterion 3: coalesced loads and 32 lanes a row
are the shape of every fast matrix-vector kernel. `--accel` is already approximate (ADR 0247, ADR 1322), so a defined
order costs no exact program anything.

## Measurements

M2, `tools/gpu/simdrows/run.sh` (an `f16` weight row read with `f16_le` times a `float` vector, under `--accel=marked`;
median microseconds a product, load 3 to 4, so noisy):

| Shape | One thread a row | Lane-stride (chosen) | Contiguous block a lane | mlx `f16` |
|---|---|---|---|---|
| 1536 x 1536 | 2463 | 1130 | 2596 | 207 |
| 8960 x 1536 | 1975 | 1211 | 2904 | 552 |
| 1536 x 8960 | 9410 | 2905 | 16678 | 572 |
| 151936 x 1536 | 26288 | 17960 | 39409 | 6780 |

Every SIMD row matched the defined order bit for bit. An earlier run at a lower load had the lane-stride form 25% slower
than one thread a row at 151936 x 1536 (33.7 against 26.9 ms); this run has it 32% faster, so that shape needs a quiet
rerun. The gap to mlx is the per-call overhead of the offload path (activations converted, synchronous wait) and 2-byte
loads a lane; both are outside this decision.

## Amendment 2026-12-04: one SIMD group a row

The first form ran one thread an item and let each SIMD group take its 32 rows one after another. A product of 1536 rows
was then 48 SIMD groups, too few to fill the GPU. The kernel's source now starts with the line
`// ail: 32 threads an item`; the runtime (`gpu_lanes` in compiler/rt/native/gpu.ail) then dispatches 32 threads a row in
thread groups of whole rows, and each SIMD group takes exactly one row. `w` is always 32, so the order no longer depends
on the grid. A row shorter than 16 steps is added in order by lane 0.

M2, median microseconds (1536 x 1536, 8960 x 1536, 1536 x 8960, 151936 x 1536; `f16` rows): one thread a row 1825, 2033,
9455, 26609; one SIMD group a row 384, 763, 1206, 5865; mlx 187, 486, 486, 5284. Every row bit-exact to the defined order.
The host spends 15 to 30 us a call beyond the GPU's own time (`AIL_PAR_LOG`), so the rest of the gap is the kernel.

## Rejected alternatives

- **A contiguous block of the steps a lane** (`lo + l * B` .. `+B`), which keeps a lane on its own cache lines as the
  one-thread form does: measured slower than lane-stride on every shape (table above), and slower than one thread a row.
- **A std function `math.sum_tree(n, |c| term)`** with the order in index space (the issue's ask): new surface, and the
  loop a program already writes would not speed up. Kept as a later option if kernels need a sum that is not a loop.
- **Integer sums only:** leaves the float row kernels, the ones ail-llm uses, one thread a row.
- **Runs of 2, 4 or 8 neighbouring steps a lane** (more loads in flight): no consistent gain on the M2 (load 1.9): runs
  of 2 were 281 against 369 us at 1536 x 1536 but slower at 151936 x 1536 (6303 against 5873); runs of 4 won only at
  1536 x 8960 (1007 against 1203) and lost elsewhere.
- **A Kernel field or lowering argument for the threads an item**, instead of the mark: needs edits in `msl.ail` and
  `lower_gpu.ail` (another lane's files) for one number the runtime can read from the source it already holds.
- **Several rows a SIMD group with the input hoisted across rows:** more registers and a layout choice per kernel; measure
  the simple form first.
- **Choosing the form from the trip count at build:** trips are runtime values (struct fields), so the kernel picks with
  `simd_all`.

## Consequences

- An offloaded float row's bits change from the in-order sum to the defined order when its rows are 16 steps or longer.
- Parts 2 to 4 of kksimp/ail#1651 are not done here; part 3 and 4 are the GPU runtime lane's.
