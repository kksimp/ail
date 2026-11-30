# 1402. `std.pick`: the fastest of several equal forms, chosen at run time

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for non-syntax calls to be made (2026-11-30).
- **Topic:** 17 — Standard library, 11 — Concurrency
- **Spec rules:** [std.pick.1 to std.pick.4](../spec/std-pick.md)

## Context

[#1640](https://github.com/kksimp/ail/issues/1640): programs hold constants found by timing on one machine (chunk
sizes, row counts, a threshold between a CPU and a GPU kernel) that are wrong on the next. The forms they choose between
give the same result, so choosing at run time is unobservable (`conc.par.1`). `conc.par.21` already does this for one
choice, the pool or in order.

## Decision

- A library form: `pick.picker(n)` makes a `Picker`, `p.run([f, g])` calls one of the forms. No syntax change, no
  attribute. The picker is the site: the program holds it as it holds a `Breaker`, so there is no global table and no
  site key to collide.
- Policy, as `conc.par.21`: time each form twice in the first rounds, keep the mean of the last two runs, call the
  fastest, time all again every 512 runs. Ties go to the first form, so `--deterministic` (where time does not pass)
  always runs form 0.
- Pure AIL, in `std/pick/pick.ail`: a `Mutex[List[int]]` holds the state; registration lines only.
- Equality of the forms is the program's to state and `ail test` to check; the picker adds no checker.

## Rejected alternatives

- **`@same_as(reference)` attribute:** new syntax, and the designer holds syntax. A library form gives the same choice.
- **A compiler-made variant table for worker count, unroll and ISA level (#1640 item 1):** needs measured Mac and
  hybrid-core data before it can pick better than today's fixed rules; kept open on the issue.
- **A process-wide table keyed by a site string:** two modules can pick the same string; global state for no gain.
- **Run both and compare (a checked mode) in the picker:** needs an equality bound on the result type and doubles the
  work; `ail test` already compares pure functions on generated inputs (`test.oracle.1`).
