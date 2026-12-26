# 1870. Scans that go on after a hit skip the quiet elements 32 bytes at a time

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** native.vec.16 (new)
- **Builds on:** [ADR 1716](1716-early-exit-loops-in-vector-passes.md)

## Context

ADR 1716 runs a search or a compare in vector passes when the loop does nothing but look: it ends at the first hit, and
its elements are those of a list of integers. A parser does not look like that. It walks over a `bytes`, does something
at a line end, a comma or a quote, and goes on in the same loop. Allium splits a request into lines this way:

```ail fragment
while i < head.len()
    c := head[i]
    if c == 10
        out.push(start)
        start = i + 1
    elif c == 0
        return bad(400, "NUL in the request head")
    i += 1
```

Each byte costs its limit test and one compare per special byte. The two scans of this kind were 15% of a plain request
in Allium.

## Decision

`compiler/mir/vecskip.ail`, after the pass of ADR 1716 and on the loops that one leaves. It finds the loop's **quiet
turn**, the way through the body on which no element test matches and nothing changes but the counter. The edge that ends
a quiet turn gets a vector loop, which moves the counter over all elements that would have made a quiet turn; then the
loop as written goes on. Everything that happens at a hit is the code as written, so it may be anything: a push, a
call, another loop, a return.

- The element tests, the reads and their limits are those of native.vec.15 (`prim vrun`), with the bytes of a `bytes` as
  one more kind of element. No read passes the last element, so none reaches into another page.
- What a pass takes as fixed must still be so: a list's length or place read in the turn counts only when no other way
  through the turn joins in between, since that way may have pushed to the list. A `bytes` can't change.
- Two single turns of the element tests alone come before the first pass, and the pass is tried only where they and one
  whole pass fit.

## Measured

@@TABLE@@

`tests/native/run/vskip_scans.ail` compares seven scans (bytes, `List[u8]`, `List[i32]`, `List[int]`, a struct field that
changes at a hit, a list that grows and shrinks at a hit, two buffers) with the same loops at a step the compiler does
not know: 12,429 buffers each, 0 to 131 elements, with hits at every place. The same on ARM64 (qemu).

## Left out

- A list read with a kept bounds check (`xs[i]` where the loop pushes to `xs`).
- Tests other than `==` and `!=` (`c < 32`), more than four of them, and counts that became selects.

## Rejected alternatives

- **No single turns in front of the first pass.** Fields of one to three characters then cost twice the plain loop.
- **Entering the vector loop at the loop's start and after a hit as well.** The first turn after a hit is often a hit
  too (an empty line, `",`), and a pass costs as much as four turns.
- **A scan function in std that programs call.** Programs already have `index_of`; a parser that looks for three bytes and
  acts on each doesn't fit it, and the loop as written is the clear form.
