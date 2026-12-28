# ADR 1775: `par for` may not write through a `ref` from outside the iteration

- Status: Accepted
- Date: 2026-12-25
- Decided by: Designer (2026-12-25: asked for the pros and cons of keeping the promise or refusing such
  loops, then "perfect lets go b", refuse); the rule's exact reach by the AI (delegated, ADR 0076)
- Topic: 11 — Concurrency
- Spec rules: conc.par.33 (new), conc.par.2 (4), conc.par.5
- Amends: [ADR 0237](0237-par-for.md), [ADR 0358](0358-mistakes-corpus-for-rounds-5-9.md)
- Relates to: [ADR 0025](0025-memory-model-atomics.md), [ADR 0236](0236-automatic-parallel-loops.md)

## Context

conc.par.2 called a body that may write through a `ref` it reaches by a call not independent, and added that
"`par for` asserts that they don't" reach the same cell. ADR 0237 reasoned that a wrong assertion "can only
make a parallel run differ from the sequential one". That holds for a number in a cell. It does not hold when
two iterations grow one list or assign one string through the same cell: the program loses writes or stops
with a fault. ADR 0025 says safe code cannot cause data races, and `par` is not `unsafe`.

Only the direct write (`c.n = i` with `c` from outside, ADR 0358) was an error. A cell reached through a call,
a field, a list of `ref`s, a local bound to one, or a function value was accepted on the promise.

A count over the programs that can be read (2026-12-25), about 190 written `par for`: none outside one
project relies on the promise for a cell. In that project 22 comprehensions do, all of them correct: one
scratch buffer for each iteration, or one state of which each part writes its own rows.

## Options considered

### Option A — keep the promise and say what breaking it costs
- Pros: nothing stops compiling.
- Cons: safe code can race where the promise is false, an exception to ADR 0025; the reader of `par` must
  know it.

### Option B — refuse such loops (chosen)
- Pros: no `par for` with a false promise about a cell compiles; ADR 0025 holds without an exception.
- Cons: correct loops that pass one `ref` for each iteration must be rewritten; the checker cannot tell one
  buffer for each iteration from one buffer for all.

### Option C — a marker for "each iteration has its own cell"
- Pros: keeps the correct loops as they are.
- Cons: new syntax, and the marker is one more promise.

### Option D — trap in checked builds when two iterations write one cell
- Pros: finds a false promise while testing.
- Cons: a check on every write through a `ref` in such loops; finds only what a test happens to run.

## Decision

A written `par for`, statement or comprehension, whose body may write through a `ref` that comes from outside
the iteration is a compile-time error (conc.par.33, reported as conc.par.5 or conc.par.12). The promise of
`par` covers elements and accumulators only (conc.par.5).

The rule is as narrow as names allow without letting one shared write through:

1. Per function, the parameters it may write through: a write through a `ref`, in it or in a function it
   calls, that starts at a value the parameter may have brought in. Locals are followed to what they were
   read from and to what was stored into them. Parameters of a type that holds no `ref` bring none.
2. A cell the iteration made (`c := ref e` bound once and never assigned, or `ref e` as an argument) is its
   own. Writes that change only that cell are allowed, in the body and in functions given `c`, whatever `e`
   read. The checker notes for each write through a `ref` whether it goes through one cell only
   (`ref_shallow`).
3. A function value called in the iteration writes nothing when it is a parameter that the whole program
   only gives function literals and functions that write through no `ref`. Other function values from
   outside count as writing through all they are given, once any function value of the program writes
   through a `ref`.

The loops that passed one buffer for each iteration are written with the syntax there is: the buffers are
values in a list, the function that runs the loop takes the list as a `mut` parameter, and each iteration
lends `mut bufs[i]` (conc.par.3). Measured on models of the two shapes of the 22 loops (Linux x86-64, 4 cores,
21 runs each, ms a token, median): 1.593 before and 1.595 after; 1.167 before and 1.148 after. No copy is
added (`ail build --copies`).

## Rationale

Criterion 1 (ADR 1077): a keyword whose wrong use can stop a program with no `unsafe` in sight is not local
reasoning. The cost falls on criterion 3 only where a loop cannot be rewritten at the same speed, and the two
shapes found can be. With the three allowances above the rule refuses 17 of the 22 loops; the other five only
read through their `ref`s or call function values that write nothing. It refuses no loop in this repository's
tests, examples, corpus, library, compiler and tools, nor in five other projects.

## Consequences

- New file `compiler/check/parcell.ail`; `parallel.ail` asks it for each written `par for`. One checker
  field (`ref_shallow`) and one fact.
- The help of the error names the shape to use.
- A library is judged without its callers: there a parameter of function type is taken as writing.
- Not allowed although safe: one `ref` for each iteration taken from a list of distinct `ref`s. The checker
  cannot know the `ref`s are distinct. Option C or D could allow it later.
- `ail effects --parallel` no longer prints `asserted` for such a loop; it is an error.

## Rejected alternatives

Options A, C and D above. Also considered: refusing every `par for` whose body reaches any function that
writes through a `ref` (the first trial). It refused 22 loops where the chosen rule refuses 17, and would
refuse every loop that builds its own scratch cell and hands it to a helper.
