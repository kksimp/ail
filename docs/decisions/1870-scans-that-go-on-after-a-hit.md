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
- Three single turns of the element tests alone come before the first pass, and the pass is tried only where they and one
  whole pass fit.
- The loop keeps a credit, one more parameter of its header. A hit within the single turns, or a pass that skips fewer
  than two elements, takes 1,024 of it; a pass that paid sets it to 8,192; it starts at 0. Below 0 a quiet turn adds 1
  and goes straight on in the loop as written. So a text with a hit every few elements runs as the plain loop after its
  first fields, and looks again now and then whether passes pay.

## Measured

Linux x86-64, cloud container, one thread, runs in alternating order.

Allium, one request on a kept-open connection, processor time of the server, median of 14 rounds of 2 s:

| | before | after |
|---|---|---|
| the server's own 404 page, a browser's head (about 500 bytes) | 21.5 µs | 20.4 µs (-5.0%) |
| a file of 3 kB, the same head | 17.8 µs | 16.6 µs (-6.8%) |
| a proxied JSON answer, the same head | 36.9 µs | 35.4 µs (-4.0%; median of the pairs -2.2%) |
| 404 page or file, a head of three lines (6 rounds) | | no difference beyond the noise |

The loops alone, ns a byte, median of 6: Allium's `line_bounds` (three tests), its `head_end_at` (one test) and a CSV
splitter that knows quotes (three tests).

| text | lines | head end | CSV fields |
|---|---|---|---|
| a browser's head, 505 bytes | 0.37 to 0.18 | 0.26 to 0.05 | 0.42 to 0.13 |
| a head of 74 bytes | 0.92 to 0.69 | 0.28 to 0.17 | 0.47 to 0.21 |
| CSV, fields of about 10 bytes, 960 bytes | 0.39 to 0.21 | 0.25 to 0.04 | 0.55 to 0.20 |
| CSV, fields of 1 to 3 bytes, 58,000 bytes | 0.55 to 0.20 | 0.24 to 0.11 | 0.52 to 0.51 |
| CSV, fields of 1 byte, 48,000 bytes | 0.60 to 0.25 | 0.24 to 0.13 | 0.59 to 0.50 |

**Slower:** text with a hit every 2 to 4 bytes that is also short, because each call tries a pass or two before it stops.
The CSV fields of a 580-byte text of 1 to 3-byte fields went from 0.49 to 0.50 ns a byte (2%; the best runs from 0.45 to
0.48), those of one line of 12 bytes from 0.56 to 0.58, a quarter of a nanosecond a call (the best runs 0.6 ns).
`head_end_at` on that line of 12 bytes costs 2 ns more a call (0.27 to 0.47 ns a byte). A later run, while the
machine ran at a third of that speed, gave 9% on the 580-byte text (1.77 to 1.92), 9% for `line_bounds` on the line of 12
bytes (4.07 to 4.42) and 71% for `head_end_at` on it (1.01 to 1.74); the gains above had the same proportions.

On the M2 (ARM64), least of 6 runs, the results right with the pass on and off: lines of a browser's head 1.34 to 0.36 ns a
byte, its end 0.84 to 0.21, CSV with fields of about 10 bytes 1.24 to 0.91, long CSV with fields of 1 to 3 bytes 1.44 to
1.42. One line of 12 bytes is slower: lines 2.76 to 3.01, CSV 1.69 to 1.82, `head_end_at` 0.84 to 1.29 (5.4 ns a call).

**Where a short text loses.** A call on a text with no room for a pass (under about 36 bytes) pays two more tests a turn.
`head_end_at` over 4,096 texts of changing length on x86-64, ns a call: 4 to 12 bytes 4.3 to 4.7, 8 to 20 bytes 5.4 to 6.9,
12 to 35 bytes 7.8 to 9.0, 36 to 60 bytes 11.5 to 7.0, 60 to 200 bytes 24.7 to 9.5. With one length only the loss is up to
4 ns, since the processor no longer foresees the loop's end. The compiler has about 100 such loops and is not slower
with them: checking `compiler/fmt` takes the same number of instructions, checking itself no more time.

`tests/native/run/vskip_scans.ail` compares seven scans (bytes, `List[u8]`, `List[i32]`, `List[int]`, a struct field that
changes at a hit, a list that grows and shrinks at a hit, two buffers) with the same loops at a step the compiler does
not know: 12,429 buffers each, 0 to 131 elements, with hits at every place. 80 more scans go over texts of 9,000 elements in which stretches with a hit every few elements
and quiet stretches take turns, so that the credit runs out and comes back. The same on ARM64 (qemu).

## Left out

- A list read with a kept bounds check (`xs[i]` where the loop pushes to `xs`).
- Tests other than `==` and `!=` (`c < 32`), more than four of them, and counts that became selects.

## Rejected alternatives

- **One test in place of two on a text with no room for a pass** (a credit that never comes back to 0, chosen in front of
  the loop). It won back 0.1 ns a call under 36 bytes and cost 0.3 to 0.7 ns above.
- **No single turns in front of the first pass.** Fields of one to three characters then cost twice the plain loop.
- **Single turns alone, with no credit.** With 1, 2, 3, 4 or 6 of them, fields of one byte still cost 20 to 35% more
  than in the plain loop: the hit is tested twice.
- **A pass only at every 4th, 8th or 16th place.** The branch that asks for the place is itself mispredicted: 20% slower
  on short fields even at every 16th, and long lines lose part of their gain.
- **Entering the vector loop at the loop's start and after a hit as well.** The first turn after a hit is often a hit
  too (an empty line, `",`), and a pass costs as much as four turns.
- **A scan function in std that programs call.** Programs already have `index_of`; a parser that looks for three bytes and
  acts on each doesn't fit it, and the loop as written is the clear form.
