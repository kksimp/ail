# 1385. Native `List[i32]` holds four bytes per element

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 23 — Compiler architecture
- **Partly supersedes:** [ADR 0912](0912-list-u16-u32.md) (its rejection of signed narrow lists, for `i32` only)

## Context

ADR 0912 packed `List[u8]`, `List[u16]` and `List[u32]` and kept signed narrow types and
`u64` at 8 bytes, because a signed element needs a sign-extending load and no program asked
for it. ail-llm (issue #1733) keeps large `i32` tables: 50 million elements take over 400 MB
unpacked, 200 MB packed.

## Decision

`Ty.elem_bytes()` is 4 for `i32` as for `u32`. `i8`, `i16` and `u64` keep 8.

- **Loads sign-extend.** The code generators size a list load by the value's type; for an
  `i32` it is `movsxd` (x86-64) and `ldrsw` (ARM64, offset and register-index forms) in
  `list_get` and `indexed_load`. Stores keep the low four bytes, as for `u32`.
- **The runtime reads signedness from a negative size.** `list_get_word(data, -4, i)` is the
  element sign-extended; `list_widen(xs, -4)` (via `words_of`, so sort, min, max, sum and
  ordering see signed words) and `out_list_i32` / `out_list_deep` leaf 9 use it. Functions
  that only move elements keep taking 4.
- **`contains` and `index_of`** mask the searched value to 32 bits, so it compares with the
  zero-extended word `list_get_word` returns.
- Heap kind 11 (pointer-free words) holds the data, as for the other narrow lists.

## Rejected alternatives

- **A sign flag on every load instruction (`imm`):** the load's width already comes from its
  destination type in both code generators, so the type decides; nothing else carries it.
- **Sign-extending in MIR after every `get`:** two extra operations at every index read and
  every pass that creates a load would have to know.
- **Storing `i32` biased (xor 0x80000000) so loads stay zero-extending:** every reader of
  the data, including `bytes` and C interop, would need the bias.

## Consequences

Memory of `List[i32]` is halved; reads cost the same as a `u32` read. Tests:
`tests/native/run/list_i32.ail` (x86-64 and ARM64 under qemu give the same output).
