# 1876. Stop points by the work of a loop, not by its turns alone

- **Status:** Accepted
- **Date:** 2026-12-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 6 — Memory
- **Spec rules:** [mem.gc.2](../spec/06-memory.md)
- **Amends:** [ADR 1384](1384-loop-stop-points-for-the-collector.md)

## Context

A collection waits until every thread has reached a stop point. A loop of at most 4,096 turns has none, nor has the copy
that a loop with a bound known only at run time takes for a short run (ADR 1384). Both rules count turns and not what a turn does, so
a nest of two short loops, or a short loop that calls a function with loops, kept every other thread waiting for all of it:
43 ms for 2,000 by 2,000 turns and 76 ms for 3,000 calls of a function with 3,000 turns. A game sees that as a late frame.

## Decision

- `compiler/mir/gcpoll_nest.ail` weighs one turn of each loop: one per 16 instructions, the weight of the functions it calls,
  and turns times weight of the loops in it that have no stop point.
- A short loop with loops or calls inside (weight 4 or more) whose turns times weight pass 4,096 gets a stop point at the
  end of each turn. From the inside out, so in a nest it is the first loop whose work passes the limit, not the innermost one.
- A loop with a heavy call inside gets no copy without stop points.
- A recursive call and a call through a function value (or of C) count as 4,096: they may run anything.
- An innermost loop that calls nothing heavy stays as it was, whatever the size of its body.
- This holds for every program that may start threads, in both collector modes. `AIL_OPT_OFF=nestpoll` turns it off.

Not covered: recursion with no loop (6 ms for fib 32), a long call of the runtime or of C, and a long chain of calls without a
loop.

## Is a stop safe there?

A stop point saves the caller-saved registers, and the stack and registers are scanned conservatively, interior pointers
included, so a raw address in a register keeps its block. The pass runs after every pass that moves code, and the store
barriers (`lower_barrier.ail`) are placed after it and take a stop point as a call.
The runtime's own functions get no stop points, as before. In std, the modules with `unsafe` code or C calls were read for loops
that can gain one: they hold addresses of C memory, or of a list that is still in use. A half-built list with
pointers in it is no new case either, since making its elements already stops at allocations.

## Measured (cloud Linux x86-64, 4 cores)

Wait of a stop for one busy task, low-pause build, 18 stops each, ms:

| The task runs | Before, middle / longest | After |
|---|---|---|
| one long loop | 0.002 / 0.04 | 0.002 / 0.2 |
| 2,000 by 2,000 turns | 32 / 45 | 0.006 / 0.02 |
| 3,000 calls of a function with 3,000 turns | 64 / 76 | 0.01 / 0.03 |
| recursion with no loop (unchanged by this) | 5 / 8 | 4 / 9 |

- fannkuch, spectralnorm, mandelbrot, matmul, collatz and sieve of `tools/perfbench` compile to the same bytes. nbody and
  binarytrees differ and took -0.1% and +1.5%, where a copy of the same file differed by 2.7% and 0.9%.
- The compiler itself: 1.3% smaller, `ail check compiler/main.ail` 18.1 s to 17.7 s (best of 9, in turns; a copy of the same file 0.3% apart).
- The analysis takes 0.45 s of the 94 s that building the compiler takes (0.5%).

## Rejected alternatives

- **A stop point in every loop:** the innermost loops pay for it (ADR 1384: Clove 4% slower).
- **Counting a nest's turns alone:** misses loops that call.
- **A stop point before each recursive call:** 10% slower on a tree walk with a small function.
