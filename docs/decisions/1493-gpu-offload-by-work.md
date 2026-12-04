# 1493. GPU offload is decided by work, not by thread count

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); lane F of the 2026-12-03 backlog; not syntax
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.6](../spec/std-gpu.md) (amended)
- **Amends:** [ADR 1322](1322-accel-capability-offload.md); answers the cost model [ADR 0958](0958-gpu-compute-first.md) asked for

## Context

kksimp/ail#1649 part 4: a comprehension was offloaded when `n >= 4096`, whatever one thread costs. A 256 x 1536
product (393 thousand multiply-adds) stayed on the CPU, and 4,096 additions paid a dispatch and a wait. ail-llm keeps
its own `ACCEL_MIN` constant to work around it.

## Decision

- The MSL emitter gives the work of one thread as an `int` expression over the kernel function's parameters
  (`compiler/msl/msl_cost.ail`): one unit per operator, method, index or `bytes` read; a counted loop multiplies its
  body by its trip count when that is a sum, difference, product or quotient of parameters, their fields, list lengths,
  numbers and immutable locals made of them, and by 16 otherwise (a `while` too); a called function adds its body with
  its parameters replaced by the arguments. The expression never traps: it adds and multiplies saturating and divides by
  `max(1)`.
- The lowering evaluates it with the call's arguments (`v.as_list().len()` is `v.len()`, no read of a device vector)
  and passes it to `rt.gpu_cost`, which marks the call short when `n * cost` is under `AIL_GPU_WORK` operations,
  262144 by default (about 50 us of the CPU's cores, the order of one dispatch and its wait on an M2). A short call is
  declined unless a device vector keeps it on the device (std.gpu.8), as before.
- `AIL_GPU_MIN=N` set by hand keeps the old test on `n` alone. `AIL_PAR_LOG` prints `n`, the cost and the threshold.
- `ail gpu-msl` prints each comprehension kernel's cost expression (`// cost ...`).

## Rejected alternatives

- **Measure the dispatch cost at start-up.** A probe dispatch costs a Metal compile and a wait before the first real
  kernel and is noisy on a busy machine; the default is a constant, `AIL_GPU_WORK` tunes it, and Mac timings can move it.
- **Count instructions of the compiled MSL.** Not visible to the compiler; the AST count is in the same units for every
  kernel, which is all a threshold needs.
- **Keep `n >= 4096` and add a work floor.** Still declines large cheap-per-thread-but-long-loop kernels with few rows,
  the case the issue names.

## Consequences

- A kernel with few threads but long loops (a matvec over few rows) is offloaded; many trivial threads are not.
- The cost is an estimate: a `while` or a loop over a local computed in the body counts 16 trips.
