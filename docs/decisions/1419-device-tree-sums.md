# 1419. The device kernels of the f32 profile sum as trees (std.gpu.43)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm speed ask #1886, parts C and D
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.43](../spec/std-gpu.md), amends [std.gpu.25](../spec/std-gpu.md) and [std.gpu.42](../spec/std-gpu.md)
- **Relates to:** [ADR 1417](1417-f32-tree-profile.md), [ADR 1369](1369-gpu-f32-profile.md), [ADR 1371](1371-gpu-fused-fold-kernels.md)

## Context

ADR 1417 defined the tree sum and put it on the CPU (`rows_u4i8_f32`). The device kernels still added a row's terms, the
attention weights and an RMSNorm's squares in order, so a device and a CPU product differed in the last bits and one thread
added 32 or `n` terms in a chain.

## Decision

- **Every sum of std.gpu.42 is a tree on the device.** The row folds (`fold_f32`, `fold_rows_f32`, `fold_tok_f32`, the fused
  `fold_u4i8` family, `fold_q4_k`, the K-quant folds, `product_u4i8_f32_c*`), the RMSNorm sum of squares in mode 1 (`rms_f32`,
  `rms_tok_f32`, `rms_pack_f32`, `rms32_k`) and the softmax sum of the attention weights (`attn_softmax_f32`,
  `attn_softmax16_f32`, `attn_softmax_tok_f32`). The 16-lane `dot32` order stays for plain dots, the attention's weighted sum
  and the activation sums of the packing. RMSNorm mode 0 stays the in-order sum.
- **Three forms, one bit pattern**, all in `tools/gpu/msl/fold32.h`: `e32_tree` (terms in threadgroup memory, level by level
  with a barrier each), `e32_tree_dev` and `e32_tree_tg` (terms that stay where they are: each thread sums an aligned subtree
  with a binary counter, then the threadgroup's sums go up the levels, so no scratch the size of the row), and `E32Acc`
  (a thread that adds one row's terms as it makes them, a counter in registers, padded at the end). They are the same tree:
  an aligned power-of-two block of the terms is a subtree, so splitting the work by threads changes no pair.
- **A softmax or RMSNorm of any length** (the weights of 30,000 positions; `n` above 4,096 through `y`) needs no memory
  beyond 64 floats.
- **Mode 1 of RMSNorm and the softmax's second kernel change meaning:** `rms` mode 1 is the tree (it was the 16-lane order),
  and `attn_softmax16_f32` equals `attn_softmax_f32` (both the tree). The profile was not frozen; nothing else reads them.
- **CPU definitions.** `decode.tree32(xs)` (std.gpu.43) is the tree in AIL; the whole-layer CPU reference
  (`tools/gpu/layer/layer.ail`) and the replay's fused product use it, so the cloud replay checks the device kernels against
  the CPU's bits before any Mac run.

## Verification

`tools/gpu/test_msl.sh` (C++ replay of every kernel against the tree written out, 456,000 checks) and
`tools/gpu/layer/run.sh` (the plans of the whole layer, token and fused). The prefill plans with one digit (`prefill7` to
`prefill13`) differed before this change and still do: the one-digit prefill kernel folds in mode 1 while its CPU reference
uses mode 0 (a different rounding of `s * sx * v`); that is separate from the tree and is filed apart.
The Mac runs the same plans on Metal (the job for it is in the kernels-lane folder of the project files).

## Changed bits for the seed note

Every f32-profile result with a sum of terms (a row, an attention head, an RMSNorm in mode 1) differs from the in-order
profile in its last bits, on the device and the CPU alike, and they now agree. The exact profile is untouched.

## Rejected alternatives

- A `simd_shuffle_xor` butterfly in one SIMD group: the same bits, but it limits a row to 32 terms per level and needs a second
  form for longer rows. The threadgroup levels cover any length with one code path; the shuffle form is a later speed change.
- A new kernel name for each tree kernel: the old order has no user, and two names would split the checked set.
- Chunks of 32 with the chunk sums added in order: not the tree (different pairs); rejected for the bits, not the speed.
