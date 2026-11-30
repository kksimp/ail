# 1411. `pack_planes` and `pack_i8`: the activation packing of the block product on the CPU

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ail-llm speed ask #1887
- **Topic:** 04 — Types
- **Spec rules:** [type.bytes.49](../spec/04-types.md)
- **Relates to:** [ADR 1333](1333-bytes-block-nibble-product.md), [ADR 1353](1353-gpu-layer-check.md)

## Context

ail-llm packs each token's activations as scaled integer digits before every block product (`pack_planes`: three signed
digits, `pack_act8`: one `i8` and a rounding correction). Written as AIL loops with list pushes it costs 2 ms of a 30 ms token on the M2.

## Decision

- `sx.pack_planes(x, group)` and `sx.pack_i8(x, group)` on `List[float]`: `sx` (the receiver, filled) gets the scales, and
  for `pack_i8` the corrections after them; the digits come back as `bytes`, in the order ail-llm hands to `block_i8`. The
  builtin signatures take one mutated receiver, so two outputs travel as the receiver and the result.
- The expressions are those of std.gpu.17 and ail-llm's loops, bit for bit; `round().to_int()` is the exact truncation plus a
  remainder test, which traps as `to_int` does.
- The code is AIL in `rt/native/pack.ail` with raw stores (no vector kernel yet): about 1.5 to 1.9 times faster than the
  loops on x86 (1,536 to 8,960 inputs, `tools/perfbench/micro/pack_planes.ail`). M2 numbers are not measured.

## Rejected alternatives

- Three output lists as arguments: builtins mutate only their receiver.
- Returning the `block_i8` layout directly: the three-plane form is read by two layouts (`tw` 4 and ADR 1410's six-`rb` form), so the plain planes stay.
