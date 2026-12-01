# 1401. `task.limit_alloc`: a per-task allocation budget that traps the task

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asks 2 of kksimp/ail#1742. Asks 1 and 3 had landed (`wait() else` gets `Trapped`; `task.stack_left`, ADR 1374)
- **Topic:** 6 — Memory, 11 — Concurrency
- **Spec rules:** run.limit.7 (new)
- **Relates to:** [ADR 0599](0599-native-threads-and-task-pool.md), [ADR 0726](0726-native-memory-limit.md), [ADR 1374](1374-map-set-clear-str-starts-with-at-regex-at-stack-left.md)

## Context

A program that runs untrusted or unbounded work (a page's script in a browser, a decoder fed from the network) wants
"run this, and if it blows up, give me an error". Index traps and stack overflow in a spawned task already reach
`t.wait() else` as `Trapped`. A memory spike did not: `--max-memory` is a process-wide cap that ends the process, and
only the cap's own exhaustion stops the run.

## Decision

`task.limit_alloc(bytes)` called by a task sets its budget. The allocator charges the bytes it hands the task
(`heap_account`: cache refills and large blocks, under the allocator's lock, a few arithmetic instructions on a
path that already takes the lock). A spent budget is acted on at the next slow-path allocation, before the lock is
taken (`budget_check`): the task traps with `trap[run.limit.7]` through the existing task trap, so its outcome is
`Trapped`, other tasks go on, and the dead task's memory is garbage. Nothing is added to the allocator's fast paths.

The limit counts allocation, not live memory: it bounds how much a task can take from the allocator, which stops a
runaway loop and a single huge request, but not a task that retains little and allocates much within the budget.
Chunks of a `par for` and tasks the task starts are not charged. The main task cannot have a budget.

This also fixes the message of a runtime trap in a task, which had no `L:C:` before `trap[` and printed two stray
bytes in `Trapped.message`.

## Rejected alternatives

- **A spawn form with options** (`spawn(limit: n) f()`): new syntax needs the designer's approval; a call inside the
  task needs none and reads the same.
- **Live-byte accounting.** It needs a per-task heap or a mark pass per check; far more cost for a stricter bound.
- **Trapping in `heap_account`.** The allocator's lock is held and a trap allocates its message; the check sits before the lock.
- **Making `--max-memory` trap only the task that crossed it.** The cap is process-wide; which task crosses it is luck.
- **Containing the system's refusal to give memory (`fail(1, ...)`).** The allocator's state is not consistent there;
  a budget under the machine's memory is the way to stay clear of it.

## Not done

Nothing measured on macOS or Windows (the code is the same on all targets); a Mac run of `task_alloc_limit` is queued
through the coordinator. A cost measurement of the refill path: `tools/perfbench` allocation-heavy twin, before and after, is in the PR.
