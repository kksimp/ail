# ADR 1789: a list kept on the device is compared word for word before it is used again

- Status: Accepted
- Date: 2026-12-25
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gpu.6 (amended)

## Context

Under `--accel` a long list that an offloaded loop reads is copied into a
device buffer. A list seen twice unchanged is kept, so the next loop that
reads it copies nothing (std.gpu.6). The runtime decided "this is that list"
by two 64-bit sums of the list's words, each a multiply and an add per word.

A `float` that holds a small whole number has its low 40 bits and more clear.
The sums kept so few bits of such words that a list and the same list moved
along by 16 places gave the same two sums. A loop then read the kept buffer
of the other list and gave wrong numbers with no error
(`tests/cases/gpu_list_kept.ail`: 393,216 wrong values before this change).

## Decision

A kept buffer is used again only when every word of the list equals the copy
in the buffer.

- A list of `int` is compared word by word with the buffer.
- A list of `float` is sent as `f32`. A number that already is an `f32`
  equals its copy as it stands. Any other is rounded to `f32` first. The two
  zeros and a NaN go by their bits, since `==` does not tell the zeros apart
  and a NaN equals nothing.
- A sample of 32 words, kept with the buffer, saves the full comparison
  against most other kept lists of the same length.
- The two sums stay only to remember a list seen once. A false match there
  keeps a list one call early and cannot give a wrong number.
- On CUDA the comparison reads the host copy without marking it changed, so
  nothing is sent to the device again.

Cost, measured on Linux x86-64 with a software Vulkan device, 40 loops over
one list of 4,000,000 floats, best of 10 runs: 1,128 ms before and 1,132 ms
after for numbers that are `f32` already (model weights read from a file);
1,147 ms before and 1,354 ms after for numbers that are not, which is about
1.3 ns a number on each use. A list of `int` costs what the sums cost before.
A list that is not kept pays the sample and, as before, the two sums.

## Rejected alternatives

- **Better sums.** Mixing each word before it is added makes a false match
  about as rare as 1 in 2^128 for lists that were not built to collide, at
  no cost. It stays a chance, and a list built on purpose could still match.
  A wrong number with no error is the worst failure this cache can have, so
  certainty was chosen and its cost measured.
- **A write counter on the list.** A list has no spare header word, every
  store into a list would have to count, and a list is a value: a copy with
  the same contents at another address is the common case here (activations
  rebuilt each step), which a counter cannot match.
- **Keeping by address.** An address is used again by another list after a
  collection (the reason the sums were added).
- **Dropping the cache.** On a device with its own memory the copy is a
  transfer over the bus for every loop that reads the weights.
