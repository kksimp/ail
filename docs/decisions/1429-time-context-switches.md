# 1429. `time.voluntary_switches` and `time.involuntary_switches`

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, time
- **Spec rules:** std.time.6
- **Issues:** ail#1801

## Context

ail#1801 asked for processor time (`time.cpu_ms`, std.time.5, already on main), a collector hint and pause counts (`std.gc`, ADR 1397, on main) and context-switch counts. ail-llm found 925 voluntary sleeps per token only with outside tools; a program should be able to print this itself.

## Decision

Two functions, `time.voluntary_switches() int?` and `time.involuntary_switches() int?`, from `getrusage(RUSAGE_SELF)` (`ru_nvcsw`, `ru_nivcsw`) on Linux and macOS, `none` on Windows, which has no such process count. `none` rather than 0 so a Windows program does not read "no switches". `clock` capability; recorded values under record and replay. Experimental.

## Rejected alternatives

- **One call returning a pair or a struct:** a new type for two numbers; the two names say which count is which.
- **`ctx_switches() int` as the sum:** hides the two causes, which point at different fixes (waiting versus competing for cores).
- **Zero on Windows:** a zero is a measurement; a missing count is `none`.
- **Per-thread counts (`RUSAGE_THREAD`):** Linux only, and the issue asks for the process.
