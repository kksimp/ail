# 1351. Loops are stop points for the collector

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); number provisional until the integrator assigns it
- **Topic:** 6 — Memory
- **Spec rules:** [mem.gc.2](../spec/06-memory.md)
- **Relates to:** [ADR 0563](0563-conservative-mark-sweep-collector.md), [ADR 0944](0944-parallel-gc-marking.md), [ADR 1187](1187-heap-goal-and-page-return.md), issue #1732

## Context

`rt.gc_stop_world` asks every other thread to park and waits until each has. A thread parked only at an allocation, a lock
wait or a task wait, so a pooled iteration in a loop that neither allocates nor calls the runtime kept the collecting thread
waiting (spinning in `yield_cpu`) until the loop ended. A `par for` whose iterations each build a big model and then run a long
update loop ran them one after another: Clove's max mode at 4 threads took 11 to 15 s on 16 MB of ELF files against 11.0 s at
v0.2.0, and the repro of #1732 (four 100 M-step loops over a 32 MB table) did not scale at all. Collections start more often
since the heap goal tracks the live data (ADR 1187), so the stall grew.

## Decision

- In a program that links the task runtime, a pass that runs after every other MIR pass (`compiler/mir/gcpoll.ail`) puts a
  stop point at the end of each block that jumps back to a loop header in program code (not in `rt.` functions).
- The stop point is a call of `rt.gc_poll` that the code generators emit as `cmp [globals + 8 * GC_REQ], 0; jne cold`
  (x86-64) or `adr; ldr; cbnz` (ARM64). The cold path, at the end of the function, saves the caller-saved registers in use,
  calls `rt.gc_poll` and jumps back, as a full `push` does; the register allocator does not count it as a call
  (`codegen.is_poll`), so no value leaves a register for it and the loop header keeps the compare and branch that the code
  generators rotate.
- A counted loop (`p` from a constant or a guarded start, +1 per turn, `p < hi`) whose bound is a constant of at most 4,096
  gets none: its turns are bounded, and the loop around it stops. This keeps the per-bit and per-model loops of a
  context-mixing coder free of the check.
- `AIL_OPT_OFF=gcpoll` builds without stop points, for measuring.

## Measured (Linux x86-64, 4 vCPU cloud container, noisy)

| | before (main + #1731) | after | v0.2.0 |
|---|---:|---:|---:|
| #1732 repro, 4 threads | 2.7-3.2 s | 1.2-1.5 s | |
| Clove max, 16 MB ELF, 4 threads | 11.0-15.4 s | 10.4-10.7 s | 11.0 s |
| Clove max, 16 MB logs, 4 threads | 8.6-11.2 s | 9.0 s | 8.9-9.5 s |
| Clove max, 16 MB logs, 1 thread | 31.7-32.3 s | 32.3 s | 31.3-32.7 s |

Archives are byte-identical across the three builds and thread counts. Before the short-loop rule, Clove max at 1 thread was
about 4% slower.

## Rejected alternatives

- **A check in the loop header.** The header stopped being a compare and branch, so the code generators no longer rotated
  the loop, and the call made every value live across the loop take a callee-saved register or a stack slot.
- **An ordinary call on the slow path.** Same register cost as above.
- **Signals (or `SuspendThread`) to stop a thread wherever it is.** No cost in loops, but a handler per OS, a red zone and
  register file to scan from the signal frame, and Windows' suspend API; much more runtime code for a check that costs one
  fused compare and branch.
- **A futex wait instead of `yield_cpu` in `gc_stop_world`.** With stop points the wait is short, so the spin no longer
  burns a core for a whole iteration; left as is.
