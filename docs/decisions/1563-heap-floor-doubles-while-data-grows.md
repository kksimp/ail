# 1563. Heap goal: the floor doubles while most of each cycle's allocation survives

- **Status:** Accepted
- **Date:** 2026-12-12
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 06 — Memory
- **Spec rules:** mem.gc.5 (amended), mem.gc.9 (`gc.tune(0, …)` behaviour made explicit in the runtime)
- **Amends:** [ADR 1187](1187-heap-goal-and-page-return.md) (the floor widens without a trial in a growth phase)
- **Issue:** kksimp/ail#1974 (GC share of Garlic page loads)

## Context

The heap goal (ADR 1187) starts at a 4 MiB floor and widens only while collecting takes over 6% of recent
run time, and on a heap under 48 MiB each widening is a trial judged over a window of at least 10 ms and
three collections. A program that is building its data (a browser loading a page, a parser, a loader)
grows its live set at every cycle, so each collection marks mostly survivors and frees little, and the
trial machinery reacts several collections late. On the frozen Wikipedia "Garlic" page (Garlic with
kksimp/garlic#40) the live heap grows from 3 to 43 MiB over 17 collections; a fixed 24-32 MiB floor
gives 7-9 collections and the load is about 10% faster.

Separately, `gc.tune(0, g)` after `gc.tune(N, g)` cleared the program's least but left the threshold the
least had set, so the next collection still waited for up to N MiB. tests/native/run/gc_tune.ail
(`again >= 1`) depended on how much the earlier phase had allocated and failed in a loaded nativex run.

## Decision

1. After each collection, when the weighed live bytes grew by more than half of the bytes allocated in
   the cycle, the floor doubles at once, with no trial, still capped at 32 MiB times the threads a
   collection holds (`hg_grow`, heap_goal.ail). Two heap state words hold the last weighed live bytes
   (493, `HG_PLIVE`) and the cycle's allocated bytes (494, `HG_CYC`, set in `hg_begin`). The floor still
   narrows when the share of time collecting falls, as before. With threads the allocations are not
   counted, so the rule does not fire there; a program's own `AIL_GC_GOAL_MB` still replaces the floor.
2. `gc.tune(0, …)` after a non-zero least lowers the threshold at once to the adaptive goal
   (`live / 4 * slack`, at least the floor), the same way a non-zero least takes effect at once.

## Options considered

### Option A — double the floor on survival (chosen)
- **Pros:** reacts at the first collection of a growth phase; deterministic (bytes, not the clock);
  no effect on steady-state programs, whose live bytes do not grow; the cap is the one ADR 1187 already
  allows.
- **Cons:** a program whose live set grows steadily keeps up to 32 MiB more free heap than before
  (Garlic: peak RSS 51 -> 54 MB).

### Option B — a larger starting floor (e.g. 16 or 32 MiB)
- **Rejected:** every small program would hold that much more memory; ADR 1187 lowered it to 4 MiB on
  purpose.

### Option C — widen the slack instead of the floor
- **Rejected:** the slack multiplies the live bytes, so a large heap that grows would keep a large goal
  for good; the floor is bounded.

### Option D — shorten the trial window
- **Rejected:** the window guards against clock noise; a byte-based rule needs no window.

## Measurements (cloud x86-64, main 24da33fc)

| program | main | this change |
|---|---:|---:|
| Garlic wiki page, default settings (garlic#40 applied): collections | 17 | 13 |
| same, callgrind instructions | 2,308.5 M (bytes_find PR not applied) | 1,938.5 M with #2565; mark 379.6 -> 219.4 M (-42%) |
| same, wall (5 runs) | 250-272 ms | 221-237 ms |
| same, peak RSS | 51 MB | 54 MB |
| `ail check compiler/main.ail` (CLI built with each runtime) | 35 collections, 12.4-12.6 s, 2,573 MB | 35, 12.4-12.9 s, 2,573 MB |
| gc_churn / gc_refcell / gc_heap / gc_tree instructions | 244.4 / 2,540.1 / 8,125.9 / 657.4 M | 244.4 / 2,540.1 / 8,132.4 / 630.3 M |
| same, peak RSS | 16 / 12 / 924 / 144 MB | 16 / 12 / 924 / 145 MB |
| tools/perfbench/programs (all): collections and RSS | — | same, except regex_scan 62 -> 67 collections (time-driven trials), RSS equal |

gc_tune.ail: `again` was 12 on main (the 512 MiB least ran out midway) and is 13 now, at once; 24 runs of
it next to two gc_heap processes and 8 copies of itself passed on both.

## Consequences

- Programs that build a large structure collect less often while they build it.
- The floor can sit at up to 32 MiB (x threads) after a growth phase until the time share narrows it.
