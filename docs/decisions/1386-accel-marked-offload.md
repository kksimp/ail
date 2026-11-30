# 1386. `--accel=marked` and `gpu.offload`: offload of one comprehension, not the whole build

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU; Effects
- **Spec rules:** std.gpu.40, std.gpu.41 ([std-gpu.md](../spec/std-gpu.md))
- **Extends:** [ADR 1322](1322-accel-capability-offload.md); kksimp/ail#1802

## Context

`--accel` moves every eligible comprehension to the GPU (ADR 1322), so a program cannot hold an exact CPU path and a fast
GPU path at once. ail-llm drafts tokens on the GPU and verifies them with the CPU's exact kernels, and needs both in one
process.

## Decision

`gpu.offload(comp)` and `gpu.offload_int(comp)` mark one comprehension; they are std calls, so no syntax is added, and they
return their argument. The compiler recognises the call like `gpu.vec` (ADR 1322, amendment 2026-11-29). A new build mode
`--accel=marked` (`AIL_ACCEL=marked`) offloads only marked comprehensions (and `gpu.vec` arguments), while `--accel` keeps
offloading all of them. `--deny accel` and `--deterministic` still keep everything on the CPU, and without a flag nothing is
offloaded, so the capability stays opt-in and ADR 1322's rule is unchanged: the decision to allow `f32` results is the
command line's, the choice of which comprehension is the program's. The build cache key already includes `AIL_ACCEL`.

## Rejected alternatives

- **`gpu.offload(|| comprehension)` as in the issue:** a closure adds nothing, since the compiler has to see the comprehension
  itself; the comprehension as the argument is the same shape as `gpu.vec` and needs no closure form.
- **Offload on the mark alone, with no flag:** a program would change its float results with no word from the person who runs
  it, and `--deterministic` could not be the one switch (ADR 1322's reason for opt-in).
- **A source attribute:** new syntax.
- **One generic `offload`:** std functions have no type parameters; two names, one per result type, keep each typed.

## Warning on a declined mark

A marked comprehension the compiler does not offload gives `warning[std.gpu.41]` with the reason (`Kernel.why` of the
emitter, or the shape check that failed), once per place, from the lowering's notes; `ail run` prints these lines too.
Unmarked comprehensions under `--accel` stay silent, as before. Without the warning an agent sees only that the mark did
nothing.

## Consequences

The mark is a promise of nothing: where the comprehension cannot be offloaded (no Metal, `n` under the minimum, a function
outside the kernel subset) it runs on the CPU as written. Exactness on the CPU path is the program's own: only unmarked
comprehensions are guaranteed CPU semantics under `--accel=marked`.
