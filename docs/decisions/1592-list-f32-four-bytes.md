# 1592. Native `List[f32]` holds four bytes per element

- **Status:** Accepted
- **Date:** 2026-12-13
- **Decided by:** AI (delegated, ADR 0076), requested through the coordinator (issue #2644, part A); the number is
  provisional until the integrator assigns one
- **Topic:** 23 — Compiler architecture
- **Partly supersedes:** [ADR 0834](0834-native-sized-numbers.md) part 4 (lists of `f32` hold the rounded `float` as is), for lists
  only

## Context

ADR 0834 kept an `f32` in a list as the 8-byte double of its value. A `List[f32]` then takes the memory of a
`List[float]` and a loop over one reads twice the bytes an `f32` needs. Model runners keep recurrent state, caches and
activations in single precision (llama.cpp's precision); in AIL that state costs double the traffic of llama.cpp's
and gains nothing over `float` (issue #2644: a column loop over `List[f32]` ran 4.5 times slower than over
`List[float]`). [ADR 1385](1385-list-i32-four-bytes.md) did the same for `List[i32]`.

## Decision

`Ty.elem_bytes()` is 4 for `f32`. An element is the single of its value; values, printing and every result stay what
they were (an `f32` value is exactly a single).

- **Loads widen, stores narrow.** A list read of an `f32` is `vmovss` + `vcvtss2sd` (x86-64) or `ldr s` + `fcvt d, s`
  (ARM64, offset and register-index forms); a store is `vcvtsd2ss` + `vmovss` or `fcvt s, d` + `str s`. Both
  conversions are exact. The width comes from the list (`mir.slot_bytes`), so a `float`-typed value stored into a
  `List[f32]` slot is narrowed too; `ldx`/`stx` take it from their `imm`.
- **Pushes:** `rt.list_pushs` (the code generators inline it as a 4-byte float store; the runtime function is the
  slow path that grows the list).
- **Operations written against 8-byte float words** (sort, `min`, `max`, ordering, `==`, `contains`, `index_of`,
  `dot`, `dot_rows`, `dot_f16_le`, `dot_f32_le`, `rows_u4i8_f32`) read a widened copy (`rt.list_f32_widen`,
  `rt.list_f32_widen_r`) and write back with `rt.list_f32_narrow_into` / `rt.list_f32_narrow`: the same doubles in the
  same order, so the same results. `sum` reads the singles in place. Operations that only move elements (`extend`,
  `insert`, `remove_at`, `reverse`, slices, `take`, `chunks`, `windows`, `flatten`, copies) take the size 4 as the
  other narrow lists do.
- **Bulk bytes:** `b.f32s_le(at, n)` and `out.push_f32s_le(xs)` (type.bytes.26-27) and `tensor.from_f32(xs, shape)`
  become one copy.
- Heap kind 11 (pointer-free words) holds the data, as for the other narrow lists.
- The vector passes (vecmap, slp, promote) accept only 8-byte float elements, so loops over a `List[f32]` stay scalar
  for now; lanes over singles are part B of #2644.

## Rejected alternatives

- **Keep 8 bytes and add a separate packed type:** two list kinds for one element type, and every program that wants
  the memory saving must change; the language already says a `List[f32]` is a list of singles.
- **Widen on every read in MIR (an op after each `get`):** every pass that creates a load would have to know, and
  vector passes could not see the 4-byte stride.
- **Per-element kernels for sort, ordering and search on singles:** more runtime code for operations no hot loop
  uses; the widened copy gives the existing results with no new comparison code.

## Consequences

`List[f32]` memory is halved and a scalar loop over one reads half the bytes. Operations that read through the widened
copy cost a copy (`dot` and `dot_rows` on `List[f32]` most of all, until part B gives them single-precision kernels).
A `List[List[f32]]` is not ordered (`<`, `sort`) natively, as for the other narrow lists. Tests:
`tests/native/run/list_f32_packed.ail` (its output is the output of the 8-byte layout, element for element).
