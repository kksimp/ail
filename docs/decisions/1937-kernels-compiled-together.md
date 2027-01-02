# 1937. `std.gpu`: a program's kernels are compiled together

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 21 — Standard library
- **Spec rules:** std.gpu.4, std.gpu.73 ([std-gpu](../spec/std-gpu.md))

## Context

macOS keeps the kernels it compiled for a program, so only a program's first start compiles them. On the M2 that first start of
a language model on `std.gpu.token` spent 649 ms in `open_decoder` and 232 ms in `open_prefiller`, against 15 and 2 ms later:
about fifty pipelines from some twenty sources, one after the other. `Device.translate` already did this work on every core
for Vulkan and CUDA, from lists of kernels that `dense` and `conv` keep by hand.

On Vulkan and CUDA each start translates the kernels again (only the driver keeps what it compiled), and only modules with such
a list did it on several cores. A source with twenty kernels was read twenty times.

## Decision

- `Device.translate` works on Metal: a task for each source, which compiles its library and then its pipelines in tasks of
  their own, with `shouldMaximizeConcurrentCompilation` set where the system has it. `pipeline`, `library` and
  `Library.pipeline` take the results, which the device keeps. `AIL_GPU_AHEAD=0` turns it off.
- `Device.plan()` is a device that only notes the kernels asked of it, and `planned()` gives them as the list for `translate`.
  The code that opens a module's kernels is then the only place that names them.
- `open_decoder` and `open_prefiller` plan, translate and open. The eight products of MLX weights are not compiled for a
  model whose matrices are all GGUF blocks, and `mx_warm` looks at every layer, not the first alone, and at the attention.
- On Vulkan and CUDA `translate` reads each source once and translates its kernels in tasks. CUDA's driver compiles and loads
  each one in its task. A Vulkan run whose pipelines are missing for its threadgroup widths has the driver compile them on
  several cores (`make_ready`) before it records.
- Copies of 2 MiB or more into a buffer the program can reach run on several cores, a MiB a task: reading a mapped file the
  first time and writing a new buffer the first time are page faults, which one core takes at 1 to 2 GB a second. The last part
  is copied first, and where a disk has yet to give it the rest is copied in order. The matrices of a model of 1.5 billion
  weights: 67 against 103 ms on the M2 (MLX file, faster in 7 of 7 pairs), 434 and 442 against 643 and 678 ms with Vulkan on an
  RTX 3070; no change with CUDA. `AIL_GPU_AHEAD=0` turns this off too.
- Measured on a software Vulkan device with four cores, the kernels of a language model of Ail-LLM: 166 ms to translate against
  402 ms one after the other. Not yet measured on a card.

## Rejected alternatives

- **Lists of kernels beside the code that opens them**, as `dense.kernels`: fifty names and their `#define`s twice, and a
  kernel missing from the list is slow without a sign of it.
- **Shipping a compiled `metallib`.** It needs Apple's tools at build time; AIL has no such dependency.
- **Each kernel at its first use.** The first tokens would wait instead, one kernel at a time.
- **Keeping the translated kernels in a file.** It would save most of the translation, but needs a place to write, a key for
  the compiler's version and a way to clear it, for a part that several cores bring under 0.2 s.
