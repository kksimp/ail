# 1444. `time.mono_ns` costs a few instructions and `time.sleep_ms` does not hold a worker

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 21 — Standard library; 12 — Concurrency
- **Rules:** no new rule; implements `std.time.3` cheaply and `conc.task.2` for `sleep_ms`
- **Issue:** #2000, #1996

## Context

`time.mono_ns()` scanned the environment for `AIL_STUBS` on every call (98% of its instructions), made a
raw system call and allocated 16 bytes. `time.sleep_ms` in a pool worker slept the OS thread without telling
the pool, so 16 tasks sleeping 30 ms took four rounds on four cores, against `conc.task.2`.

## Decision

- The environment of a process does not change, so `stub_path` remembers per thread (in the thread's scratch
  area) that it holds no `AIL_STUBS`. A test run still scans once and reads its table as before.
- The monotonic clock writes its timespec in the thread's scratch area instead of allocating.
- `time_sleep_ms` calls `wait_enter`/`wait_leave` on a pool worker, as a network wait does (`native.task.2`).

## Rejected alternatives

- A global slot for the stub flag: needs a slot from the integrator for a per-thread cache that costs the same.
- The vDSO clock now: the runtime has no primitive to call a C-ABI pointer; that is a backend change on both
  architectures. Left as a follow-up.

## Consequences

1M `mono_ns` calls: 627 to 145 ns each. 16 tasks of an 80 ms sleep on 4 cores: 321 to 80 ms.
