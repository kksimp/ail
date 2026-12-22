# 1675. `std.gpu.conv`: 1-D convolutions as one windowed product

- **Status:** Accepted
- **Date:** 2026-12-22 (the module landed on 2026-12-19; its spec text said "ADR pending")
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** GPU; audio
- **Spec rules:** `std.gpu.67` ([std-gpu.md](../spec/std-gpu.md))
- **Relates to:** [ADR 1501](1501-gpu-msl-to-spirv.md) (MSL on Vulkan and CUDA)

## Context

An audio decoder such as a music autoencoder is almost all 1-D convolutions, transposed convolutions and snake
activations; `std.gpu` had none of them, so that work had no GPU path (kksimp/ail#2814). One 10-second window is about
1.2 TFLOP, over layers from 2,048 channels by 256 rows to 2 channels by 491,520 rows. On the CPU, `std.audio.conv` already
makes each conv one product whose keys are overlapping windows of the input.

## Decision

1. One kernel, `conv_win_f32`: `f32` weights, a row of `k` numbers a head, times `f32` activations read as windows
   from `xbase + t * step`, in rows `rj` apart. With time-major rows and `std.audio.conv`'s tap-major weights,
   `step` and `rj` express any stride and dilation, and no input is copied into columns first.
2. Where an output goes is part of the job (`om`, `oa`, `pw`), so a transposed conv by `s` is one job of `s * oc` heads
   that writes each phase to its own rows.
3. The snake is taken as an activation is read, and the bias and a residual are added as an output is written, so a
   residual unit needs no jobs of its own for them.
4. Threadgroups of 256 threads make tiles of 128 keys by 128 heads, 64 sums a thread; convs of at most 16 heads take
   256 by 16, since a last conv to 2 channels would leave most of a wide tile idle. `AIL_GPU_CONV_TILE=64` keeps the
   first kernel's 64 by 64 tiles for comparison: a thread there reads 8 shared numbers a step for 16 sums, in
   the wide tile 16 for 64.
   On Metal the wide tile is 64 keys by 128 heads with the loops over a thread's sums unrolled: Metal leaves the 8 by 8
   loops as loops, and an M2 then takes 246 ms for a large shape against 22 ms (added when that change landed).
   `AIL_GPU_CONV_TILE=128` takes the 128 by 128 tile there too.
5. Sums are `f32` fused multiply-adds in the order of the numbers, the same in every tile. There is no promise of the
   CPU's bits: the tests hold the result within `1e-3` of convs computed in AIL.
6. The kernel is MSL, compiled by Metal and translated by `std.gpu.msl` for Vulkan and CUDA.

## Rejected alternatives

- **Copying the windows into a matrix and using a plain product:** `taps` times the activations' memory and bandwidth.
- **A kernel for each kind of conv:** strided, dilated and transposed convs differ only in the indices.
- **The snake, bias and residual as separate jobs:** each reads and writes the whole activation again.
- **bf16 weights:** optional in the request; half-precision products are tracked in kksimp/ail#2784.
