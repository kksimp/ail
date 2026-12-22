# 1687. A 2-D product in `std.gpu.conv`, plain and transposed

- **Status:** Accepted (experimental)
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GPU
- **Spec rules:** `std.gpu.69` ([std-gpu.md](../spec/std-gpu.md))

## Context

`conv_win_f32` (std.gpu.67, ADR 1675) reads a key along one tap dimension. Picture and spectrogram models need two, each with
a stride, padding and dilation (kksimp/ail#2897). One app carries a 2-D kernel of its own; another has no GPU path.

## Decision

1. `conv.open2`, `Conv2.job` and `Shape2` stand beside the 1-D form, which does not change.
2. The arithmetic is `std.gpu.dense`'s tile ([ADR 1682](1682-std-gpu-dense.md)): SIMD-group matrices, f32 by default, f16 weights read
   as stored, `half` opting into half-precision tiles. The shared MSL is in `tools/gpu/msl/tile*.h`, pasted into both modules
   by their generators. Only the reads and the placement of results differ.
3. The kernel handles the zero padding, so the caller pads nothing.
4. A transposed convolution is `transposed: true` with the filters in their usual layout. Inside, a token is an input step and
   a row is a filter at one of the `sh * sw` output positions between steps. The windows that overlap there are its taps, so
   they sum in one dispatch and no two threads write one number.
5. `xs`, `xat`, `ostride` and `obase` place input and output in rows wider than their channels, so a block that appends
   channels needs no copies. The leaky ReLU, erf GELU and scaled residual are optional ends of the same pass.
6. `job` checks the shape against its buffers and fails with a `GpuError`.

## Rejected alternatives

- **Two tap dimensions in `conv_win_f32`.** Its reads are tuned for short 1-D kernels, and every caller would pay the tests.
- **Weights rearranged by phase for transposed convolutions**, as the 1-D form asks. A copy in memory of what the file has.
- **A pipeline compiled for each shape.** The divisions it would fold are few beside a step's products, and a splitter has a
  dozen shapes to compile.
- **An im2col buffer and `std.gpu.dense`.** A 3 x 3 window copies its input nine times.
