# 1473. A trap in a task that can fail is its `Trapped` failure; `t.wait()?` passes it on

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the last part of kksimp/ail#1742. The designer
  asked for #1742 with no new syntax
- **Topic:** 9 — Concurrency
- **Spec rules:** [conc.task.6](../spec/11-concurrency.md), [conc.task.8](../spec/11-concurrency.md),
  [native.task.1](../spec/23-native.md) (amended)
- **Amends:** [ADR 0187](0187-trapped-and-task-groups.md), [ADR 1209](1209-fallible-task-groups.md)

## Context

kksimp/ail#1742 asks to contain a trap to one unit of work: a browser runs a page's script, and an index error, a
stack overflow or a memory spike in it must not end every tab. Most of it had landed: a trap stops only its task
(`err.trap.1`), `t.wait() else` gets `Trapped` (ADR 0187), a stack overflow in a task is such a trap, a task can
take a memory budget (`task.limit_alloc`, ADR 1401), and `task.stack_left()` lets an interpreter stop before the
guard (ADR 1374). A task's memory is the collector's again after its trap, and a `Mutex` it held is released with
the value it had (`conc.share.5`, `conc.share.6`), so no shared state is left half written.

Two native gaps were left. A task whose function can fail (`T ! E`, the usual shape of an interpreter's entry point)
ended the program when it trapped, even under `else`, and so did a `TaskGroup[T ! E]` (ADR 1209). And `t.wait()?`
ended the program on a trap in every function, where `conc.task.6` and the checker both say `wait()` returns
`T ! E | Trapped` and `?` passes the failure on. Native code kept one static error type per task, and `E | Trapped`
did not fit it; error unions now lower by their runtime tag, so it does.

## Decision

- `t.wait()` of a task whose function returns `T ! E` fails with one of `E` or, when the task trapped, `Trapped`, as
  the checker already typed it. `g.wait_all()` of a `TaskGroup[T ! E]` the same.
- `t.wait()?` passes either failure on to the caller. Only an uncaught failure in `main` ends the program, with the
  same `error: Trapped(...)` report as before.
- No new syntax and no new API: `spawn`, `wait`, `task.limit_alloc` and `task.stack_left` are the unit of work.

## Rejected alternatives

- **`task.isolated(f, limits)` returning `T ! Trapped`.** A second way to write "spawn, budget, wait": a spawned task
  with `task.limit_alloc` already is it, and one way per job keeps programs predictable for agents (ADR 0076 order 1).
- **Poisoning a `Mutex` its holder trapped in.** A mutex holds a value, copied in and out, so a trap leaves the value
  before the block (`conc.share.6`); there is no torn state to mark.
- **Keeping the trap fatal for tasks that can fail.** The case #1742 names (a script engine returning its own errors)
  could not contain a trap at all, and the native behaviour disagreed with `conc.task.6` and the checker.

## Consequences

Native: `rt.task_try` and `rt.group_wait` no longer take whether the task has errors of its own, and `rt.task_wait`
and `rt.report_trapped` are gone. `t.wait()?` lowers as `t.wait() else` followed by `?`. A program that relied on a
fallible task's trap ending it now gets `Trapped` where it handles the task's errors; one that passes them on with
`?` to `main` ends as before. Test: `tests/cases/conc_trap_fallible.ail`.

## Amendment 2026-12-04: the stack check of a Windows task

On Windows a stack overflow in a task ended the process (0xC0000005): worker threads get stacks of the system's
making, anywhere in memory, so the one stack limit the generated code compares against (`STACK_LIMIT`) was cleared
when the pool started, and only the guard page was left. Now x86-64 Windows code checks every call site that has a
stack check against the calling thread's own stack: the TEB's `DeallocationStack` (`gs:[0x1478]`) plus 512 KiB, the
main thread's limit before (half its 1 MiB stack). Below it is `err.trap.1`, which a task's waiter gets as `Trapped`.
The cost is one load and one add per checked call on Windows only. `task.stack_left()` uses the same limit, and worker
threads now reserve their 8 MiB (`STACK_SIZE_PARAM_IS_A_RESERVATION`) instead of committing it. arm64 Windows
(experimental) is unchanged. Rejected: a vectored handler for `STATUS_STACK_OVERFLOW` (it runs on the exhausted
stack, and the guard must be reset with `_resetstkoflw` before the thread can trap again), and a stack region of the
runtime's own for Windows workers (`CreateThread` takes no stack address).
