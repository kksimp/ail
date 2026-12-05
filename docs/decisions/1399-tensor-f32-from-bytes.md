# 1399. `tensor.from_f32_le(b, shape)`: a `Tensor[f32]` from `bytes` in one copy

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); ask 3 of kksimp/ail#1630
- **Topic:** 17 — Standard library
- **Spec rules:** std.tensor.26 (new), std.tensor.7 (a sentence on one-column products)
- **Relates to:** [ADR 0875](0875-packed-f32-tensors.md), [ADR 1325](1325-bytes-f16-reads.md), [ADR 1328](1328-tensor-f32-matmul-register-blocked.md)

## Context

A `Tensor[f32]` is built from a `List[float]` (`tensor.from(xs, shape).to_f32()`): eight bytes an element, rounded
element by element. ail-llm keeps `f32` weights in a mapped file (GGUF, safetensors) as little-endian bytes, and a
`Tensor[f32]` packs four-byte singles, so the stored bytes already are the tensor's data.

## Decision

`tensor.from_f32_le(b, shape)` builds a `Tensor[f32]` from `bytes`: one allocation and one copy, 4 bytes an element.
The length must be exactly `4 * product(shape)`; otherwise it traps with std.tensor.2's messages and one of its own
for a length that is not a multiple of 4. Bit patterns are kept, so NaN payloads survive. Native only; no
interpreter code (ADR 0865). The `f32` kernels of ADR 1328 then multiply it unchanged. std.tensor.7 gets a sentence
saying a one-column product is bound by the add latency and `dot` is the call for a single vector (ask 2).

## Rejected alternatives

- **A view of the mapped bytes with no copy.** A tensor owns its data and the collector knows its layout; a view
  would need a second tensor representation and lifetime rules (`fs.unmap`, ADR 1331). One copy of a row block is
  small beside the product that follows.
- **A `from_bytes` with an element-type argument.** Only `f32` has the matching layout; other widths convert, which
  `b.f32s_le`/`f16s_le` already do.
- **Building from a packed `List[f32]`.** Waits for the list form (ADR 1325); a separate change.

## Not done

Ask 4 (the kernel reading quantised rows directly) and an ARM64 register-blocked kernel (needs a Mac to measure; a
job is queued by the coordinator).

## Amendment 2026-12-04: `tensor.from_f32(xs, shape)` (std.tensor.27, #2214 part 1)

A `List[f32]` still holds one 8-byte word an element, so no view is possible; `tensor.from_f32(xs, shape)` builds a
`Tensor[f32]` from it in one pass (the elements narrowed into the packed data), with std.tensor.2's shape rules and
messages. It replaces `tensor.from(xs.to_list_float, shape).to_f32()` (two copies and a `List[float]`). This answers
the rejected-alternative line "Building from a packed `List[f32]`" as far as the current list form allows; a true view
waits for packed `f32` lists. Ask 4 (quantized rows into the matmul) is a separate change.
