# 1874. `gc.hint()` starts a low-pause collection and does not wait for it

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** `mem.gc.8`
- **Builds on:** [ADR 1397](1397-std-gc-hint-and-stats.md) (`gc.hint()`), [ADR 1541](1541-low-pause-collector.md) (low-pause collector)

## Context

`gc.hint()` did one whole collection in one stop in every build. In a program built with `--gc low-pause` that is the
longest stop it has: 23 to 45 ms at 0.7 GB live on 4 shared x86-64 cores, where the collections the goal starts stop the
program for hundredths of a millisecond. During a mark that was running a hint ended it, marking what was left in the stop.
A game that calls it once a frame while a page is open, as the rule invites it to, got that stop with the page on screen.

## Decision

In a low-pause build a hint past half of the goal starts a mark, the same that the goal starts (`gc_inc_start`), and
returns `true` at once. While a mark runs, or the sweep of the last one still owes pages, it does nothing and returns
`false`: either would have to end in the stop first. `hinted` in `gc.stats()` counts the hint when the mark starts and
`collections` when it ends, so for that time `hinted` may be one ahead. The whole collection stays where the heap checks
or the leak report need every mark at once, and in the default collector.

No signature or name changes, and a program built without `--gc low-pause` behaves as before.

## Measured

Cloud x86-64, 0.7 GB live, 500 frames, a hint every frame; milliseconds, 3 runs each.

| | Longest frame | 99th frame | Middle frame | Peak memory |
|---|---|---|---|---|
| before | 23.4-25.5 | 1.5-1.8 | 0.71-0.74 | 1,012 MB |
| after | 2.3-4.5 | 1.8-2.1 | 0.72-0.73 | 911-969 MB |

## Verification

`tests/stress/gc_lowpause_hint.ail`: three threads hint at varying moments, move values between cells, lists and maps
and check them. Each fault below was planted in turn (cloud x86-64, `AIL_GC_VERIFY=snapshot-poison`, 8 runs each;
unchanged runtime: 0 of 8 failed):

| Planted fault | Runs that failed |
|---|---|
| The hint starts a mark while one runs | 8 of 8 |
| The hint does not take the allocation lock | 8 of 8 |
| The hint starts a mark while pages are still to be swept | 4 of 8 |
| The start skips the other threads' stacks | 8 of 8 |
| The allocating threads sweep into the range a worker has in hand (ADR 1765) | 8 of 8 |

## Rejected alternatives

- **Leave the hint a whole collection, for loading screens:** the program cannot tell which build it is in, and one that asked
  for short stops should not get its longest one from a call that means "now is cheap".
- **A second function for each meaning:** two names for one question, and the default collector has only one answer.
- **A hint during a mark pays a slice of it:** the idle workers and the allocating threads finish it on their schedule; a
  call that costs a millisecond while there is nothing to decide surprises.
