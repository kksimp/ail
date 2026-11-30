# 1393. Short temporaries outrank long idle values when a register is spilled

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Builds on:** [ADR 0622](0622-loop-starts-steps-and-index-spans.md) (use weights), [ADR 0386](0386-linear-scan-register-allocation.md)

## Context

Issue #1824: in straight-line code under register pressure the x86-64 allocator
sent a value used once, right after it was made, to a stack slot (store, then reload on
the next instruction), which frees no register. `Scan.cost` boosted a short interval
only when it lay in a loop of the function, so the straight-line part of a
per-bit function lost to values with a larger use count that were idle across the
whole region.

## Decision

`Scan.cost` gives the factor 8 to every interval of at most 64 positions, in a loop or not.
Registers go to the short intervals, and the long ones are the victims. No
behaviour changes, only where values live.

## Measured (x86-64, cloud container)

The issue's function: stack references 30 to 18. See the pull request for the
benchmark table.

## Rejected alternatives

- **Sharing the location of a widened read** (the first wish of the issue): the zero
  extension is already done by the load; it is a separate change in the code
  generator and was not needed for the measured gain.
- **A density cost for all intervals:** a larger change to every function for the same case.
