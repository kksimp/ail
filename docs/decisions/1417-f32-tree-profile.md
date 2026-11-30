# 1417. The f32 profile: sums as trees, `rows_u4i8_f32`, and one kernel a product

- **Status:** Accepted (experimental in 0.3); stage 1 (the CPU kernel and the rule) in this change
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm speed ask #1886
- **Topic:** 04 — Types; 13 — GPU
- **Spec rules:** [type.bytes.50](../spec/04-types.md), [std.gpu.42](../spec/std-gpu.md)
- **Relates to:** [ADR 1369](1369-gpu-f32-profile.md), [ADR 1371](1371-gpu-fused-fold-kernels.md), [ADR 1346](1346-rows-fold-kernels.md)

## Context

The `f32` profile of ADR 1369 inherited the exact profile's in-order sums, which make one device thread add 32 terms (a row's
fold) or `n` weights (attention). On the M2 that is a large part of a token (48 to 57 ms against 12 ms for a library reading the
same bytes). The profile is opt-in and has not been frozen, so its numbers may still change.

## Decision

- **The tree (std.gpu.42).** The sum of `n` terms pads with `+0.0f` to a power of two and adds adjacent pairs level by level,
  every add one correctly rounded `f32` operation. `f32` addition commutes, so a device butterfly and a CPU register of
  rows give the same bits. It applies to a row's group terms, the attention weights' sum and an RMSNorm's sum of squares;
  `dot32` keeps its 16-lane order.
- **`rows_u4i8_f32` (type.bytes.50).** `rows_u4i8` in the profile: the term of `fold32_term` (modes 0 and 1), then the tree.
  Stage 1 is the AIL definition (`rt/native/rows_f32.ail`); stage 2 an assembled kernel with rows in the lanes, equal bit for bit.
- **Device (later stages).** The device folds, attention and RMSNorm switch to the tree in `fold32.h`, checked against the CPU
  by the cloud replay and then on the Mac; then the fused one-dispatch product with the packing done by the producer.
- **Changed bits.** Programs that use the f32 profile see different last bits wherever a sum is now a tree. The exact profile is
  untouched. This is stated in the change so the seed note carries it.

## Rejected alternatives

- Keeping in-order sums and making the device parallel inside them: the order is the number.
- A 4-ary tree: fewer levels but no single shuffle expresses its order the same on both targets.
- Pairing `i` with `i + P/2`: needs every term before any add, which a register-resident CPU kernel does not have.
- Reusing `dot32`'s order for the fold: its tail is added in order, which is what is being removed.
