# 1347. `sdot` and AVX-VNNI forms of the one-token and few-token block-sum kernels

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer made ail-llm speed top priority (kksimp/ail#1698, #1647) and approved no new syntax or type
- **Topic:** 04 — Types
- **Spec rules:** none new; [type.bytes.24](../spec/04-types.md) and [type.bytes.25](../spec/04-types.md) give the same integers as before
- **Relates to:** [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 1336](1336-bytes-gguf-block-sums.md), [ADR 1344](1344-block-q-multi-token.md), [ADR 1332](1332-std-lane-byte-lanes.md), [ADR 0006](0006-arm64-baseline-v8-2.md)

## Context

ail-llm's one-token decode runs the products of `out.block_u4i8` (1 and 4 lanes), `s.sums_q4_0`, `sums_q8_0` and `sums_q4_k`
at about 19 billion multiply-adds a second on an M2, while the multi-token kernels on `sdot` reach 38 to 116 (ADR 1344).
The one-token kernels multiply bytes as halfwords (`smull`/`sadalp` on ARM64) and join the lanes with a horizontal
sum a block.

## Decision

- **Same results, new kernels, chosen at run time.** Each kernel has a `_dp` form (`rt.vec_blk_u4i8_1_dp`, `_4_dp`,
  `_8_dp`, `_16_dp`, `rt.vec_q40_dp`, `rt.vec_q80_dp`, `rt.vec_q4k_dp`; compiler/a64/kernels_dp1.ail and
  compiler/x64/kernels_dp1.ail; AIL definitions in compiler/rt/native/bdp.ail). The earlier kernels stay for CPUs
  without the instructions. Sums are exact in 32 bits (at most 2 * 65536 * 15 * 128 for a group), so a `_dp` kernel is
  bit for bit the kernel beside it, and the tests that checked those (`bytes_block4`, `bytes_block_q`, `bytes_qdot`)
  check these on both targets.
- **ARM64 `sdot`** (ARMv8.2-A dot product: every Apple core; Linux with HWCAP ASIMDDP; `dotprod_ok` of ADR 1344). Nibbles
  are 0 to 15, positive signed bytes, so `sdot` takes them as they are. One token: `sdot` of 16 nibbles against 16
  activations, four accumulators over steps of 32 bytes. Few tokens (4, 8, 16): `sdot` by element, the weight word
  against 4 tokens' 4 columns, the sums in token order with no reduction. Q4_0 and Q8_0: four blocks a pass, the lanes
  joined by `addp` so that one `sxtl` and one store give four sums. Q4_K: `sdot` for `sum(nib * x)` and, against a register
  of ones, for `sum(x)`, then `mla` by the scale and the min as before.
- **x86-64 AVX-VNNI `vpdpbusd`** (an unsigned byte times a signed one: `vpmaddubsw` and `vpmaddwd` in one instruction,
  and the fold every four steps of the block kernels is gone). Q8_0 biases its signed weights to unsigned (`xor 0x80`)
  and takes `128 * sum(x)` off, exact for every byte; `vpsignb` would wrap an activation of -128. Q4_0 and Q4_K have no gain
  from it (the `- 8` and the scale products cost what the instruction saves) and run the AVX2 kernels under the `_dp` names.
- **Dispatch.** `dp_ok` (bdp.ail) asks `dotprod_ok` on ARM64 and a CPUID kernel `rt.vnni_ok` (leaf 7, sub-leaf 1, eax bit
  4) on Linux x86-64, once, and keeps the answer in global slot 72 (`DOTPROD_OK`): on Linux `dotprod_ok` walks the auxiliary
  vector, and a row of `sums_q4_0` is worth less than that. `LANE_ISA` (slot 70) was not reused: its probe runs only in
  programs that use `ldot4`. `RT_GLOBALS` is 73. Block sums with groups that are not a multiple of 16 bytes keep their
  earlier paths. Windows x86-64 joined later (see the amendments).

## Rejected alternatives

- **One kernel that tests the CPU itself.** A kernel cannot reach the global slot (kernels are position-free code), and a
  test of the ID registers on every call traps on Linux.
- **VNNI Q4_0 and Q4_K.** Counted instruction by instruction: no fewer than the AVX2 forms.
- **Raising the baseline to ARMv8.4 or AVX-VNNI.** ADR 0005 and ADR 0006 stay; this is a dispatch level.

## Measurements

x86-64 Linux (cloud Xeon at 2.3 GHz, AVX-VNNI present, one core, best of 4), `tools/perfbench/micro/block_u4.ail`
(512 rows of 768 bytes in groups of 32 bytes, weights from the cache) in billions of multiply-adds a second, and
`dot_q80.ail` in billions of weights a second:

| kernel | AVX2 | AVX-VNNI |
|---|---|---|
| `block_u4i8`, 1 token | 30.8 | 37.4 |
| 4 tokens | 36.7 | 53.9 |
| 8 tokens | 62.3 | 88.9 |
| 16 tokens | 86.2 | 113.7 |
| `dot_q8_0` | 12.1 | 13.7 |

The cloud machine is shared and noisy and `dot_q8_0` is bound by memory there. ARM64 was checked for exactness under
qemu only (`bytes_block4`, `bytes_block_q`, `bytes_qdot`, with the `sdot` kernels confirmed in the binary); the M2
timings (`ail-llm kernels MODEL 30`, the same micro benchmarks) are in the pull request.

## Amendment 2026-11-29: AVX-VNNI multi-token kernels

The block-product kernels of ADR 1344 and ADR 1350 also have AVX-VNNI `_dp` forms on x86-64: `rt.vec_mq80_dp`, `_mq40_dp`,
`_mq4k_dp`, `_mq6k_dp`, `_mq3k_dp`, `_mq5k_dp`, `_mq2k_dp`, chosen by `dp_ok` (bdp.ail), with the same integers as the AVX2
kernels. Tokens are the lanes, so `vpdpbusd` adds four products straight into a token's doubleword: no `vpmaddubsw`/`vpmaddwd`
pair, no word sums and no horizontal fold. Q8_0 biases the signed weights by 0x80 and takes `128 * sum(x)` off. Q4_0 and
Q4_K split a broadcast weight word with `vpand` 0x0f and `vpxor` (the high nibbles times 16, undone by `vpsrad` 4), so the
high nibbles cost no shift. The sums of the activations come from `vpdpbusd` against constants. One-token Q4_0, Q4_K, Q6_K
and the K formats keep their AVX2 kernels: counted per block, VNNI saves no instruction there (the unpack dominates).
Measured on a cloud Xeon with AVX-VNNI, one core, in GMAC/s (tools/perfbench/micro/block_mq*.ail, 16 tokens):
Q8_0 27 to 78, Q4_0 41 to 52, Q4_K 53 to 79, Q6_K 28 to 36, Q5_K 30 to 39, Q3_K 28 to 32, Q2_K 35 to 63.

### AVX512-VNNI

CPUs with AVX512-VNNI but no AVX-VNNI (Zen 4, Ice Lake and Cascade Lake servers) run the same kernels with `vpdpbusd` in its
EVEX form on 256-bit vectors (AVX512VL; no zmm, so no frequency penalty). `rt.vnni_ok` returns 1 for AVX-VNNI, 3 for AVX512F,
AVX512VL and AVX512_VNNI with OSXSAVE and XCR0 bits 1, 2, 5, 6, 7 set (`xgetbv`), else 0; slot 72 keeps it (3 included) and
`dp_z` (bdp.ail) asks for it. The kernels cannot read the slot, so the EVEX forms are separate names, `X_dz` for each of the
12 kernels that use `vpdpbusd` (the four `block_u4i8`, `sums_q8_0`, the seven multi-token kernels), assembled from the same
generators with `Asm.evex` set. std.lane's `ldot4` does the same with `LANE_ISA` 3. Not tested on hardware without AVX-VNNI:
the cloud CPU has both, so the `_dz` paths were run by forcing the CPU level to 3 under gdb; the goldens of `bytes_block_q`,
`bytes_kquants`, `bytes_block4`, `bytes_qdot` and `lane_wide` match. 

### Windows and the callee-saved float registers

Windows x86-64 uses the same kernels: between AIL functions the callee-saved floats are xmm8 to xmm13 on every x86-64
target (native-abi.md §1, ADR 0385), and the Win64 adapters of `extern` calls and callbacks save xmm6 to xmm15 themselves, so
a kernel needs nothing Windows-specific. The kernels that work in xmm8 to xmm13 get the save and restore entry of
compiler/x64/kernels_save.ail (kksimp/ail#1726); the seven multi-token `_dp` kernels and their `_dz` forms are listed there.
`dp_ok` runs `rt.vnni_ok` on Linux and Windows x86-64 (`target()` 0 and 3). Not run on Windows hardware.

### General dots

`bytes.dot_u8i8`, `dot_i8` and `dot_u4i8` (type.bytes.19, type.bytes.23) have x86-64 `_dp` and `_dz` kernels too
(compiler/x64/kernels_dp2.ail): `vpdpbusd` replaces the widening and `vpmaddwd`; `dot_i8` biases `p` by 0x80 and takes
`128 * sum(q)` off; `dot_u8i8` runs four accumulators. They use ymm0 to ymm7 only. Cloud Xeon, `tools/perfbench/micro/dot_u4.ail`,
4096 bytes: `dot_u8i8` 41.6 to 81.1 Gweights/s; `dot_u4i8` unchanged at large sizes (40 and 38) and 30 to 37 at 512 bytes.

## Amendment 2026-11-30: four rows at once at one token (ARM64)

The M2 bench of the first `sdot` kernel gave 82 GMAC/s at one token (target 100). A group of 32 bytes is 4 `sdot`, 4 nibble
operations and 6 loads, four of them the group's activations, which every row of the pass reloads. `rt.vec_blk_u4i8_1_dp` for
groups of 32 bytes now takes four rows together: the activations of a group are loaded once for four rows (6 loads a
row-group fall to 3), four groups a pass (16 accumulators, joined by `addp` per row), then single groups; rows left over
(fewer than four) run the one-row loop. The sums are the same integers. Checked for exactness under qemu aarch64 (rows 1 to
19, 2 to 19 groups, `bytes_block4`); the M2 timing is in the pull request.

Q4_0 and Q8_0 multi-token `smmla` (ADR 1365) stays unrouted: their sums are per block of 32 weights, so a `smmla` form
must reduce and store a 2 by 2 result every four steps, where the `sdot` by-element form writes the token lanes directly;
it measured half the speed (55 against 110 GMAC/s) and no layout of the operands was found that removes that cost.
