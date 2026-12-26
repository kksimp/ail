# 1860. A loop that copies floats is one call inside another loop too

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); found in a crowd drawn by `std.gfx3d`; not syntax
- **Topic:** 7 — Optimisation
- **Spec rules:** [type.bytes.17](../spec/04-types.md)
- **Extends:** [ADR 1855](1855-binary-pushes-in-loops.md)

## Context

`std.gfx3d` writes the joints of every body it draws with
`for v in (if j < n then pose[j].m else still.m): bones.push_f32_le(v)`, 16 numbers at a time. In a crowd of 1,000 that
was 30% of the renderer's own instructions. ADR 1855 turns a loop that only copies floats into one call, but only where
the address of the elements was computed in front of every loop. In a loop inside a loop the list changes with each
outer pass, so its elements are still read through the list, and the loop kept pushing one number at a time.

ADR 1855 also asked for room in front of every other loop of pushes. For an inner loop of a few passes that call costs
about as much as the pushes: 1 to 4 ns on rows of 0 to 16 numbers.

## Decision

- `bp_copies` (`compiler/mir/bytepush.ail`) also takes a loop that reads `xs[i]` through the list, when `xs` is a
  `List[float]` fixed within the loop. The address of its elements is loaded in front of the call.
- Only a loop that is in no other loop asks for room in front. A list that grows by doubling soon has the room for the
  next rows; a copy asks for its own room as before.
- `AIL_OPT_OFF=bytepush` turns both off, with the rest of ADR 1855.

## Measured

Cloud Linux x86-64. A crowd of 10,001 bodies (`tools/job3d/crowd.ail` of the graphics branch, software Vulkan):
27.5 ms of the renderer's time a frame before, 24.8 ms after (three runs each, 27.4 to 27.7 and 24.5 to 25.0).

Rows copied in a loop over 1,000 rows, ns a row, the best of several runs, with every push on its own
(`AIL_OPT_OFF=bytepush`), with ADR 1855, and with this change:

| Numbers a row | Off | ADR 1855 | Now |
|---|---|---|---|
| 1 | 2.0 | 2.9 | 4.2 |
| 2 | 3.0 | 4.3 | 5.0 |
| 4 | 5.2 | 5.9 | 5.7 |
| 8 | 9.2 | 9.4 | 6.4 |
| 16 | 19.8 | 16.7 | 8.0 |
| 64 | 82 | 76 | 17 |

A row of one or two numbers costs about 2 ns more than with single pushes, since it pays for the call.

## Rejected alternatives

- **Test the length in front and push one by one when it is short.** Two copies of the loop for 2 ns, in every place.
- **Hoist the address out of the outer loop.** It isn't fixed there: each row is another list.
- **Change the loop in `std.gfx3d` to a call.** The plain loop is what every program writes.
