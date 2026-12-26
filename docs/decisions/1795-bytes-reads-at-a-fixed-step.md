# 1795. The bounds of `bytes` reads at `a + i * s` are tested once in front of a counted loop

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Rules:** native.bce.21 (one more shape of `at`)
- **Amends:** [ADR 1330](1330-vector-exp-and-vector-registers.md) and [ADR 1474](1474-list-u8-reads-in-registers.md), which native.bce.21 cites for its other shapes

## Context

A counted loop that reads `bytes` at the counter, at `a + i`, or at a second value that grows by a constant runs
a copy without the reads' bounds tests once a guard has tested the first and last read (native.bce.21). A loop
that takes every `s`-th value did not:

```ail fragment
fn channel(b bytes, at int, stride int, n int) List[float]
    mut x := [0.0 for _ in 0..n]
    for i in 0..n
        x[i] = b.f32_le(at + i * stride)
    x
```

`stride` is `channels * width`, known only when the file is read, so no shape matched and every sample paid for
two compares, two branches and a reload of the length. This is how Lyric Studio reads every WAV file
(`dsp.read_wav`), 13% of a whole filter sweep.

## Decision

`at` may be `a + i * s` (in either order) with `a` and `s` values that do not change in the loop, in a loop that
steps by 1. The guard tests, once:

- `hi`, `a` and `s` within 2^30 either way (as the guard does for the arithmetic, ADR 0580), so nothing it
  computes wraps;
- `a >= 0` and `s >= 0`: the counter starts at a value that is not negative, so the first read is at `a` or above;
- `s * (hi - 1) <= len - a - w`: the last read ends inside.

When they hold, the copy of the loop runs without the test and without the overflow checks of the product and
the sum. Otherwise the loop runs as written and traps where it did: a negative step, a start below 0, a read
past the end, and a loop that makes no pass with a start outside the bytes (the guard turns it down, the loop
reads nothing). `AIL_OPT_OFF=bytesaffine` turns the shape off.

## Measured

Linux x86-64, cloud container, callgrind, one thread.

- The loop above over 4,000,000 samples: 20 instructions a sample before, 12 after (-40%); 16-bit reads summed,
  22 to 14.
- `tests/native/run/bytes_affine_reads.ail`: 16 results the same on, off and with the whole pass off, among
  them every shape of the last paragraph; a read past the end traps with the same message and line.

## Rejected alternatives

- **A step below 0 as well.** The first and last read swap, so the guard needs a second form; no loop seen
  reads backwards at a step that is not constant.
- **Asking the program to use `b.f32s_le(at, n)` and pick the channel afterwards.** That reads every channel
  into a list first, more memory and a second loop, and a program should not have to know which of two correct
  forms the compiler handles.
- **A second loop-carried value (`at += stride`) recognised with a step that is not constant.** That is the
  form native.bce.19 knows with a constant step; programs write the product, and a carried value cannot be
  used in a `par for`.
