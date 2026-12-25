# 1660. `out.mm32_panels(...)`: register-blocked `f32` products with fused multiply-adds

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for the music engine's models at PyTorch speed or better (ail-llm parity push, 2026-12-19). Number provisional until the integrator assigns one.
- **Topic:** 04 — Types (bytes)
- **Spec rules:** [type.bytes.100](../spec/04-types.md), [type.bytes.101](../spec/04-types.md) (amendment 2026-12-20)
- **Relates to:** [ADR 1584](1584-scores32-half-weights.md) (`scores32_f32`, type.bytes.77), [ADR 1328](1328-tensor-f32-matmul-register-blocked.md) (the 6x16 `Tensor[f32]` kernel), [ADR 0008](0008-isa-priority-policy.md)

## Context

Model runners multiply blocks of tokens by `f32` weight rows (a voice converter's diffusion transformer: 1,722 tokens
by 768 x 2,304 rows, 60 passes). `scores32_f32` (type.bytes.77) is a dot form: four tokens by three rows, each dot in
16 partial sums, the rows widened chunk by chunk; it loads both factors for every multiply-add and runs 65-78 GFLOP/s a
core on a 4-core AVX2 Xeon. `Tensor[f32].matmul` (std.tensor.7) keeps a 6x16 tile in
registers but its order is a rounded multiply then a rounded add, which takes two vector instructions per product,
and it builds tensors from lists. PyTorch's AVX2 `f32` GEMM reaches about 100 GFLOP/s a core on the same box.

## Decision

- **`out.mm32_panels(q, qb, rep, k, w, wb, n)`** on a `List[float]`: `rep` heads of `k` numbers (rounded to `f32`)
  times `n` weight rows packed in panels of sixteen rows (number `p` of the panel's sixteen rows side by side), each
  number the in-order chain `d = fma(h[p], w[r][p], d)` from 0.0. The packing is the caller's, once at load; the
  order is a plain chain, so a kernel with the sums in registers needs nothing but one fused multiply-add a product.
- **Runtime** (`compiler/rt/native/nn_mm32p.ail`): blocks of 96 heads by runs of 512 numbers; each block's run is
  narrowed to singles in tiles of six heads (`[p][r]`); for each panel `rt.vec_mm32f` keeps six heads by sixteen rows
  in registers over the run; the sums stay in singles between runs (an `f32` accumulator stored and reloaded is the
  same chain), then are widened into `out`. Threads are the caller's (`par` over chunks of tokens).
- **Kernels**: x86-64 (`compiler/x64/kernels_mm32f.ail`) holds the tile in ymm0-11, two loads of the panel and six
  broadcasts a step, `vfmadd231ps`; ARM64 (`compiler/a64/kernels_mm32f.ail`) holds it in v0-v23, four loads of the
  panel and two of the tile a step, `fmla` by element. The AIL body of `vec_mm32f` is the definition both equal.

## Measurements

4-core cloud Xeon (AVX2 only used), best of 3, GFLOP/s, see the PR for the table: one thread 87-95 against
`scores32_f32` 66-78 on 3,444 tokens by 768 x 2,304 and 2,048 x 768.

## Rejected alternatives

- **Change `scores32_f32`'s kernel.** Its 16-partial order is fixed by type.bytes.77 and ail-llm's checked models
  depend on its bits; a broadcast kernel cannot give them.
- **A fused `Tensor[f32]` product.** Needs tensors built from lists on every call and a second order for
  std.tensor.7; the list form is what model runners hold.
- **Packing inside the call.** Weights are constant; packing them once at load costs nothing a pass.

## Amendment 2026-12-20: heads a stride apart, any `n`

- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); for the voice converter's vocoder in the
  same music push. Rule number provisional until the integrator assigns one.
- **`out.mm32_panels_at(q, qb, rep, qs, k, w, wb, n)`** (type.bytes.101): head `j` at `q[qb + j * qs]`. A 1-D
  convolution over time-major rows takes `taps * c` inputs per output; with `qs = c` the heads are overlapping windows
  of the rows, read in place, where `mm32_panels` needs them gathered (`taps` copies of every row). The runtime already
  narrowed heads through a stride (`mm32p_pack`), so the kernels are unchanged. A separate name keeps
  `mm32_panels`' arity, which other open work builds on.
- **Any `n`** for both forms: the last panel is computed whole into the block's sums and only its first `n % 16` rows
  are widened, so `w` holds whole panels. A vocoder's last stage has 24 output channels.
- **Measured** (ail-llm Seed-VC vocoder, 10 s clip, 4-core cloud Xeon, interleaved): its convolutions on
  `mm32_panels` over gathered taps, then on `mm32_panels_at` with no taps, then with 24-channel convs too: in the
  engine's 96-frame pieces 30 -> 27-29 -> 23.4-24.2 -> 21-23 s; whole clip 24-25 -> 22-24 -> 18.3 -> 17.5-18.8 s.
- **Rejected:** an eighth argument on `mm32_panels` (changes its arity under work stacked on it); weights as the heads
  and the windows as `scores32_f32`'s keys (in place already, but the dot form's per-number sum across lanes made
  24-channel convs 5x slower); padding `n` up to 16 in the caller and dropping columns (one more pass over the output).


## Amendment 2026-12-22: whole tiles of heads packed by a kernel

- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)).
- `mm32p_pack` narrowed the heads to singles one number at a time. Its cost is per head number, whatever `n` is, so it
  was a few percent of a wide product but half of one with sixteen rows, the shape of an image convolution's first
  levels. A tile of six heads now goes through `rt.vec_pack6` (x86-64 AVX2: four numbers of each head a step; ARM64
  NEON: two), and a lone head through `rt.vec_narrow`. Tiles of two to five heads and the last `k % 4` numbers keep the
  loop. The packed layout, and so every result bit, is unchanged.
- **Measured** (one thread, 4-core cloud Xeon, best of 7, before -> after): 128 heads of 144 numbers by 16 rows
  28 -> 55 GF/s, 64 of 288 by 32 rows 41 -> 65, 32 of 576 by 64 rows 50 -> 68, 432 of 1536 by 512 rows 72 -> 78.
  ail-llm's voice converter: its pitch network (3x3 image convolutions), 4 threads, 0.97 -> 0.74 s a 10 s clip.
- **Rejected:** the image as the panels and the weights as the heads (each window still needs its own copy);
  tiles of two to five heads in the kernel (one short tile a call, under 7% of the heads in these shapes).

## Amendment 2026-12-22: a convolution's windows in place, singles in and out

- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)). Rule number provisional until the integrator
  assigns one.
- **`out.mm32_conv(q, at, rep, step, k, w, wb, n)`** (type.bytes.103): a head is `k` numbers at each start of `at`, heads
  `step` apart, read where they are by the same register tiles (`rt.vec_mm32c`: broadcasts from six head addresses
  instead of a packed tile). A 2-D convolution had to copy every input three times to line its rows up for
  `mm32_panels_at`, then narrow, pack and widen; with few output channels that was more work than the products.
- **Measured** (one thread, 4-core cloud Xeon, best of 9, one image row of a 3x3 convolution, gathered for
  `mm32_panels_at` -> in place): 128 pixels of 16 channels 36 -> 77 GF/s, 64 of 32 51 -> 80, 32 of 64 60 -> 77, 16 of 128
  66 -> 81. ail-llm's pitch network, 4 threads, 10 s clip: 0.76 -> 0.51 s on top of the amendment above.
- **Rejected:** a start list on `mm32_panels_at` (its lists are doubles; the narrowing is half of what this removes); a 2-D
  convolution as one call (padding, strides, dilation and strips are the caller's; the starts cover them all);
  packing still, but from singles (the copy stays).

## Amendment 2026-12-22: AVX-512, two panels at once

- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for the music engine's word
  aligner at PyTorch speed on the CPU.
- **Runtime dispatch over the x86-64-v3 baseline** ([ADR 0005](0005-x86-64-baseline-v3.md)): where the CPU has AVX512F and the
  system saves its registers (`rt.z512_ok`), `mm32_panels`, `mm32_panels_at`, `mm32_panels_packed`, `mm32_conv` and
  `attend_full_f32` run `rt.vec_mm32z` and `rt.vec_mm32cz` (`compiler/x64/kernels_mm32z.ail`), two panels of sixteen rows
  at once. A number is still its own in-order chain, so the results are the same bits. `AIL_AVX512=0` turns it off, for timing.
- **Tiles**: six heads by thirty-two rows in zmm16 to zmm27, the packed layout's six heads. `mm32_conv` reads its heads
  where they are, so its tile is free: fourteen heads by thirty-two rows (twenty-eight chains). Two panels' run of 512
  numbers is 64 KiB, more than the first level of the cache, and with every thread busy the six-head tile waited for it; the
  taller tile takes 2.3 times the products from each step of the run.
- **Measured** (4-core cloud Xeon with AVX-512, `mm32_conv`, 96 heads by 256 rows, four threads, medians of ten to fifteen
  alternated runs, GMAC/s): heads of 768, 1,536 and 3,072 numbers 72, 61, 59 with AVX2; 92, 92, 86 with the six-head tile;
  112, 105, 96 with fourteen.
- **Rejected:** a tall tile for the packed forms (a pack's layout is six heads on every target, and callers keep packs);
  shorter runs (128 numbers reach the same rate alone, but the sums are then stored and loaded four times as often).

## Amendment 2026-12-23: `mm32_conv` on ARM64 loads its heads with `ldr`

- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); a program moved from `mm32_panels_packed` to
  `mm32_conv` got 11-12% slower on the Mac.
- `rt.vec_mm32c` loaded each head's number with `ld1r`, a copy to all four lanes, though its `fmla` by element reads lane 0
  only. The rate fits a copy that takes a vector unit from the products: six copies beside twenty-four products a step. A
  plain `ldr` of the single does the same work. The bits are the same.
- **Measured** (M2, 96 heads by 256 rows, heads of 512 to 3,072 numbers, two rounds in turn, GMAC/s): one thread about 41
  before, 53 after; four threads about 154 before, 200 after. `mm32_panels_packed` gives 53 and 198.
