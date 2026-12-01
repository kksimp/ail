# 1428. The fast cores on Linux and Windows are read; the pool stays whole there until a hybrid machine has timed it

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for a lane on performance and efficiency cores
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.26](../spec/11-concurrency.md)
- **Amends:** [ADR 1348](1348-par-region-cache-and-spin.md), [ADR 1327](1327-par-region-runners-caller-runs-chunks.md)

## Context

Issue #1648 asked for core classes. On main, Apple Silicon already has them: the default pool is the performance cores at
QoS 33 (ADR 1348), chunks come from a shared counter (ADR 1327), `task.set_threads` caps a scope (`conc.par.18`) and
`AIL_PAR_CLASSES=1` learns a count a site (`conc.par.23`). On an M2, 4 workers peak for ail-llm decode and more cost time. Linux
and Windows read no core classes, so hybrid Intel (12th generation on) and Arm Linux treated every CPU alike.

## Decision

- Linux reads `cpu_core/cpus` and `cpu_atom/cpus` (Intel), else each `cpu_capacity` (Arm, fast = at least half the highest);
  Windows reads the efficiency class of each CPU set (`GetSystemCpuSetInformation`). The count feeds `P_PCORES`, so
  `AIL_PAR_CLASSES=1` tries it as a worker count and `AIL_PAR_LOG` reports it. Code: `compiler/rt/native/cores.ail`.
- **The default pool does not change** on these systems. The M2 result (fewer workers is faster) came from memory-bound
  decode with Apple's efficiency cores; on Intel the efficiency cores add real throughput to compute-bound loops, and no hybrid
  Intel, Arm Linux or Windows machine is available to time it. Shrinking the pool unmeasured could lose speed (ADR 0076:
  speed outranks tokens; no speed loss is the rule).
- `AIL_CPU_SYSFS` roots the Linux reads so the gate can test the reading on made-up trees (`tools/par-cores/run.sh`,
  gate suite `par_cores`).

## Cost on equal cores

Four system calls at the first parallel region (one failed `open` on x86). A 2 ms program measured 2.09 and 2.10 ms with and
without (300 runs, noise 5%).

## Rejected

- Shrinking the pool to the fast cores on every OS now: unmeasured on the machines it would change.
- Pinning workers with `sched_setaffinity` or Windows CPU sets: a pinned worker cannot move off a busy core, and the counter
  already keeps a slow core from holding a region open.
- CPUID leaf 0x1A: the kernel's `cpu_core` list gives the same answer without a privileged-looking instruction path in the runtime.

## Open

Time the default pool against the fast-core count on a hybrid Intel or Windows machine, then decide the default per OS.
