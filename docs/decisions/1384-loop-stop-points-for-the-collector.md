# 1384. Loops are stop points for the collector

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); number provisional until the integrator assigns it
- **Topic:** 6 — Memory
- **Spec rules:** [mem.gc.2](../spec/06-memory.md)
- **Relates to:** [ADR 0563](0563-conservative-mark-sweep-collector.md), [ADR 0944](0944-parallel-gc-marking.md), [ADR 1187](1187-heap-goal-and-page-return.md), issue #1732; amended by [ADR 1876](1876-stop-points-by-work.md)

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

### Amended 2026-12-05: short runs (decided by AI, delegated)

- A loop whose header tests something else but which leaves, on a block every turn passes, unless `p < n` for a constant
  `n` of at most 4,096 and a counter `p` from a constant of at least 0, +1 per turn (`while cand >= 0 and chain < 32`), gets
  none either.
- An innermost counted loop whose bound is not a constant (`for i in 0..r`, `while i < j`) gets a copy without stop points
  (`compiler/mir/gcpoll_short.ail`). Before the loop, once per entry, `0 <= start` and `bound - start <= 4096` choose the
  copy; a longer run takes the loop with stop points. The loop needs one block before it that only jumps in, no inner loop,
  at most 16 blocks and one exit block; the values it defines that later code reads become parameters of that block. A
  short run's turns are bounded as in the constant case, so mem.gc.2 now speaks of runs.
- A longer run of such a loop with one counter, which the header compares with the bound, takes a second copy in chunks:
  a block before it sets `lim` to the bound, or to `p + 4096` when more than 4,096 turns are left, the copy's header
  tests `p < lim`, and its exit goes back to that block while `p < bound`. The stop point is on that way back, once per
  chunk. A start that may be negative or a step that is a value below 1 takes the loop as it was.
- `AIL_OPT_OFF=pollcopy` turns the copy off.

Instructions (callgrind, x86-64): fannkuch(9) 167.2 M to 153.9 M (-8%: its swap and advance loops run 9 to 12 turns),
matmul 147.7 M to 123.7 M, spectralnorm 43.0 M to 40.6 M, lzr -0.5% (the short-exit rule another -0.2%); no program of the thirteen in `tools/perfbench` grows.
With the chunks sieve 84.8 M to 74.8 M (its marking loop `while j < n` with `j += i`), fannkuch another -1.2%, mandelbrot
-0.7%. Without any stop point fannkuch is 137.0 M; the rest is its flips loop (`while k != 0`), which has no counter to
bound.

Rejected: **a stop point every 4,096 turns** (`test counter, 4095` before the compare of the request word). No wall-time
gain, and the extra live value cost collatz 4.7% and matmul 5.5%.

### Amended 2026-12-16: one stop point per four turns of a small loop (decided by AI, delegated)

A loop with no counter still paid one look at the request word on every turn (`while n != 1` in collatz, `while r != 1`
in fannkuch). `compiler/mir/gcpoll_short.ail` (`poll_unroll`) now copies an innermost loop that would keep a stop point
on every turn four times in a row: each copy keeps its own exit test and checks, in order, and only the last copy's back
edges carry the stop point. The wait a collection sees grows from one turn to four of a body of at most 16 instructions
(constants not counted) in at most 10 blocks, far below the 4,096 turns a counted loop already has. Only a function of at
most 80 instructions is taken (the exits pass the loop's values to the code after it, and in fannkuch's large main
function that cost spills: +3% instructions, +5% time), and a loop with a call, a stack object or a vector operation is
left alone. `AIL_OPT_OFF=pollunroll` turns it off. Test `tests/cases/gc_loop_poll_unroll.ail`.

Measured (Linux x86-64 cloud container, collatz 3,000,000): 0.225 s to 0.208 s, the build with no stop points at all
0.189 s; instructions for 300,000: 781 M to 630 M. fannkuch, sieve and spectralnorm unchanged (their loops that keep a
stop point have a counter, a call or a body too large). Rejected: **eight copies** (0.203 s, 2% more for twice the code)
and **unrolling in every function** (fannkuch +5%).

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
