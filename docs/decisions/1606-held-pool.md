# 1606. Held pool: the workers stay with the main thread's regions

- **Status:** Accepted (provisional number; the integrator assigns the final one)
- **Date:** 2026-12-18
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Concurrency runtime
- **Spec rules:** conc.par.30

## Context

A model runner's decode step is about 100 `par` regions (a 1.5B model: ~117 a token) with short serial
work between them. Each region allocates a runner record per worker it queues, joins the spinners through
`P_JOIN` (conc.par.22), and hands out its chunks first come, first served, so which rows a worker runs
changes from token to token. The plan for the model runner asked for a region that lasts a whole step:
workers enter once, run phase after phase, and keep the same share of every matrix.

Measured on a 4-vCPU cloud x86-64 box (ail-llm, 1.5B Q4_K_M, `--act 8`, 4 threads, `perf` per thread):
the kernels take the same processor time at 1 and 4 threads; the main thread spends 12.5% outside regions
(joining outputs, attention of a short context, packing inputs, KV pushes, norms) and ~7% waiting for the
last chunk of a region; the workers spin ~20-23%. Decode scales 2.8-3.1x from 1 to 4 threads, where pure
arithmetic on this box scales 3.4-3.7x.

## Decision

`task.hold(true)`, called on the main thread, keeps the default pool's workers with that thread's regions
until `task.hold(false)` (conc.par.30). A region started meanwhile is not queued: its chunks (four a
thread) go out in fixed blocks, the first to the main thread and block `k + 1` to worker `k`, so worker `k`
runs the same rows every token; a thread that ends its block takes the chunks no thread has started (a
claim word per chunk), the main thread in order, so a trap is still reported as the first in order. No
runner record, queue, lock or wake: held workers watch one word (`P_HGEN`), give their core away once in
256 looks after 50 us and sleep on that word after 1 ms. A queued task, a collection and a lowered cap
take a held worker out of the hold as without it. `AIL_HOLD=0` turns it off for timing in one binary.

The phased region of the plan (`par.phases`: one function of phase and worker, barriers between) needs
function values with shared writes that conc.par.2-4 cannot check; a hold gives the same execution (each
region is a phase, the end of a region the barrier, serial work between them the serial phases on the
main thread) to every existing `par for`, with no change to the language's loops and no result that can
differ.

Measured (same binary, `AIL_HOLD=0` against on, interleaved, medians): 1.5B Q4_K_M 28.2 -> 28.65 tok/s
(6 rounds), 1B Q4_K_M 34.9 -> 35.8 (4 rounds); `AIL_POOL=step` 28.4 / 36.3 on the same runs. Same tokens
exact and `--act 8`, ail-llm `samebits` green. The hold removes the per-region queueing, not the serial
work or the spread of chunk times, which is where the rest of the gap is; it is the base for running that
serial work in the region (each worker a slice) without a wake per region. Mac not measured.

Amended 2026-12-23 (hold_fast.ail; the rule does not change). A hybrid model's token is about 155 regions
of 20 to 70 us, so what a region costs besides its chunks shows. The first form made a task record a chunk on
the main thread and touched four contended words a chunk. Now each thread claims its block's chunks from a
word of its own, runs them with its own record and counts them as ended once a block, as at a spin
barrier; where a region has at most one chunk a thread, a thread that is done waits a moment before it
takes another's. A region of 4 chunks of 1.6 us on 4 threads: 6.0 -> 4.6 us (a C spin barrier on the same
box: 2.4 us with 1.4 us of work).

Amended 2026-12-28 (the rule does not change; it was not kept). A held worker that had slept took no queued
task: it slept on `P_HGEN` and was not counted idle, so who queued a task woke nobody and saw the pool full.
All tasks queued during a hold went to the one worker that is not held, each after the one before it had
ended. A held worker now sleeps on the pool's own word, counted idle, and a region that finds one asleep
wakes that word. Rejected: a second wake of `P_HGEN` for each queued task, which leaves the count of idle
workers wrong for the regions and tasks that go by it.

## Rejected alternatives

- **`par.phases(n, f)`, a region of function phases with a barrier.** A new form whose writes the checker
  cannot prove independent; every caller would restructure its step. The hold gets the same schedule
  from plain `par for` loops.
- **Fixed blocks for every region.** Without a hold the workers are not known to be awake; a worker that
  sleeps would leave its block to the stealers and the region would wait for a wake.
- **Exactly one chunk a thread.** No chunk to take from a slow thread; four a thread cost nothing measurable
  (ail-llm at 4, 8 and 16 tasks a region: level).
- **Spinning without a sleep.** A program that holds and then waits on input would burn its cores.
