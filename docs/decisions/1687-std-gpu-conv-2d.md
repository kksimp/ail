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
7. The loads split a column into its tap and channel by multiplying with a float reciprocal, exact below 2^20, so `job` refuses a
   filter of more numbers; what stays the same for a token or a row is worked out before the loop. With integer divisions there
   the kernel ran at half `std.gpu.dense`'s rate, and 48 to 96 channels took 24.4 ms, now 15.8.

## Rejected alternatives

- **Two tap dimensions in `conv_win_f32`.** Its reads are tuned for short 1-D kernels, and every caller would pay the tests.
- **Weights rearranged by phase for transposed convolutions**, as the 1-D form asks. A copy in memory of what the file has.
- **A pipeline compiled for each shape.** It would fold the loads' divisions, but reciprocals (7) do that without a compile
  for each of a splitter's dozen shapes.
- **An im2col buffer and `std.gpu.dense`.** A 3 x 3 window copies its input nine times.

## Measured

M2, quiet, 2026-12-22, `tools/gpu/layer/conv2dbench.ail`, milliseconds. The last column is `conv_win_f32` with 64 x 64 tiles
(`AIL_GPU_CONV_TILE=64`) at the same amount of arithmetic, not the same convolution. The 128 x 128 tiles it had by default then were
11 to 26 times slower on the M2 and are left out; its default on Metal is now 64 x 128, not timed here.

| Shape | f32 | f16 | `half` | 1-D |
|---|---|---|---|---|
| 3x3, 180x180, 64 to 32 | 1.91 | 1.57 | 1.56 | 3.20 |
| 3x3, 180x180, 192 to 64 | 8.27 | 7.94 | 7.95 | 8.82 |
| 8x1 stride 4, 2048x336, 4 to 48 | 2.46 | 2.47 | 2.43 | 1.34 |
| 8x1 stride 4, 32x336, 192 to 384 | 3.94 | 3.71 | 3.71 | 4.25 |
| 3x3, 8x336, 384 to 768 | 16.03 | 15.00 | 14.98 | 17.37 |
| 3x3, 512x336, 48 to 96 | 16.21 | 15.77 | 15.65 | 22.59 |
| 8x1 transposed by 4, 8x336, 384 to 192 | 4.76 | 4.69 | 4.71 | 4.35 |
| 3x1, 3000x1, 128 to 1280 | 4.14 | 3.92 | 3.94 | 3.85 |
| 3x1 stride 2, 3000x1, 1280 to 1280 | 17.08 | 15.94 | 15.78 | 18.26 |

So this kernel is 1.1 to 2 times as fast on six of the nine shapes, within 10 % on the transposed one and on 128 to 1280, and takes
almost twice as long with 4 input channels, where `conv_win_f32` with 64 x 64 tiles is the better choice if a convolution runs along one
side. Use this one for the rest: two tap dimensions, padding without a copy, transposed filters as stored, f16 weights.

RTX 3070 (CUDA, Windows, driver 621.47), 2026-12-22, the same benchmark at 04d847f3. The last column is `conv_win_f32` with its 128 x 128 tiles:

| Shape | f32 | f16 | `half` | 1-D |
|---|---|---|---|---|
| 3x3, 180x180, 64 to 32 | 0.547 | 0.542 | 0.348 | 0.979 |
| 3x3, 180x180, 192 to 64 | 3.360 | 3.344 | 2.094 | 3.019 |
| 8x1 stride 4, 2048x336, 4 to 48 | 0.644 | 0.641 | 0.590 | 0.361 |
| 8x1 stride 4, 32x336, 192 to 384 | 1.396 | 1.374 | 0.955 | 0.825 |
| 3x3, 8x336, 384 to 768 | 5.919 | 5.638 | 3.636 | 3.493 |
| 3x3, 512x336, 48 to 96 | 5.066 | 5.017 | 3.103 | 3.199 |
| 8x1 transposed by 4, 8x336, 384 to 192 | 1.532 | 1.526 | 1.115 | 1.393 |
| 3x1, 3000x1, 128 to 1280 | 1.291 | 1.276 | 0.894 | 0.612 |
| 3x1 stride 2, 3000x1, 1280 to 1280 | 6.027 | 6.046 | 3.788 | 3.654 |

There the 1-D kernel is faster in f32 on every shape but the first, by up to 2.1 times, and `half` (tensor cores) about catches up on the
large ones. A convolution along one side should take `conv_win_f32` on CUDA.
