# 1925. Native: refill the rows of a replaced list of lists

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076); the designer asked for kksimp/ail#1642
- **Topic:** 23 — Compiler architecture
- **Spec rules:** [native.reuse.4](../spec/23-native.md)
- **Builds on:** [ADR 0824](0824-native-loop-list-reuse.md), [ADR 0826](0826-native-reset-in-place.md)

## Context

A loop that rebuilds a matrix, `x = [[f(x[i][j]) for j in 0..m] for i in
0..n]`, makes `n` row lists every turn and drops `n`. Under `par for` the
allocations and the collections they cause take most of the run: 4,096 rows of
128 floats rebuilt 400 times took 250 ms and 141 MB on 4 Linux cores.
ADR 0824 cannot help, because the rows are stored in the outer list.

## Decision

`compiler/mir/rowreuse.ail` gives such a loop a hidden block parameter, the
spare: the list the previous turn replaced. The comprehension takes row `i` of
the spare, emptied, as its new row `i` when that row's block is large enough,
and makes a new row otherwise. Two generations of rows take turns, so the body
may read `x` anywhere while it fills. For a parallel loop the spare travels in
one more word of the region's environment, and each chunk takes only rows of
its own index range.

Scope: `List[List[float]]` and `List[List[int]]`, replaced at most once a turn
by a list made in that turn. It runs before the loop passes, while a list is
still read and filled by list operations.

### The proof

The pass follows the list through every value that may reach it or a row of it,
and refuses the loop at any use it does not list. The list, its rows and their
data pointers may be measured, indexed and read; a row's scalars may be written
and pushed; a called function is followed the same way and may not return the
list or a row of it. A row may enter a followed list only where it was made,
once. Where the next list is made, no value that reaches the list or a row may
still be read, except the list being replaced.

A row another task or a closure may hold:

| Holder | How the proof treats it |
|---|---|
| a chunk of a parallel loop over the list | followed into the chunk function, which may only read; the loop waits for its chunks before the list is replaced |
| a chunk that makes rows | each row must be made in the chunk and go only into the chunk's own list, which `rt.par_gather` moves into the result |
| a spawned task, a `TaskGroup`, a closure | given a copy by the language (own.val.1); a copy is not followed. The list or a row itself stored for one is a store, which refuses the loop |
| a struct field, a tuple, a map, a second list, a `ref` cell | a store or an unlisted call, which refuses the loop |

## Consequences

- The example: 250 ms to about 85 ms under `par for`, on the same machine.
- The replaced list stays alive until the next replacement. Where the body reads
  `x`, it was alive while the new list was made anyway; where it does not, peak
  memory holds one more generation.
- A row keeps the capacity it reached.
- Rows hold no reference, so emptying one needs no store barrier, in low-pause
  builds too (native.reuse.3 is about rows of references).
- Not covered: a list replaced twice a turn, a list that arrives as a parameter
  or a call's result before the loop, a list returned by a function and replaced
  by the caller (`x = step(x)`), and rows written as one flat block.
- `AIL_OPT_OFF=rowreuse` turns it off. `tools/fuzz/rowreuse/run.py` compares
  random programs with and without it.

## Rejected alternatives

- **Writing into the rows of `x` itself.** The body may read any element of `x`
  after it was overwritten.
- **One flat block with a row stride** (the issue's first ask). It changes what a
  list is for every pass and the collector; reuse gets the allocation part of the
  gain without that.
- **A run-time check that a row is unshared.** Lists carry no counts.
