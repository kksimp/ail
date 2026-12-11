# 1562. Native: `target()` is folded to the build target's code before code generation

- **Status:** Accepted
- **Date:** 2026-12-10
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** none (behaviour unchanged)
- **Amends:** [ADR 0608](0608-windows-target-and-runtime.md) (the backend fixes `target()` at build time)
- **Issue:** kksimp/ail#1974 ask 2 (follow-up to ADR 1559, kksimp/ail#2547)

## Context

The runtime picks its operating-system arm with `target()`: 0 Linux x86-64,
1 Linux ARM64, 2 macOS ARM64, 3 Windows (`compiler/rt/native/prim.ail`). It has
385 such tests (`os_pick`, `os_open`, the heap, threads, the allocation fast
paths). Each backend emitted `prim "target"` as a register load of the build's
code, so every test ran a compare and branch, and the arms for the other
operating systems stayed in every executable. On a Garlic page load the
one-thread `alloc_str` fast path spends 3 of its ~36 instructions on this test.

## Options considered

### Option A — fold in each backend's `gen_func` (chosen)
`mir.fold_target(f, t)` replaces `prim "target"` with the constant `t`, then runs
`fold`, `simplify` and `merge_blocks` on that function. x86-64 passes 3 for the
Windows image and 0 otherwise; ARM64 passes its `os` (1, 2 or 3). A function
that never asks for the target is passed through unchanged.
- **Pros:** the lowered module stays the same for every target (build caches,
  `build-many`, the macOS start-up image); the constant is always the build
  target's, never the host's, so cross builds fold correctly; small (one file,
  one line per backend).
- **Cons:** inlining decisions were made before the dead arms went, so a few
  callees are sized with code they no longer have.

### Option B — fold during lowering, before inlining
- **Pros:** the inliner sees the smaller functions.
- **Cons:** the lowering would need the target, so the module, its cache key and
  the start-up image path would become per-target. Rejected: more coupling for a
  second-order gain.

### Option C — leave it to the backends' instruction selection
- **Rejected:** a backend emits one instruction at a time; it cannot drop the
  dead blocks, which are most of the gain.

## Measurements (callgrind, cloud x86-64, main db0f44b8, stage-2 compilers)

| program | main | fold |
|---|---|---|
| Garlic wiki page (run.sh, goal 32 MB, growth 100) | 4,283.96 M | 4,259.27 M (-0.58%) |
| `ail check compiler/check/call.ail`, non-GC rows | 788.82 M | 788.30 M (-0.07%) |
| tests/stress/gc_churn (goal 32 MB, growth 100) | 247.03 M | 244.25 M (-1.1%) |
| tests/stress/gc_refcell, non-GC rows | 2,410.43 M | 2,381.26 M (-1.2%) |
| tests/stress/conc_gc | 320-367 M | 302-339 M (thread spin varies run to run) |
| Garlic executable | 8,201,408 B | 8,164,544 B (-0.4%) |
| compiler executable | 23,184,776 B | 23,156,184 B (-0.1%) |
| hello, `x86_64-windows` | 132,608 B | 126,976 B (-4.2%) |

Outputs are identical. Cross builds of `examples/hello.ail` from Linux x86-64:
the Windows image keeps 3 `0f 05` byte pairs (was 28, Linux `syscall` arms);
the macOS image keeps 18 `svc #0x80` (was 28) and the ARM64 Linux image 17
`svc #0` (was 28), the other system's arms gone in each.

## Rejected alternatives

Options B and C above.

## Consequences

- Runtime code may test `target()` freely; the test costs nothing at run time.
- A new backend must pass its target code to `fold_target`.
