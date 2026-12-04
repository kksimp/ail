# 1322. `--accel` and the `accel` capability: offload of parallel comprehensions to the GPU

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** the designer chose the `accel` capability (2026-11-28); the rest AI (delegated, ADR 0076)
- **Topic:** GPU; Effects
- **Spec rules:** std.gpu.6 ([std-gpu.md](../spec/std-gpu.md)); `eff.cap.2`
- **Extends:** [ADR 0247](0247-std-tensor-and-accel-capability.md), [ADR 0958](0958-gpu-compute-first.md), ADR 1319
- **Amended by:** [ADR 1486](1486-gpu-simd-row-kernels.md) (SIMD-group row kernels, float sum order, `f16_le`/`bf16_le`)

## Context

ADR 0247 rejected offloading ordinary loops because device results differ from the CPU's (single precision) and would silently change exact programs, and reserved an `accel` capability for approximate work. kksimp/ail#1599 asks for exactly that for `par` loops, so ail-llm can run on the Mac GPU while the kernel stays an AIL function.

## Decision

A parallel comprehension `[f(a, b, r) par for r in 0..n]`, where `f` returns a `float` and its body is in the subset of `compiler/msl`, runs as one Metal kernel when the program is built with `--accel` (`AIL_ACCEL=1`) on macOS. The comprehension is kept as the fallback: the runtime host (`compiler/rt/native/gpu.ail`) declines when Metal is missing, `n` is under 256, the kernel does not compile or the run fails, and the CPU loop runs. `accel` joins the capabilities `--deny` takes: `--deny accel` and `--deterministic` keep every loop on the CPU, whatever `--accel` says. Without `--accel` nothing is offloaded (opt-in, because `f32` rounding changes results; making it default is the designer's later call). `AIL_PAR_LOG=1` prints one line per decision. The build cache key includes the flag.

## Rejected alternatives

- **On by default:** changes the float results of existing programs on macOS.
- **A source attribute (`@gpu`):** new syntax, which the project does not add for this.
- **A std module the program calls (`std.gpu`):** kept for explicit use (ADR 1319), but the loader only includes a module a program names, and the offload needs a cache of pipelines and weight buffers across calls, which needs a runtime global (slot 69).

## Consequences

Only `float` results over `float` lists, `bytes`, and `int`/`float` scalars (struct fields flattened) are offloadable; integer-list kernels, `f64` precision and inclusive ranges are later. A kernel's integer math is 64-bit, so it matches the CPU except where the CPU would trap.

## Amendment 2026-11-28 (kksimp/ail#1615)

Measured on the Mac, a dispatch costs more than a CPU loop of fewer than about 4096 passes, so the minimum is 4096
instead of 256; `AIL_GPU_MIN=N` changes it for measurement. The host also caches Objective-C selectors and reuses
scratch buffers between dispatches.

## Amendment 2026-11-28 (kksimp/ail#1623 item 6)

The kept-buffer table keyed a long `float` list by address, length and a hash of every eighth word, so a recycled
address whose sampled words matched served a stale buffer, and activations filled the 512 slots. A long list is now
keyed by its length and two hashes over all its words, and is kept only when seen a second time unchanged (a ring of
64 hashes records the first sighting), so activations that change each call never take a slot. A `bytes` argument stays
keyed by address, length and a sample, but the state block and the table are now collector-scanned heap blocks, so a
kept object stays alive and its address cannot be reused. A `bytes` buffer that finds the table full is released after
the call instead of leaking. Rejected: hashing all of a `bytes` weight on every call (hundreds of MB per token).

## Amendment 2026-11-28 (kksimp/ail#1623 item 1)

The subset takes `int` lists (64-bit buffers, copied as they are and kept by content like `float` lists), `bytes`
read with `i64_le`, the `wrapping_add`, `wrapping_sub` and `wrapping_mul` methods on `int`, and an `int` result (a list
of integers). The integer math is the CPU's bit for bit, so the same kernel serves the CPU and Metal; it is still
opt-in under `--accel`. Whether an integer-result kernel may offload without `--accel` is the designer's later call.
Not done: 32-bit integer math (item 2), which needs value-range bounds in the emitter.

## Amendment 2026-11-28 (kksimp/ail#1650 part 1)

`newLibraryWithSource` was given no options, which compiles with fast math. The host and `std.gpu` `Device.pipeline` now
pass `MTLCompileOptions` with `mathMode` safe and `mathFloatingPointFunctions` precise (`setFastMathEnabled:NO` where
`setMathMode:` is missing), and every emitted source starts with `#pragma METAL fp contract(off)`. The probe `tools/gpu/float_semantics.ail` checks it on a Mac (NaN kept, `inf * 0` NaN,
`a * b + c` not fused); the first run is the job `mac-1650-float-semantics.sh`. Parts 2 and 3 (an exact offload class, calls in kernels) wait for the designer (they change what `--deterministic`
permits).

## Amendment 2026-11-29 (kksimp/ail#1649 part 1)

`gpu.vec([f(..) par for r in 0..n])` keeps an offloaded result on the device as a `gpu.Vec` and queues the dispatch in the
thread's open command buffer (std.gpu.8); a later `to_list`, `get`, `gpu.flush()` or a plain offload commits and waits once.
A kernel call names a vector `v.as_list()` and its buffer is bound with no copy. The write is a `gpu.vec` call, not a
comprehension typed by its expected type, so no checker or syntax change is needed, and `v.get(i)` replaces `v[i]` because
std types have no index operator. The std module reaches the runtime through `extern c "ail:rt" fn gpu_vec_*`, which the
lowering turns into calls of the runtime's own functions. Rejected: hidden laziness behind a `List` (the type should say
where the data is); a `Vec` finalizer (the collector has none, so `free()` is explicit and a forgotten vector keeps one
pooled buffer until exit).

## Amendment 2026-12-04

On Linux and Windows the same comprehensions run on Vulkan, as SPIR-V emitted for the same function ([ADR 1496](1496-gpu-accel-vulkan-spirv.md), std.gpu.60).
