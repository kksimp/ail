# 1667. An open signal channel doesn't keep a select waiting

- **Status:** Accepted
- **Date:** 2026-12-21
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.select.1, conc.select.5](../spec/11-concurrency.md)
- **Amends:** [ADR 0427](0427-task-select.md), [ADR 1102](1102-select-statement.md), [ADR 1011](1011-os-signals.md)

## Context

A loop that reads a child's `out` and `err` until `task.select` gives `none` never ended once an `os.signals` channel was
added to the list (kksimp/ail#2854): `none` came only when every channel was closed, and a signal channel closes only
when the program closes it. The loop had no way to tell that the child was done.

The runtime had a second fault in the same place. A select with a channel fed from outside slept on the first such
channel alone, so a signal, a second child's line or an ordinary channel's value went unseen until the first child wrote
something or ended.

## Decision

1. In `task.select` and in the `select` statement, an open signal channel doesn't count as open when another channel is
   received from as well: `none`, or the `closed` arm, comes once every other channel is closed and empty and no signal
   waits. A select on signal channels alone waits as before.
2. A select looks at all its channels fed from outside. With one source it sleeps until that source has something. With
   more it sleeps on one of them in slices of 1 ms growing to at most 20 ms (100 ms when only a signal is beside it) and
   looks at the others between slices. Beside only signals or an `fs.watch`, an ordinary channel's change wakes the
   select at once.

## Rejected alternatives

- **Keep the rule and document a workaround:** the program would need a second task or a poll of `try_recv` to say the
  most common use of a signal beside work.
- **The same for `fs.watch` channels:** a watch is often the work itself, so ending the loop would lose changes.
- **A new argument or arm that marks a channel as not counting:** new surface for one case that has one sensible answer.
- **One system wait over pipes, signals and channels (`epoll` with `eventfd`):** three different host implementations for
  at most 20 ms of delay; it can replace the slices later without changing the rule.
