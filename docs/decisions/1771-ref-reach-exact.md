# ADR 1771: Which values can hold a `ref`, exactly

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Amends: [ADR 0063](0063-use-site-ref.md) (own.ref.2)

## Context

own.ref.2 says one task only may reach a `ref` cell. The checker asked
`holds_ref` of each argument of a spawned call, and that walk had no arm for a
tuple, a type argument, the contents of a `Channel` or `Mutex`, or a function
value, and answered "no" below six types. Nothing looked at what a channel
carries. A program could so give a cell to a second task: two tasks then read
and change one value with no lock, which conc.race.1 forbids. The rule's own
words also allowed a `ref` "wrapped in a synchronised type", but `Mutex[ref T]`
hands out copies of the `ref`, and its maker keeps one.

## Decision

1. The walk is exact (`compiler/check/refreach.ail`): each struct and enum is
   read once for each set of type arguments it is used with, and each trait
   once, so there is no depth limit and a type that holds itself ends. A type
   that nests itself in its own argument (`Nest[T]` holding `Nest[List[T]]`)
   would never end that way: after six forms of one type the rest are judged
   together, with the parameters standing for any type the program uses for
   them. Tuples, type arguments, error types and the contents of `Channel` and
   `Mutex` are looked at.
2. `Channel[T]` and `Mutex[T]` are refused where the type is formed (written,
   or inferred from `Mutex(v)`) when `T` can hold a `ref`. Refusing only where
   the channel is shared would leave the ways a channel reaches a task without
   a spawn argument to be found one by one; no correct program needs a channel
   of cells in one task.
3. A function type can hold a `ref` when a function literal or local function
   of that type, anywhere in the program, copies a local that can. The checker
   notes, for every literal and local function, the copied locals whose type
   holds a `ref`, a function type or a type parameter, and settles them when
   every body is checked, repeating until nothing new is found: a function
   that copies a function value that copies a `ref` holds one too, whatever
   the order of the functions and files. Function types are compared at every
   depth, with a type parameter matching anything. The error is at each
   function that made such a copy and whose type the value can hold, and names
   the place the value crosses.
   A generator (a function with `yield`) is such a function too: its `Seq[T]`
   holds a function of type `fn() T?` that keeps the generator's parameters and
   `self`, though no literal is written. A function of the prelude (`Seq.map`)
   that passes on one it was given is never the one reported.
4. A function inside a generic one is judged once for each set of types the
   program calls the generic one with, those types put in (a call inside
   another generic function is followed outwards, a few levels; where that
   does not end, the parameter stands for any type). A generic function the
   program never calls is not judged. A generic struct or enum is judged with
   its own type arguments put in.
5. Inside a generic function, an argument of a spawned call whose type is
   still a parameter is refused: what it stands for is known only at the
   calls. A generic function spawned with an argument of a known type is
   judged by that type. (Native code does not build a spawned generic call
   today, so this refuses no program that runs.)
6. Every message says where the `ref` hides and what to write instead.

## Consequences

- No syntax and no new type. The standard library, the examples, the corpus
  and the tests have no program that is newly refused.
- A request handler given to `http.serve` that copies a `ref` (a counter cell)
  is refused: the server runs it on several tasks. Write `Mutex(Counter(n: 0))`.
- Handing a value with a `ref` over to another task, where the sender never
  touches it again, is refused too: the checker cannot see that the sender is
  done. A way to move such a value (own.uniq) is future work.

## Open question

Handing a value with a `ref` over to another task for good: the sender never
touches it again, so one task reaches the cell at any time, but the checker
cannot see that the sender is done. It is refused. A move of such a value
(as own.uniq moves a unique value) would allow it; taken up when a real
program needs it. Known case: a reply whose body is a stream function,
finished by another task.

## Rejected alternatives

- **Only fix the walk, keep channels of cells.** The receiver and the sender
  both hold the cell: the same fault.
- **Keep `Mutex[ref T]`.** `lock()` returns a copy of the `ref`; the lock
  guards the copy, not the cell.
- **Treat every function type as holding a `ref`.** Refuses every callback
  given to a server or a worker, most of which copy plain values.
- **A marker in function types for "copies a ref".** New syntax and a new kind
  of type; not needed to close the fault.
- **Give the task its own copy of the cell.** Silently changes what a program
  means: the starter would no longer see the task's changes, with no error.
