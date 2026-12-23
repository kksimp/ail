# 1697. The compiler's wider heap goal stops at 1 GiB of room

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)). No syntax and no setting
- **Topic:** Native heap and collector; compile memory
- **Spec rules:** [mem.gc.5](../spec/06-memory.md)
- **Amends:** [ADR 1226](1226-compiler-wider-heap-goal.md) (five times live for the compiler)

## Context

ADR 1226 lets the toolchain's own compiler allocate up to five times its live bytes between collections, so its heap
peaks near six times what is live. That suits an edit loop's build, with some tens of MB live. A large program has
hundreds: Ail-LLM (about 580 MB live at the peak) built in 3.6 GB, and a machine with 8 GB swaps
(kksimp/ail#2896).

## Decision

For the compiler the goal is at most 1 GiB, or twice the live bytes where that is more. Up to about 205 MB live nothing
changes. Above that the multiple falls from five to two, which it reaches at 512 MB.

## Options considered

Ail-LLM on Linux x86-64, 4 cores, the three built side by side, with the late passes already run one function at a time
(about 380 MB live at the peak); the executables are the same bytes:

| Room | Build | Peak |
|---|---|---|
| no limit (ADR 1226) | 103.2 s | 2,630 MB |
| 1,600 MiB | 104.0 s | 2,326 MB |
| **1,000 MiB** | 114.1 s | 1,782 MB |

- **640 MiB:** rejected. In a separate run it peaked at 1,744 MB, no better than 1,000 MiB, and took about a third
  longer than no limit.
- **Helper threads for the compiler's collections with twice the live bytes for all sizes:** rejected. Once the pool
  runs, sweeps are no longer lazy and allocation takes the threaded path: 143 s against 103 s.
- **A setting:** rejected, as in ADR 1187.

## Consequences

- With the two compiler changes of the same pull request, which remove needless copies and hold one function at a time in
  its longest form, the Ail-LLM build goes from 168 s and 3,653 MB to 146 s and 1,829 MB (medians of 5 pairs, old and
  new side by side on a shared machine).
- `ail check` on Ail-LLM, the same compiler, peaks at 1,477 MB instead of 2,550 MB in the same time.
- As with ADR 1226, the shipped CLI has it from the first seed cut after it lands.
