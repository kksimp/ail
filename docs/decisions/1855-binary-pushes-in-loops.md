# 1855. A loop of binary pushes keeps the length in a register, and a loop that copies floats is one call

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 7 — Optimisation
- **Extended by:** [ADR 1860](1860-float-copies-in-nested-loops.md) (loops inside loops)
- **Spec rules:** none new; the bytes are those of [type.bytes.17](../spec/04-types.md)
- **Extends:** [ADR 0816](0816-native-codegen-entry-addressing-constants.md), [ADR 1215](1215-bytes-binary-reads-and-pushes.md)

## Context

`out.push_f32_le(x)` and the other binary pushes are code in place: load the length and the capacity, test the room,
load the address of the bytes, store the new length, store the value. The passes that ask for room in front of a loop
and keep the length of a list in a register know only `push`. So a loop of binary pushes took about 20 instructions a
value, each push waited for the length the last one had stored, and a new list grew step by step. `std.gfx3d` writes
368 such values for each body of a crowd in each frame.

## Decision

A pass over the program's functions after the loop passes, `compiler/mir/bytepush.ail`:

- A counted loop whose body only pushes the elements of a `List[float]` as `f32` becomes a call of
  `rt.bytes_push_floats`: one request for room, then the conversion by vectors (`rt.vec_f32n`, four to eight values a
  turn, rounded as the single conversion rounds). It looks for a waiting collection every 131,072 values (mem.gc.2).
- Any other counted loop that pushes on every pass asks for the room of all its passes in front, by
  `rt.list_reserve`, as a loop of `push` does (ADR 0578), unless that is 64 bytes or less.
- The length goes from push to push in a value; its loads are gone. It is still stored at each push.
- Pushes in a row ask for room once, for all of them. Of the lengths they store only the last stays, when nothing
  between two of them can trap, call or read the length.

A value that traps, or a list that fills up in the middle, so leaves the same bytes as before: the length is in the
list at every trap, call, stop point and exit. What the pass knows of a length ends at a call and at any store that
is not to a list's bytes. `AIL_OPT_OFF=bytepush` turns it off.

## Alternatives

- **Take the room test out of the loop too**, with a second copy of the loop for when the request was not met. The
  test is a compare and a branch that is always predicted, and the second copy makes every such loop twice as long.
  Rejected for now.
- **Keep the capacity and the address of the bytes in registers as well.** Built first: the cold path must hand all
  three on, which cost as many moves as it saved loads, and only the length is waited for. Rejected.
- **Make binary pushes a form of `push`** so that the passes for lists take them. They all count elements, not bytes,
  and a push of 4 bytes onto a list of bytes would be a special case in each. Rejected.
- **Leave it to the program** (`push_f32s_le` of a `List[f32]`). It needs the values in such a list first. Rejected.

## Consequences

Times on a cloud x86-64 host, 368 values a call, least of 5 runs, nanoseconds a value (before, after): a range of a
`List[float]` onto a kept list 1.06, 0.11; a `List[float]` into a new list 3.72, 1.69; a `List[f32]` into a new list
3.46, 0.74; four fields of a struct in a row onto a kept list 0.79, 0.57.

`tests/native/run/bytepush_edges.ail` compares loops of 0 to 69 values with single pushes, onto lists of several
lengths, with NaNs, signed zeros and numbers that round, and prints what a push that traps in a loop leaves behind.
