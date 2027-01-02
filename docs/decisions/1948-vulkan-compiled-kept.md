# 1948. `std.gpu`: a program can keep what Vulkan's driver compiled

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 21 — Standard library
- **Spec rules:** std.gpu.74 ([std-gpu](../spec/std-gpu.md))

## Context

Metal and CUDA keep the kernels they compiled for a program between its runs. NVIDIA's Vulkan driver did not keep those of a
language model: on an RTX 3070 under Windows, Ail-LLM spent 441 to 650 ms of every start in the driver's compiler, and a first
prompt of 336 tokens 713 to 934 ms, most of it compiling. Vulkan has an object for this, the pipeline cache, whose bytes the
program stores itself. With them kept (0.6 to 0.9 MB) the same parts took 14 to 17 ms and 38 ms from the second start on, and
the whole command for one token 992 to 1,025 ms against 1,541 to 2,053 ms. Two series each way, seven starts a series, with
kernels the driver had not seen before the series.

## Decision

- `dev.give_compiled(data)` makes the device's pipeline cache from `data` and uses it for every pipeline from then on;
  `dev.compiled()` gives its bytes. The program chooses where they live and when they are written.
- The bytes carry a length, a checksum and a key of ours before the driver's, and the device's ids and cache UUID are compared,
  all before the driver sees them: drivers differ in how well they take a damaged cache. The key covers the driver's version,
  the device's subgroup sizes and features, and the code our translation makes of a small kernel, so kernels of another driver,
  card or translation are dropped. Bytes that do not fit are no error: the answer is `false` and the cache starts empty.
- A change of the translation that leaves the small kernel's code as it was is not seen. It cannot give a wrong kernel, because
  the driver compares a kernel's whole code; the old ones only take space.
- Writing is the program's: under a name of its own, then a rename, so programs that start at once read whole files.
- On Metal and CUDA both do nothing, so a program needs no case for them.

## Rejected alternatives

- **`std.gpu` writes a file itself.** A library that writes to a user's disk unasked needs a place, a size limit and a way to
  clear it, and programs differ in all three.
- **`VK_EXT_pipeline_creation_cache_control` and pipeline binaries.** Finer, but newer, and one cache is enough here.
- **Keeping the SPIR-V too.** Translating it takes 23 ms of such a start.
