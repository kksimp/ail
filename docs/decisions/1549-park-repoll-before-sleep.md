# 1549. A task alone on its worker polls its descriptors again before it parks

- **Status:** Accepted
- **Date:** 2026-12-07
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the coordinator's call of 2026-12-07 to close the
  4-connection server gap in `tools/perfbench/latency`
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.task.13](../spec/11-concurrency.md) (unchanged: results and order are the same; only timing changes)
- **Relates to:** [ADR 1516](1516-tasks-park-on-their-worker.md) (parked tasks), [ADR 1541](1541-low-pause-collector.md), [ADR 1548](1548-pool-workers-stay-awake.md)

## Context

`srvlat` (one task per connection, 8-byte request, 8-byte reply) with 4 connections and 4 workers ran at p50 ~8 us in some
runs and ~40 us in others, with either collector. C, with a thread per connection and a blocking read, held 6 us. A build
that counted parks showed the slow runs were the ones where most reads found no data: ~120,000 parks for 200,000 requests,
against ~14,000 in fast runs. Each park costs a poll, an `epoll_ctl`, a sleep in the worker's readiness set, a wake on
another CPU, and the stack copied out and back. On a cloud host the sleep and wake alone cost tens of microseconds.

## Decision

In `park_poll`, a task that is all its worker has (`park_alone`: no other task parked on the worker, none queued in the
pool, no collection asked for) polls its descriptors again, without sleeping, for up to `PARK_SPIN_NS` (25 us) before it
parks. 25 us is about the cost of the sleep and wake it saves, so it spends at most about twice the best case. A worker
with other tasks parks at once, as before, so a server with many connections per worker is unchanged.

Measured on a 4-core cloud x86-64 host, 400,000 requests, 4 connections, 8 interleaved runs, medians (C: 1.84 s, p99 48 us):

| Build | Wall before | Wall after | p99 before | p99 after | p50 runs over 30 us |
|---|---|---|---|---|---|
| default collector | 2.82 s | 1.92 s | 132 us | 91 us | 1 of 8 -> 1 of 8 |
| low-pause collector | 4.65 s | 2.34 s | 201 us | 103 us | 2 of 8 -> 0 of 8 |

With 1 connection, p50 41 -> 24 us (C 39 us). The cost is up to 25 us of one core per park when the reply does not come
in time.

## Rejected alternatives

- **No re-poll; fewer system calls per park.** It would cut the park's own cost but not the sleep and wake, which is most of it.
- **Re-poll while other tasks are parked on the worker.** Their replies would wait up to 25 us behind the spin.
- **A longer spin (Linux `busy_poll` uses 50 us).** More idle CPU for replies that come later than a sleep and wake would cost.
