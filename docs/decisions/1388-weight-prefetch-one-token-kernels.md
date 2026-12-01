# 1388. Prefetch of the weights ahead in the one-token kernels

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1800)
- **Topic:** 04 — Types
- **Spec rules:** none new; [type.bytes.24](../spec/04-types.md) and [type.bytes.25](../spec/04-types.md) give the same integers as before
- **Relates to:** [ADR 1347](1347-dot-product-one-token-kernels.md), [ADR 1333](1333-bytes-block-nibble-product.md)

## Context

A decode step reads every weight once. ail-llm measured a row of 1,536 4-bit columns at 63 ns in the cache and 142 ns from memory
(a pure read of it is 62 ns), so memory time added to compute instead of hiding behind it. Hardware prefetchers stop at a 4 KiB page
and rows are 768 bytes; a caller can't help (2 MB pages, touching ahead and a re-packed file gave nothing).

## Decision

- The one-token kernels prefetch the weights `PF_AHEAD` bytes ahead of the read, 4,096 on both targets: `prfm pldl1strm` (ARM64,
  `Asm.lprfm`) and `prefetcht0` (x86-64, `Asm.prefetch`), once per 128 bytes (ARM64 group step) or per 32-byte step and block
  pass (x86-64). Kernels: `rt.vec_blk_u4i8_1_dp`, `rt.vec_q40_dp`, `rt.vec_q80_dp`, `rt.vec_q4k_dp` (ARM64); `rt.vec_blk_u4i8_1_dp` and
  `rt.vec_q80_dp` (x86-64). A prefetch never faults, so the last rows prefetch past the weights harmlessly, and the next row of a
  pass is read from where the prefetch put it. The integers are unchanged.
- The multi-token kernels are compute bound (ADR 1365) and are not changed.
- No `bytes.prefetch` builtin: the kernels are where the rows are read, and a builtin would be a new surface to spec and keep identical on
  three targets.

## Rejected alternatives

- **`bytes.prefetch(off, len)`.** More surface than the kernels need; the calls between kernel calls hide nothing the kernel cannot.
- **A distance per CPU model.** One constant per target; the M2 numbers decide whether 4,096 stays (`/mnt/project-files/prefetch/mac-prefetch-bench.sh`
  tries 0, 1 K, 2 K, 4 K, 8 K and 16 K).

## Measurements

x86-64 cloud Xeon, one thread, `tools/perfbench/micro/block_u4_mem.ail` (262,144 rows of 768 bytes, 192 MiB, one token, AVX-VNNI):
ns a row from memory, two runs each: 123 and 166 without a prefetch (4.6 to 6.2 GB/s); with `PF_AHEAD` 2,048: 84 and 84; 4,096: 81 and
73; 8,192: 72 and 81 (9 to 10.5 GB/s). The same rows resident: 44 to 45. The box is shared and noisy. ARM64 was checked for exactness
under qemu (`bytes_block4`, `bytes_block_q`, `bytes_qdot`, `kernel_keeps_floats`); M2 timings are in the pull request.

## Amendment 2026-11-30: no prefetch on ARM64

M2 bench (`mac-prefetch-bench.sh`, GB/s resident / from memory): none 38.8 / 38.6 (best), 1 K 38.6 / 38.4, 2 K 37.3 / 36.9, 4 K 37.0 / 37.1,
8 K 35.5 / 35.1, 16 K 37.3 / 28.2. The M2's hardware prefetcher already follows the linear read, so the ARM64 kernels do not prefetch
(`PF_ON := false`, the encoder `Asm.lprfm` stays). x86-64 keeps 4,096. The distance is per target after all: one constant per target.

The fused and lanes kernels of ADR 1437 prefetch 16 K ahead on x86-64 ([ADR 1439](1439-attention-kernels-and-fused-prefetch.md)); the one-token kernels keep 4,096.
