# 1650. `task.whole_rounds(n)`: task counts the pool runs in whole rounds

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 11 — Concurrency
- **Spec rules:** `conc.par.29` ([11-concurrency.md](../spec/11-concurrency.md))

## Context

A program that cuts its own work into tasks (rows of a matrix product, tokens of a pass) picks a
count, and `conc.par.17` then splits that `par for` into at most four chunks a worker of
`ceil(n / chunks)` iterations. A count that does not land on equal chunks in a multiple of the
workers leaves workers idle for the last round: 18 tasks on 4 workers are 6 chunks of 3, two
rounds with the second half empty. ail-llm (kksimp/Ail-LLM, `gk_rounds` in src/llm/gq.ail,
PR 413) rounds its row-part counts to whole rounds for this: GPT-2 qkv 18 to 16 tasks, +3%
prompt speed on 4 threads, same bits. The rule depends on the pool's chunking, which only the
runtime owns, so a copy in a program goes stale when the chunking changes (AIL PR 2723 changed
it once already).

## Decision

`task.whole_rounds(n int) int` (`conc.par.29`, experimental) returns the count nearest `n`, the
larger first at each distance, whose `par for` on all `task.threads()` workers makes chunks of one
size, as many as a multiple of the workers; `n` when `n` is no more than the workers or the pool
has one thread. The runtime body (`compiler/rt/native/rounds.ail`) uses the same chunk rule as
`par_start_in`, so the two change together.

## Rejected alternatives

- **Leave it to programs.** Each copy hard-codes the chunk rule of one runtime version.
- **Change the pool to balance any count** (guided or work-stealing chunks). Tried in ail-llm
  (guided chunks, 1/(2w) of the rest): level on five models, and the cost of a region's last chunk
  stays; a count chosen to fit stays the cheaper fix.
- **Take the worker count as a parameter.** Callers would pass `task.threads()` every time; a
  region that uses fewer workers by cost (`conc.par.17`) is rare for work big enough to cut by hand.
