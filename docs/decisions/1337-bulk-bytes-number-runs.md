# 1337. Bulk reads and pushes of number runs on `bytes`

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Std; Language models
- **Spec rules:** type.bytes.26, type.bytes.27 ([04-types.md](../spec/04-types.md))
- **Extends:** ADR 1215

## Context

Loading and saving a prompt-cache file in kksimp/Ail-LLM turns `bytes` into floats and back. One `f64_le` per element in a comprehension, or one `push_f64_le` per element, runs under 1 GB/s (ail#1663), while the disk gives 3 GB/s. On a little-endian target a run of `f64` or `i64` is a memory copy.

## Decision

`bytes` gets `f64s_le(at, n)` (`List[float]`), `f32s_le(at, n)` (`List[f32]`, each single widened exactly), `i64s_le(at, n)` and `i32s_le(at, n)` (`List[int]`). `List[u8]` gets `push_f64s_le(xs)`, `push_f32s_le(xs)` and `push_i64s_le(xs)`. A read past the end traps as the slice `at..at + n * width` does. They are methods: no syntax change. They are experimental in 0.3. Measured: 4,000,000 floats decode in 13 ms against 35 to 40 ms per element.

## Rejected alternatives

- **A packed view of a `bytes` range (#1633):** a type-system change that needs the designer; the bulk copy gives the speed now.
- **Faster per-element reads only:** the loop is already inline loads; the cost is the list growth and per-element bounds tests.
- **Big-endian forms:** no program asks; the scalar reads remain.
- **`f16s_le`, `i16s_le`, `to_bytes_le`:** deferred until a program needs them; `f16` waits for the pushes of ADR 1331.
