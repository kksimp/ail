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

## Measured

M2, quiet, 2026-12-22, `tools/gpu/layer/conv2dbench.ail`, milliseconds. The last column is `conv_win_f32` with 64 x 64 tiles
(`AIL_GPU_CONV_TILE=64`) at the same amount of arithmetic, not the same convolution. Its default 128 x 128 tiles were 11 to 26 times
slower than that on the M2 and are left out.

| Shape | f32 | f16 | `half` | 1-D |
|---|---|---|---|---|
| 3x3, 180x180, 64 to 32 | 1.81 | 1.81 | 1.65 | 3.21 |
| 3x3, 180x180, 192 to 64 | 9.03 | 8.84 | 8.84 | 8.84 |
| 8x1 stride 4, 2048x336, 4 to 48 | 2.67 | 2.71 | 2.64 | 1.34 |
| 8x1 stride 4, 32x336, 192 to 384 | 4.32 | 4.26 | 4.22 | 4.31 |
| 3x3, 8x336, 384 to 768 | 17.45 | 16.74 | 16.75 | 17.35 |
| 3x3, 512x336, 48 to 96 | 24.97 | 24.42 | 24.29 | 22.64 |
| 8x1 transposed by 4, 8x336, 384 to 192 | 5.60 | 5.63 | 5.64 | 4.37 |
| 3x1, 3000x1, 128 to 1280 | 4.48 | 4.34 | 4.39 | 3.89 |
| 3x1 stride 2, 3000x1, 1280 to 1280 | 18.55 | 17.56 | 17.56 | 18.19 |

So the two are level on most shapes. This kernel is ahead at 32 filters or fewer, and behind with few input channels (half the speed at 4)
and transposed. Use it for what the 1-D form cannot do: two tap dimensions, padding without a copy, transposed filters as stored, f16
weights. A convolution along one side is at least as well served by `conv_win_f32` with 64 x 64 tiles, unless its weights should stay f16.
