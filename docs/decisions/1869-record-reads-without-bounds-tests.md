# 1869. Reads of fixed-size records in a flat buffer need no bounds tests

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** native.range.1 (one more source of proof)
- **Relates to:** [ADR 1063](1063-function-wide-value-ranges.md), [ADR 1795](1795-bytes-reads-at-a-fixed-step.md)

## Context

Programs that talk to a graphics card, a file or a socket keep their records in one flat buffer:

```ail fragment
for k in 0..bones.len() / 64
    o := k * 64
    ax := bones.f32_le(o)
    ay := bones.f32_le(o + 4)
    tz := bones.f32_le(o + 56)
```

Every read kept its test, although the loop's own bound proves all of them. Each read also made its address in three
steps (`o + c`, `+ 16` for the header, `+ bones`). `std.gfx3d` reads the joints of every person in a crowd this way
each frame, 12 reads a joint: a third of the work AIL itself does for a crowd of 1,000.

The guard of native.bce.21 does not help here. It tests the first and last access in front of the loop and keeps two
copies of the loop, which costs more than it saves in a loop of a few passes, and it doesn't know a product by a
constant with a constant added.

## Decision

**The proof.** From `0 <= k` and `k < n / S` follows `k * S + S <= n`. So `w` elements at `k * W + c` are inside `n`
when `W <= S`, `c >= 0` and `c + w <= S`, and neither the product nor the sum can overflow. The late range walk
(`late_ranges`, vrange.ail) asks `compiler/mir/vrecord.ail` for it, for the `bounds` check of a list access and for the
range test of a `bytes` read. No loop is copied and nothing is tested in front of it. `n` is one value, two lengths of
the same `bytes` (or of a list nothing in the function changes), or two lengths a branch showed to be equal.

**The addresses.** The packed floats that one block reads from one record share the sum `b + o`; each load carries its
constant (`compiler/mir/recaddr.ail`). A sum is used only up to the next call or write, so no pointer into the middle
of a buffer outlives a point where the collector can run. Both processors load at a constant offset, so it is one
instruction a read on both.

`AIL_OPT_OFF=vrecord` and `AIL_OPT_OFF=recaddr` turn the two off.

## Measured

Linux x86-64, cloud container, one thread. ARM64 was checked for results only (qemu).

| | before | after |
|---|---|---|
| `std.gfx3d`, a crowd of 1,000 with packed poses: processor time of the renderer a frame, median of 15 | 17.1 ms | 16.2 ms (-5.5%) |
| the same, AIL's own instructions a frame | 198 M | 158 M (-20%) |
| 12 packed floats of each record of 64 bytes, best of 27 | 26.2 ns a record | 13.6 ns (16.4 with the tests gone only) |

In the crowd half of the fewer instructions are the joints' boxes and half are `same_bytes`, a hand-written comparison of
two buffers, 8 bytes a step. The runs were in alternating order; the same program against itself differed by 1%, and the
median of the 15 pairs is -7.8%. Time falls much less than the count of instructions: the tests that are gone were
predicted. A world of 20,000 items with 256 lamps shows no difference (6 runs each).

`tests/native/run/record_reads.ail` has the same output with both off, on x86-64 and on ARM64: records of 8, 12, 16 and
64 bytes, lists, lengths 0, 63, 64, 127, 128, 640 and 700, and eight functions that each break one condition of the
proof and trap as before (a buffer one byte too short for the count, a field that straddles its record, a step longer
than the record, an index and an offset below 0, the count of another buffer, an index that wraps, a list that shrinks).

## Rejected alternatives

- **The guard of native.bce.21 with the product as one more shape.** Two copies of the loop, and a test in front that a
  loop of two or three passes doesn't earn back. Still open for a loop whose bound isn't `n / S`.
- **An index register plus a constant in every load.** One instruction on x86-64, two on ARM64; the shared sum is one
  on both.
- **Asking the program for `f32s_le`.** That makes a list of the whole buffer first.
