# 1451. `std.neural`: the Apple Neural Engine through Core ML, from AIL (std.neural.1 to std.neural.13)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for Neural Engine support
  that ail-llm can use, as fast as possible and all through AIL, with the usage policy left to ail-llm (2026-12-01)
- **Topic:** 13 — GPU and accelerators
- **Spec rules:** [std.neural.1 to std.neural.13](../spec/std-neural.md) (14 to 20 reserved)
- **Relates to:** [ADR 1319](1319-gpu-metal-host.md), [ADR 1322](1322-accel-capability-offload.md), kksimp/ail#1956

## Context

Apple gives no public interface to the Neural Engine. The only supported way in is Core ML: a program hands it a
compiled model and the compute units it may use, and Core ML decides per op where the op runs. The probe of #1956 timed
Core ML's three settings within 1% of each other and could not tell which unit ran.

The research sweep (`tools/ne/research`, macOS 27 on the M2, log `ne-lane-research-mac.txt` in the project folder)
asked `MLComputePlan` where each op runs and timed each form:

| model (Qwen2.5-1.5B shapes) | CPU only | CPU + GPU | CPU + Neural Engine | where (NE setting) |
|---|---|---|---|---|
| 1536 to 8960, `linear`, f16 | 0.342 ms | 0.350 | 0.345 | CPU |
| same as 1x1 `conv`, f16 | 0.348 | 0.609 | 0.580 | NE |
| conv, 4-bit palettized, a table per 16 rows | 0.347 | 1.759 | 0.279 | NE |
| conv, 4-bit blockwise integers (block 32) | 0.361 | 2.235 | 0.396 | CPU |
| conv, 8-bit blockwise integers | 0.368 | 0.607 | 0.376 | NE |
| 4 layers without attention, f16 | 6.80 | 5.31 | 5.76 | NE |
| 4 layers, 4-bit palettized | 6.86 | 19.78 | **1.65** | NE |
| 4 layers, f16, 64 tokens | 12.94 | 13.33 | **5.89** | NE |
| head 1536 to 151,936 in 10 convs, 4-bit palettized | 7.74 | 29.05 | **3.34** | NE |

So the Neural Engine is used, and is fast, for products written as 1x1 convolutions on `[1, channels, 1, tokens]` with
palettized weights, and it runs many tokens for almost the price of one. `linear` never reaches it, and 4-bit blockwise
weights are expanded on the CPU.

## Decision

- A standard module `std.neural`, written in AIL, in two halves. `Program` writes a Core ML ML program (the MIL program
  in protobuf through `std.protobuf`, weights in Core ML's blob file) as an `.mlpackage`, on any host, with the ops a
  transformer layer needs and three weight forms: half precision, blockwise integers and palettized tables, the last
  two with block sizes per axis so a llama.cpp 4-bit block maps onto one table exactly. `compile`, `load` and
  `Model.run` reach Core ML through `objc_msgSend`, as `std.gpu` reaches Metal.
- A loaded model's inputs and outputs are buffers it owns (`Feature`): inputs are `MLMultiArray`s over AIL-allocated
  memory, bound once to a feature provider, so `run` sends one message. Outputs are `outputBackings`: Core ML writes
  each result into the model's buffer. Reading Core ML's own result through `dataPointer` instead converts it from the
  Neural Engine's layout on the reading thread: the 151,936-row head took 7.5 ms that way against 3.2 ms with backings
  (bench 5 and bench 2; the Swift timer, which never reads the result, 2.0 ms). A result not written in place is
  copied, one memcpy when dense and row by row when padded.
- `rms_norm` divides `x` by `max(1, max |x|)` before squaring: the Neural Engine computes in half precision, and the
  squares of a residual stream above 256 overflow it (the bench's four-layer models differed from the CPU by up to
  185 before this).
- `argmax` ends a model in the next token, so a decode reads four bytes instead of 151,936 half-precision logits.
- Using Core ML is the `accel` capability (ADR 1322): the checker gives `std.neural`'s one entry to CoreML.framework the
  `accel` effect, so `--deny accel` refuses a program that loads a model. Writing a model needs nothing. An explicit
  call is the opt-in; there is no flag, as for `std.gpu`.
- Half-precision buffers whose last dimension is a multiple of 32 are IOSurface-backed pixel buffers
  (`initWithPixelBuffer:shape:`), which the Neural Engine maps without a copy; others are plain aligned memory.
- `Feature.copy_from` and `Feature.copy_part` move elements between buffers with one memcpy, so a hidden state passes
  from one model to the next, and a key/value cache can live in a model's inputs, without going through AIL lists.
- Model state (macOS 15, std.neural.13): `state`, `read_state`, `write_state` and `slice_update` with integer inputs,
  so a key/value cache can live inside the model and a token's attention runs in the same prediction. Core ML writes
  `coreml_update_state` as `write_state` plus `read_state`; the module writes `write_state` directly.
- The module provides the primitives only. Which layers run on the Neural Engine, how a model's weights are packed and
  how results are checked are ail-llm's decisions (the designer, 2026-12-01).

## Rejected alternatives

- **The private `AppleNeuralEngine.framework` (`_ANEClient`, in-memory MIL).** Lower per-call overhead, but private:
  it can break with any macOS update and is not allowed in App Store software.
- **Compiling models with `coremltools` or `xcrun coremlcompiler`.** Python and Xcode at run time; Core ML's own
  `compileModelAtURL:` takes the package AIL writes.
- **`MLComputePlan` from AIL to report the unit per op.** Its only form is asynchronous with a completion block that
  Core ML calls on its own queue, and an AIL callback may run only on a thread AIL started (`ffi.cb.4`). The research
  tool reads it in Swift instead; ail-llm can tell the Neural Engine from the CPU by speed and by the bits.
- **A `Tensor` type name.** Clashes with the built-in `tensor` module's type; `Feature` is Core ML's word.

## Measurements: a whole decode (bench 6 to 10)

A decode of Qwen2.5-1.5B shape (28 layers, 4-bit integer weights with a scale per row, random values; the argmax head)
as chunk models of 7 layers on the Neural Engine, M2 (tools/neural/bench.ail, `decode_*` cases):

| attention and cache | context 1024 | context 4096 |
|---|---|---|
| none (the layers and head only) | 14.4 ms a token | |
| cache in states, written with `slice_update` | 22.4 to 23.5 | 32.8 to 33.7 |
| cache in input buffers, the token's row blended in | 18.7 | 27.8 |
| cache in input buffers, the token's own key and value as one more slot | **18.3 (55 tokens/s)** | **20.5** |

`MLComputePlan` puts `slice_update` and `write_state` on the CPU, so each layer leaves the Neural Engine and comes back
(about 0.3 ms a layer at context 1024, more at 4096). A one-hot blend into a state instead fails to load (Core ML error
-14), as does one model of all 28 layers; 14 layers a model load, and 4, 7 and 14 layers a model cost within 1 ms of
each other. With the cache in IOSurface-backed inputs that the host fills with `copy_part` after each run, every op runs
on the Neural Engine. The module keeps states (they work, and the GPU may use them); which form a decode uses is
ail-llm's choice.

## Consequences

The Neural Engine is reachable from pure AIL. Results are half precision and never the CPU's bits, so the exact path
cannot use it; ail-llm decides where its rounding is acceptable. Attention with a growing cache uses a fixed-size state and a
mask, since a model's shapes are fixed. The writer is checked in the cloud against
`coremltools`' own MIL reader; running models is checked on the Mac (tests/cases/std_neural.ail, tools/neural/bench.ail).
