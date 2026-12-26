# 1794. The room for a push loop inside a counted loop is asked for once, in front of the outer loop

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** none new. Only an allocation is made earlier; no program prints anything else
- **Amends:** [ADR 0578](0578-dominated-list-accesses.md) and [ADR 0890](0890-optimizer-roadmap-to-match-c.md), which the runtime's `list_reserve` cites for the room before a push loop and for a reserve that runs once per outer pass

## Context

Before a counted loop that pushes to a list, the compiler asks the runtime for room for every push
(`rt.list_reserve`, ADR 0578). When that loop sits inside another one, the request runs on every pass of the
outer loop:

```ail fragment
fn interleave(ch List[List[float]], n int) List[f32]
    chans := ch.len()
    mut out := List[f32]()
    for i in 0..n
        for c in 0..chans
            out.push(ch[c][i].to_f32())
    out
```

Here the inner loop pushes two or three values and the request in front of it runs `n` times. ADR 0890 made
that safe (a full list doubles, so it is not copied on every pass), but each call still costs about 31
instructions to find that the room is there. Writing a 60 second stereo file, Lyric Studio made 2.9 million such
calls, 5% of a whole filter sweep; the program had already reserved the full length itself.

## Decision

In `reserve_lists` (`compiler/mir/bce.ail`), a reserve for a push loop moves in front of the nearest loop around
it (`reserve_around`) when all of these hold:

1. the outer loop is counted the same way the inner one must be: unit step, one exit or only trap exits;
2. the inner loop runs on every pass of the outer one (the block in front of it dominates every jump back);
3. the list and the inner loop's end are made outside the outer loop, and the inner start is a constant or made
   outside it too.

The request is then `rt.list_reserve(list, outer_lo, outer_hi, per * (inner_hi - inner_lo), size)`: the pushes
of all passes. The product is computed without an overflow check, because the request must not trap where the
program would not; the runtime limits the passes and the elements a pass to its 256 MiB of elements each and
the whole request to eight times that, as before, so a wrapped product can only size the room. A request for no
elements a pass returns at once.

Everything else is as before: an inner length that changes with the outer pass, an inner loop under an `if`, a
list made inside the outer loop (sized by its own loop), and lists kept in place keep the request in front of
the inner loop. `AIL_OPT_OFF=reservenest` turns the move off.

## Measured

Linux x86-64, cloud container, callgrind.

- The loop above over 3,000,000 frames of two channels, five times: 1,558 M instructions before, 942 M after
  (-40%); `rt.list_reserve` 508 M to 1 M.
- `tests/native/run/reserve_nested_push.ail`: 5,000 calls become 1 for the two-loop shape, 961 become 31 for
  three loops (the request moves one loop out), and the shapes of the last paragraph keep their counts.

## Rejected alternatives

- **A cheaper early return in the runtime only.** It halves the cost of each call and leaves 2.9 million of
  them.
- **An inline test of the room before the call.** Two more blocks for every push loop in every program, to save
  a call that the move removes altogether in the common shape.
- **Moving the request out of every loop around it.** Each level needs the same proof again and a product of
  three or more lengths; one level covers the interleaving and matrix-filling loops seen, and the request then
  runs once per pass of the loop outside that.
