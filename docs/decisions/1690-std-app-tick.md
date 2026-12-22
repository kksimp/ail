# 1690. `std.app`: timed `tick` events

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.52`, `std.app.12` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0861](0861-std-app-inbox.md)

## Context

An app that animates starts a task in `attach` that sleeps and posts `external` events (kksimp/ail#2904).
Each app writes that task again. It has to be told when to stop, and when `update` is slower than the
interval, its events pile up in the inbox.

## Decision

1. `App.tick_ms(self) int`, 0 by default, is asked after each `update`, like the other requests of an app.
2. There is no task. `run` waits for its next event only until the tick is due (`recv_for`), so ticks
   cannot pile up, and stopping is asking for 0.
3. `dx` is the seconds since the last tick. Missed ticks are skipped and `dx` covers them.
4. After a tick, waiting events go first. Without this, an app slower than its interval would never see
   `close`.
5. A new kind, `EventKind.Tick`, as the issue asks. An app that matches every kind with no `_` arm
   and no `Tick` arm stops building; the error names `Tick` and its fix adds a `_` arm
   (expr.match.2, [ADR 1666](1666-app-event-kinds-grow.md)).
6. `run` reads the monotonic clock, so `run` and `run_host` gain the effect `clock`. A package whose
   `caps` list has `app` but not `clock` must add it. `ail new` already lists `clock`.

## Rejected alternatives

- **An `external` event with a reserved id.** It breaks no `match`, but `external` belongs to the app's own
  tasks, and an app could already use any id we reserve.
- **A timer in the host.** Three implementations and a line each way per tick, for something the
  program can do by itself.
- **A timer task in `std.app`.** It needs a message to stop or retime it, and its ticks queue up
  behind a slow `update`.
- **Counting `tick_ms` as the time that passed**, to avoid the clock. An animation would slow down
  whenever the app is busy.

## Consequences

The hosts and the protocol do not change. An app that leaves `tick_ms` alone waits as before.
