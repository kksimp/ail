# 1427. The one-digit activation pack carries a rounding correction (std.gpu.44)

- **Status:** Accepted (experimental in 0.3); decode only, prefill follows
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer approved trying the 8-bit activation mode ("yes we can try that and see", 2026-12-01)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.44](../spec/std-gpu.md)
- **Relates to:** [ADR 1369](1369-gpu-f32-profile.md), [ADR 1371](1371-gpu-fused-fold-kernels.md), [ADR 1419](1419-device-tree-sums.md)

## Context

The integer product is the largest part of an f32-profile layer on the M2 (1.8 ms of 3.2 at position 255) and sits near twice
its memory floor (0.49 ms against 0.26 for a gate/up product). Its multiply count is fixed by the packing: three digit planes
make three times the multiplies of one `i8` plane. The device already packs one digit (`planes` 1), but without a
correction: ail-llm measured the same scheme on the real 1.5B 4-bit model: with the correction (`--act 8`, the rounding error
given back at the middle weight) the top token agreed on 12 of 12 prompts and the KL divergence was at most 0.0018; without it
3 of 12 and logits off by 1.0 to 1.8.

## Decision

- With `planes` 1 the packing kernels also write `cx[g] = mid * (xs[g] - sx[g] * float(digit sum))`, the buffer the fused
  product already reads as `cx` in mode 1 of the fold. `mid` is a kernel argument (7.5 for MLX 4-bit).
- The mode is opt-in, as in ail-llm; three digits remain the default and the exact profile.
- Decode: `rms_pack_f32`, `swiglu_pack_f32`, `attn_sum_pack_f32`. The batched prefill (`pack_tok_f32`, `fold_tok_f32`) has it
  too: `pack_tok_f32` writes `cx` and `fold_tok_f32` folds one digit in mode 1 with it. Their one-digit plans used to differ
  from the CPU reference (mode 1 on the device, mode 0 in the reference); the reference now uses mode 1, and all plans match.

## Verification

The whole-layer replay runs the one-digit fused plans (`token-fused1*`) against the CPU reference with the correction (all
equal); `tests/cases/std_gpu_layer.ail` checks `cx` against its definition on Metal. Speed and quality on the real model are
measured by the Mac job in `kernels-lane/`.

## Rejected alternatives

- Switch the one-digit mode on without the correction: the quality above.
- Hide `cx` in an unused plane buffer (`x1` or `x2` are unused with one digit): no signature change, but a buffer that means two things.
- Compute `cx` in the fold from `xs` and a stored digit sum: the same buffer, plus a kernel change in every fold.

## Consequences

`Kernels32.rms_pack`, `swiglu_pack` and `attn_sum_pack` take a `cx` buffer and `mid` (experimental API). Programs that pass
three digits see no change in bits.
