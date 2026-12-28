# 1798. std.audio.fft: a work area kept between real transforms

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library: audio
- **Spec rules:** std.audio.45
- **Builds on:** the real plan of std.audio.17

## Context

`rfft_at(p, x, from)` and `irfft_with(p, s)` reuse a plan, but each call made
its own scratch: six or seven zeroed lists of the transform's length, and the
result in new lists. A filter that transforms a block, scales the bins and
transforms back did that twice per block. In an audio editor's filter sweep
(blocks of 2,048 samples) the zeroing and the copies of the bins were 8% of
the program's instructions. A zeroed list of that size costs several thousand
instructions however it is allocated, so only using the same lists again
removes the cost. `stft` and `istft` already keep one work area per run of
frames, privately.

## Decision

The work area becomes public. `fft.work(p) Work` makes one; `re`, `im` (the
bins) and `samples` are its public fields, the scratch stays private.
`fft.rfft_in(p, x, from, mut w)` leaves the bins in the work area and
`fft.irfft_in(p, mut w)` turns the bins in the work area into `w.samples`.
A program may change `w.re` and `w.im` in place between the two.

`rfft_at` and `irfft_with` stay, with the same code path and the same
results, bit for bit: the new forms run the same `load`, `transform` and
`untransform` on a work area the caller holds.

A work area is a plain value with no lock. Mutable value semantics already
keep two tasks from writing one: a `par for` body cannot write a work area
from outside the loop, so each iteration makes its own.

## Measurements

The filter sweep of the audio editor, with its filter loop written with the
new forms (one work area per run of 32 blocks): output file identical;
1,692 M instructions before, 1,559 M after (-7.9%) on x86-64, one thread;
`rt.list_zeroed` 93 M to 16 M. ARM64 under qemu, one thread, three runs
each: 1.98 s before, 1.84 s after, output identical.

## Rejected alternatives

- **A hidden work area inside the plan.** A plan is shared by the iterations
  of a `par for`; scratch inside it would need a lock or would race.
- **Returning the work area's lists from `rfft_at`.** The caller would see
  lists that the next transform overwrites: a result that changes later is
  what value semantics exist to prevent.
- **Changing `rfft_at` to take the work area.** Existing programs would stop
  compiling for no gain to those that transform once.
- **Leaving it to the compiler.** The lists escape into the returned
  spectrum, so no pass can prove the allocation away.

## Consequences

Programs that transform many blocks can allocate nothing per block. The
`Work` struct's three public fields are now part of the std surface.
