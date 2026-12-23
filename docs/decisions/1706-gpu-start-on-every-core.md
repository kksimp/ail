# 1706. A GPU program starts on every core: kernels translated together, files read ahead

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** standard library: `std.gpu`
- **Spec rules:** [std.gpu.4, std.gpu.54](../spec/std-gpu.md)

## Context

A speech model with 32 encoder layers took 1.0 s to start on an RTX 3070 (Windows, CUDA): 75 ms for the device, about
320 ms for 40 kernels and 565 ms for 1.6 GB of weights. The driver keeps what it compiled, so nearly all of the kernels'
time was our own translation from MSL to SPIR-V to PTX, one kernel after another on one thread. The weights came from a
mapped file already in memory, yet the first copy took three times as long as a second one: one thread took a page fault
every 4 KiB.

## Decision

- `Device.translate(kernels)` translates `(source, entry)` pairs with `par` and keeps the SPIR-V (on CUDA the PTX), and
  `pipeline` of the same pair only loads it. `dense.open`, `conv.open` and `conv.open2` call it for their own kernels.
  `dense.kernels` and `conv.kernels2` list them, so a program can translate those of several modules in one call.
- A copy of more than 64 MB into a card's memory first reads one byte of every page of each 64 MB on every core.
- It first times the last 1 MiB of each 64 MB. Over 4 ms, the bytes are still on a slow disk, and the copy reads them in order.

| RTX 3070, ms | before | after |
|---|---|---|
| kernels, CUDA | 317-325 | 152-153 |
| kernels, Vulkan | 171-179 | 88-89 |
| 1.6 GB from a file in memory, CUDA | 522-550 | 290 |
| 1.6 GB from a file in memory, Vulkan | 585-595 | 278-291 |
| 1.6 GB from a hard disk, CUDA | 18,811-19,692 | 18,483-18,560 |

The kernels' row also has two fewer kernels after, which that program no longer opens.

## Rejected alternatives

- **Reading ahead whatever the disk.** The same hard disk then took 40.7 s: the cores had it seek between their parts.
- **`fs.prefault`.** Off Linux it reads one byte a page in order on one thread, which is what was slow.
- **Keeping translated kernels on disk.** It would need a cache to name, bound and invalidate, to save about 60 ms more.
- **Loading the kernels in parallel too.** The driver's part is about 60 ms for all of them, and `par` cannot call it.
